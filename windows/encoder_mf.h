// encoder_mf.h: the H.264 encoder of any graphics card, through Media Foundation, which is how the drivers of AMD, Intel
// and Qualcomm, and NVIDIA's too, offer theirs to Windows programs. VTX uses it when NVENC is not there. It is
// experimental: it was only tested with the encoder that the NVIDIA driver offers this way.
//
// Each driver behaves in its own way, and this file does not count on what the documentation leaves optional: the
// settings that a driver refuses are left as they are, and go to the log; the H.264 is put in the shape that the
// goggles are known to take (h264.h); and the frames that the encoder holds inside are counted at the start, instead of
// assuming that it holds none.
//
// These encoders take NV12, and not the BGRA of the frame: the D3D11 video processor converts it, with the color matrix
// that the goggles expect.

#pragma once

#include "encoder.h"
#include "h264.h"
#include "language.h"
#include "output.h"

#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mftransform.h>
#include <codecapi.h>
#include <icodecapi.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <wrl/implements.h>

#include <chrono>
#include <cmath>
#include <condition_variable>
#include <mutex>

// build.ps1 delays the loading of mfplat.dll: the N editions of Windows do not have it, and the app opens there too.
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfuuid.lib")

namespace media_foundation {

using Microsoft::WRL::ComPtr;

// The encoder asks for frames and announces the ones that are ready through events, which arrive on a thread of Windows.
// This counts them, for the sending loop to wait on.
class Events : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IMFAsyncCallback> {
public:
    HRESULT listen(IMFMediaEventGenerator* from) {
        {
            std::lock_guard<std::mutex> g(mutex_);
            from_ = from;
        }
        return from->BeginGetEvent(this, nullptr);
    }

    // After it, no event counts, and the encoder and this object no longer hold each other.
    void stop() {
        std::lock_guard<std::mutex> g(mutex_);
        from_.Reset();
    }

    // Takes one of the two, waiting for it if needed. false if the time ran out or the encoder failed.
    bool take_request(double seconds) { return take(requests_, seconds); }
    bool take_output(double seconds) { return take(outputs_, seconds); }

    HRESULT failure() {
        std::lock_guard<std::mutex> g(mutex_);
        return failure_;
    }

    STDMETHODIMP GetParameters(DWORD*, DWORD*) override { return E_NOTIMPL; }

    STDMETHODIMP Invoke(IMFAsyncResult* result) override {
        ComPtr<IMFMediaEventGenerator> from;
        {
            std::lock_guard<std::mutex> g(mutex_);
            from = from_;
        }
        if (!from) return S_OK;
        ComPtr<IMFMediaEvent> event;
        MediaEventType type = MEUnknown;
        HRESULT hr = from->EndGetEvent(result, &event);
        if (SUCCEEDED(hr)) {
            HRESULT status = S_OK;
            event->GetType(&type);
            event->GetStatus(&status);
            if (FAILED(status)) hr = status;
            else if (type == MEError) hr = E_FAIL;
        }
        {
            std::lock_guard<std::mutex> g(mutex_);
            if (FAILED(hr)) failure_ = hr;
            else if (type == METransformNeedInput) requests_++;
            else if (type == METransformHaveOutput) outputs_++;
        }
        changed_.notify_all();
        if (SUCCEEDED(hr) && FAILED(hr = from->BeginGetEvent(this, nullptr))) {
            {
                std::lock_guard<std::mutex> g(mutex_);
                failure_ = hr;
            }
            changed_.notify_all();
        }
        return S_OK;
    }

private:
    bool take(int& count, double seconds) {
        std::unique_lock<std::mutex> g(mutex_);
        changed_.wait_for(g, std::chrono::duration<double>(seconds), [&] { return count > 0 || FAILED(failure_); });
        if (count == 0) return false;
        count--;
        return true;
    }

    std::mutex mutex_;
    std::condition_variable changed_;
    ComPtr<IMFMediaEventGenerator> from_;
    int requests_ = 0, outputs_ = 0;
    HRESULT failure_ = S_OK;
};

class Encoder : public FrameEncoder {
public:
    ~Encoder() override {
        close();
        for (Texture& t : textures_) t = {};
        if (started_) MFShutdown();
    }

    bool start(ID3D11Device* dev, ID3D11Texture2D* input, int fps, double mbps, bool bt709, std::string& error) override {
        fps_ = fps;
        mbps_ = mbps;
        bt709_ = bt709;
        dev_ = dev;
        dev->GetImmediateContext(&ctx_);
        ComPtr<IDXGIDevice> dxgi;
        ComPtr<IDXGIAdapter> adapter;
        DXGI_ADAPTER_DESC card = {};
        if (FAILED(dev_.As(&dxgi)) || FAILED(dxgi->GetAdapter(&adapter)) || FAILED(adapter->GetDesc(&card))) {
            error = tr("no graphics card found through DXGI");
            return false;
        }
        card_ = utf8(card.Description);
        LARGE_INTEGER driver = {};
        if (SUCCEEDED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &driver)))
            driver_ = formatar("%u.%u.%u.%u", HIWORD(driver.HighPart), LOWORD(driver.HighPart), HIWORD(driver.LowPart), LOWORD(driver.LowPart));

        if (!LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {
            error = tr("Windows has no Media Foundation, which VTX needs without NVENC: install the Media Feature Pack, in the optional features");
            return false;
        }
        HRESULT hr = MFStartup(MF_VERSION, MFSTARTUP_LITE);
        if (FAILED(hr)) {
            error = formatar(tr("Media Foundation did not start (%s)"), hex_hr(hr).c_str());
            return false;
        }
        started_ = true;
        if (!prepare_conversion(input, error)) return false;

        // The encoders of this card, and not of another one in the PC: the frame is in the memory of this one.
        ComPtr<IMFAttributes> only;
        MFT_REGISTER_TYPE_INFO in = {MFMediaType_Video, MFVideoFormat_NV12}, out = {MFMediaType_Video, MFVideoFormat_H264};
        IMFActivate** list = nullptr;
        UINT32 count = 0;
        hr = MFCreateAttributes(&only, 1);
        if (SUCCEEDED(hr)) hr = only->SetBlob(MFT_ENUM_ADAPTER_LUID, (const UINT8*)&card.AdapterLuid, sizeof card.AdapterLuid);
        if (SUCCEEDED(hr))
            hr = MFTEnum2(MFT_CATEGORY_VIDEO_ENCODER, MFT_ENUM_FLAG_HARDWARE | MFT_ENUM_FLAG_SORTANDFILTER, &in, &out, only.Get(), &list, &count);
        if (FAILED(hr) || count == 0) error = formatar(tr("the driver of the %s offers Windows no H.264 encoder"), card_.c_str());
        bool opened = false;
        for (UINT32 i = 0; i < count; i++) {
            if (!opened) {
                wchar_t name[256] = L"";
                list[i]->GetString(MFT_FRIENDLY_NAME_Attribute, name, (UINT32)std::size(name), nullptr);
                name_ = utf8(name);
                hr = list[i]->ActivateObject(IID_PPV_ARGS(&mft_));
                opened = SUCCEEDED(hr) ? open(error) : failed("ActivateObject", hr, error);
                if (!opened) close();
            }
            list[i]->Release();
        }
        if (list) CoTaskMemFree(list);
        return opened;
    }

    bool encode(bool idr, std::vector<EncodedFrame>& ready, std::string& error) override {
        ready.clear();
        const double t0 = agora();
        double t1 = t0;
        if (idr) {
            skip_ = inside_;
            until_idr_ = fps_;
        }
        // The interval is a setting too, and an encoder can ignore it.
        const bool late = since_idr_ >= fps_ + held_;
        if (late) since_idr_ = 0;
        if (!submit(idr || late, t1, error)) return false;
        const double t2 = agora();
        while (inside_ > held_)
            if (!receive(LIMIT, ready, error)) return false;
        while (inside_ > 0 && events_->take_output(0))
            if (!fetch(ready, error)) return false;
        ms_mapear = (t1 - t0) * 1e3;
        ms_codificar = (t2 - t1) * 1e3;
        ms_buscar = (agora() - t2) * 1e3;
        return true;
    }

    std::string describe() const override {
        const h264::SpsInfo& s = stream_.info();
        // i18n: the name of the encoder, the graphics card and the version of its driver
        std::string r = formatar(tr("encoder: %s, through Windows, on the %s, driver %s"), name_.c_str(), card_.c_str(), driver_.c_str());
        // i18n: technical details of the H.264, for the log
        r += formatar(tr("; H.264 profile %d, level %.1f, %u reference frames, %d slices, %d frames held"), s.profile, s.level / 10.0,
                      s.references, slices_, held_);
        if (!refused_.empty()) r += formatar(tr("; settings that it refused: %s"), refused_.c_str());
        return r;
    }

private:
    static constexpr double LIMIT = 2;    // s without an answer from the encoder, which is then given up on
    static constexpr int MAX_HELD = 4;    // more than this is too late for flying, and than the textures allow
    static constexpr int TEXTURES = MAX_HELD + 2;

    // --- Opening ---

    bool failed(const char* step, HRESULT hr, std::string& error) const {
        // i18n: %s is the name of an encoder; then, the step that failed, in English, and the error code
        error = formatar(tr("the %s failed to open: %s (%s)"), name_.c_str(), step, hex_hr(hr).c_str());
        return false;
    }

    // Sets up the encoder that is in mft_.
    bool open(std::string& error) {
        refused_.clear();
        ComPtr<IMFAttributes> a;
        UINT32 async = 0, d3d11 = 0;
        if (SUCCEEDED(mft_->GetAttributes(&a))) {
            a->GetUINT32(MF_TRANSFORM_ASYNC, &async);
            a->GetUINT32(MF_SA_D3D11_AWARE, &d3d11);
        }
        if (!async || !d3d11) return failed("async D3D11", E_NOTIMPL, error);
        HRESULT hr = a->SetUINT32(MF_TRANSFORM_ASYNC_UNLOCK, TRUE);
        if (FAILED(hr)) return failed("MF_TRANSFORM_ASYNC_UNLOCK", hr, error);
        a->SetUINT32(MF_LOW_LATENCY, TRUE);
        if (FAILED(mft_->GetStreamIDs(1, &in_, 1, &out_))) in_ = out_ = 0;  // E_NOTIMPL: they are numbered from zero

        UINT token = 0;
        hr = MFCreateDXGIDeviceManager(&token, &manager_);
        if (SUCCEEDED(hr)) hr = manager_->ResetDevice(dev_.Get(), token);
        if (SUCCEEDED(hr)) hr = mft_->ProcessMessage(MFT_MESSAGE_SET_D3D_MANAGER, (ULONG_PTR)manager_.Get());
        if (FAILED(hr)) return failed("MFT_MESSAGE_SET_D3D_MANAGER", hr, error);

        const UINT32 bits = (UINT32)std::lround(mbps_ * 1e6);
        mft_.As(&codec_);
        set(CODECAPI_AVLowLatencyMode, "AVLowLatencyMode", true);
        set(CODECAPI_AVEncCommonRateControlMode, "AVEncCommonRateControlMode", (UINT32)eAVEncCommonRateControlMode_CBR);
        set(CODECAPI_AVEncCommonMeanBitRate, "AVEncCommonMeanBitRate", bits);
        set(CODECAPI_AVEncCommonBufferSize, "AVEncCommonBufferSize", bits / 8 / (UINT32)fps_);  // one frame, in bytes
        set(CODECAPI_AVEncMPVGOPSize, "AVEncMPVGOPSize", (UINT32)fps_);
        set(CODECAPI_AVEncMPVDefaultBPictureCount, "AVEncMPVDefaultBPictureCount", 0u);
        set(CODECAPI_AVEncVideoMaxNumRefFrame, "AVEncVideoMaxNumRefFrame", 1u);
        set(CODECAPI_AVEncCommonQualityVsSpeed, "AVEncCommonQualityVsSpeed", 0u);  // speed, as in the P1 of NVENC

        ComPtr<IMFMediaType> type;
        hr = video_type(MFVideoFormat_H264, type);
        if (SUCCEEDED(hr)) hr = type->SetUINT32(MF_MT_AVG_BITRATE, bits);
        if (SUCCEEDED(hr)) hr = type->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
        if (SUCCEEDED(hr)) hr = mft_->SetOutputType(out_, type.Get(), 0);
        if (FAILED(hr)) return failed("SetOutputType", hr, error);
        type.Reset();
        hr = video_type(MFVideoFormat_NV12, type);
        if (SUCCEEDED(hr)) hr = mft_->SetInputType(in_, type.Get(), 0);
        if (FAILED(hr)) return failed("SetInputType", hr, error);

        stream_ = h264::GogglesStream(fps_, bt709_);
        read_parameters();
        ComPtr<IMFMediaEventGenerator> generator;
        hr = mft_.As(&generator);
        events_ = Microsoft::WRL::Make<Events>();
        if (SUCCEEDED(hr)) hr = events_->listen(generator.Get());
        if (SUCCEEDED(hr)) hr = mft_->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0);
        if (SUCCEEDED(hr)) hr = mft_->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0);
        if (FAILED(hr)) return failed("MFT_MESSAGE_NOTIFY_START_OF_STREAM", hr, error);
        return warm_up(error);
    }

    // Encodes the first frames before the goggles are connected, which shows whether the encoder works, and how many
    // frames it holds: it keeps being given frames until one comes out.
    bool warm_up(std::string& error) {
        std::vector<EncodedFrame> ready;
        inside_ = held_ = skip_ = until_idr_ = since_idr_ = 0;
        double t = 0;
        while (ready.empty()) {
            if (inside_ > MAX_HELD) {
                error = formatar(tr("the %s took %d frames and delivered none"), name_.c_str(), inside_);
                return false;
            }
            if (!submit(inside_ == 0, t, error)) return false;
            while (ready.empty() && events_->take_output(0.5))
                if (!fetch(ready, error)) return false;
            if (FAILED(events_->failure())) return stopped(error);
        }
        // The first frame can take long only for being the first. The others that are ready come out right away.
        while (inside_ > 0 && events_->take_output(0.1))
            if (!fetch(ready, error)) return false;
        held_ = inside_;
        if (!stream_.has_parameters()) {
            error = formatar(tr("the %s delivered no SPS and PPS"), name_.c_str());
            return false;
        }
        slices_ = stream_.slices();
        return true;
    }

    void close() {
        if (events_) events_->stop();
        if (mft_) {
            mft_->ProcessMessage(MFT_MESSAGE_COMMAND_FLUSH, 0);
            mft_->ProcessMessage(MFT_MESSAGE_NOTIFY_END_STREAMING, 0);
            ComPtr<IMFShutdown> shutdown;
            if (SUCCEEDED(mft_.As(&shutdown))) shutdown->Shutdown();
        }
        events_.Reset();
        codec_.Reset();
        mft_.Reset();
        manager_.Reset();
    }

    HRESULT video_type(const GUID& format, ComPtr<IMFMediaType>& type) {
        HRESULT hr = MFCreateMediaType(&type);
        if (SUCCEEDED(hr)) hr = type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        if (SUCCEEDED(hr)) hr = type->SetGUID(MF_MT_SUBTYPE, format);
        if (SUCCEEDED(hr)) hr = MFSetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, LARGURA, ALTURA);
        if (SUCCEEDED(hr)) hr = MFSetAttributeRatio(type.Get(), MF_MT_FRAME_RATE, (UINT32)fps_, 1);
        if (SUCCEEDED(hr)) hr = MFSetAttributeRatio(type.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
        if (SUCCEEDED(hr)) hr = type->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
        if (SUCCEEDED(hr)) hr = type->SetUINT32(MF_MT_YUV_MATRIX, bt709_ ? MFVideoTransferMatrix_BT709 : MFVideoTransferMatrix_BT601);
        if (SUCCEEDED(hr)) hr = type->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
        return hr;
    }

    void set(const GUID& property, const char* name, UINT32 value) {
        VARIANT v = {};
        v.vt = VT_UI4;
        v.ulVal = value;
        set(property, name, v);
    }

    void set(const GUID& property, const char* name, bool value) {
        VARIANT v = {};
        v.vt = VT_BOOL;
        v.boolVal = value ? VARIANT_TRUE : VARIANT_FALSE;
        set(property, name, v);
    }

    void set(const GUID& property, const char* name, VARIANT& v) {
        if (codec_ && SUCCEEDED(codec_->SetValue(&property, &v))) return;
        if (refused_.find(name) == std::string::npos) refused_ += (refused_.empty() ? "" : ", ") + std::string(name);
    }

    // Some encoders only give the SPS and the PPS here, and not in the video.
    void read_parameters() {
        ComPtr<IMFMediaType> type;
        UINT8* blob = nullptr;
        UINT32 size = 0;
        if (FAILED(mft_->GetOutputCurrentType(out_, &type)) || FAILED(type->GetAllocatedBlob(MF_MT_MPEG_SEQUENCE_HEADER, &blob, &size))) return;
        h264::Bytes none;
        bool idr = false;
        stream_.rewrite(h264::Bytes(blob, blob + size), none, idr);
        CoTaskMemFree(blob);
    }

    // --- From BGRA to NV12 ---

    bool prepare_conversion(ID3D11Texture2D* input, std::string& error) {
        D3D11_VIDEO_PROCESSOR_CONTENT_DESC cd = {};
        cd.InputFrameFormat = D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE;
        cd.InputFrameRate = cd.OutputFrameRate = {(UINT)fps_, 1};
        cd.InputWidth = cd.OutputWidth = LARGURA;
        cd.InputHeight = cd.OutputHeight = ALTURA;
        cd.Usage = D3D11_VIDEO_USAGE_OPTIMAL_SPEED;
        D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC iv = {};
        iv.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D;
        UINT from = 0, to = 0;
        HRESULT hr = dev_.As(&vdev_);
        if (SUCCEEDED(hr)) hr = ctx_.As(&vctx_);
        if (SUCCEEDED(hr)) hr = vdev_->CreateVideoProcessorEnumerator(&cd, &venum_);
        if (SUCCEEDED(hr)) hr = venum_->CheckVideoProcessorFormat(DXGI_FORMAT_B8G8R8A8_UNORM, &from);
        if (SUCCEEDED(hr)) hr = venum_->CheckVideoProcessorFormat(DXGI_FORMAT_NV12, &to);
        if (SUCCEEDED(hr) && (!(from & D3D11_VIDEO_PROCESSOR_FORMAT_SUPPORT_INPUT) || !(to & D3D11_VIDEO_PROCESSOR_FORMAT_SUPPORT_OUTPUT))) hr = E_NOTIMPL;
        if (SUCCEEDED(hr)) hr = vdev_->CreateVideoProcessor(venum_.Get(), 0, &vp_);
        if (SUCCEEDED(hr)) hr = vdev_->CreateVideoProcessorInputView(input, venum_.Get(), &iv, &source_);

        D3D11_TEXTURE2D_DESC td = {};
        td.Width = LARGURA;
        td.Height = ALTURA;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_NV12;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC ov = {};
        ov.ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D;
        for (Texture& t : textures_) {
            DWORD size = 0;
            if (SUCCEEDED(hr)) hr = dev_->CreateTexture2D(&td, nullptr, &t.nv12);
            if (SUCCEEDED(hr)) hr = vdev_->CreateVideoProcessorOutputView(t.nv12.Get(), venum_.Get(), &ov, &t.view);
            if (SUCCEEDED(hr)) hr = MFCreateDXGISurfaceBuffer(__uuidof(ID3D11Texture2D), t.nv12.Get(), 0, FALSE, &t.buffer);
            if (SUCCEEDED(hr)) hr = t.buffer->GetMaxLength(&size);
            if (SUCCEEDED(hr)) hr = t.buffer->SetCurrentLength(size);  // some encoders look at it
        }
        if (FAILED(hr)) {
            error = formatar(tr("the video processor of the %s does not convert the frame to NV12 (%s)"), card_.c_str(), hex_hr(hr).c_str());
            return false;
        }
        vctx_->VideoProcessorSetStreamFrameFormat(vp_.Get(), 0, D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE);
        vctx_->VideoProcessorSetStreamAutoProcessingMode(vp_.Get(), 0, FALSE);
        D3D11_VIDEO_PROCESSOR_COLOR_SPACE rgb = {}, yuv = {};  // the RGB, from 0 to 255
        yuv.YCbCr_Matrix = bt709_ ? 1 : 0;
        yuv.Nominal_Range = D3D11_VIDEO_PROCESSOR_NOMINAL_RANGE_16_235;
        vctx_->VideoProcessorSetStreamColorSpace(vp_.Get(), 0, &rgb);
        vctx_->VideoProcessorSetOutputColorSpace(vp_.Get(), &yuv);
        return true;
    }

    // --- Each frame ---

    // converted gets the moment when the frame was ready to go in.
    bool submit(bool idr, double& converted, std::string& error) {
        Texture& t = textures_[n % TEXTURES];
        D3D11_VIDEO_PROCESSOR_STREAM st = {};
        st.Enable = TRUE;
        st.pInputSurface = source_.Get();
        HRESULT hr = vctx_->VideoProcessorBlt(vp_.Get(), t.view.Get(), 0, 1, &st);
        const LONGLONG period = 10'000'000 / fps_;
        ComPtr<IMFSample> sample;
        if (SUCCEEDED(hr)) hr = MFCreateSample(&sample);
        if (SUCCEEDED(hr)) hr = sample->AddBuffer(t.buffer.Get());
        if (SUCCEEDED(hr)) hr = sample->SetSampleTime((LONGLONG)n * 10'000'000 / fps_);
        if (SUCCEEDED(hr)) hr = sample->SetSampleDuration(period);
        converted = agora();
        if (SUCCEEDED(hr) && !events_->take_request(LIMIT)) return stopped(error);
        if (idr) set(CODECAPI_AVEncVideoForceKeyFrame, "AVEncVideoForceKeyFrame", 1u);
        if (SUCCEEDED(hr)) hr = mft_->ProcessInput(in_, sample.Get(), 0);
        if (FAILED(hr)) {
            error = formatar(tr("the %s did not take the frame (%s)"), name_.c_str(), hex_hr(hr).c_str());
            return false;
        }
        n++;
        inside_++;
        return true;
    }

    bool receive(double seconds, std::vector<EncodedFrame>& ready, std::string& error) {
        return events_->take_output(seconds) ? fetch(ready, error) : stopped(error);
    }

    // Gets the output that was announced. It can also be a change of format, which delivers no frame.
    bool fetch(std::vector<EncodedFrame>& ready, std::string& error) {
        MFT_OUTPUT_STREAM_INFO info = {};
        HRESULT hr = mft_->GetOutputStreamInfo(out_, &info);
        MFT_OUTPUT_DATA_BUFFER out = {};
        out.dwStreamID = out_;
        ComPtr<IMFSample> sample;
        if (SUCCEEDED(hr) && !(info.dwFlags & (MFT_OUTPUT_STREAM_PROVIDES_SAMPLES | MFT_OUTPUT_STREAM_CAN_PROVIDE_SAMPLES))) {
            ComPtr<IMFMediaBuffer> room;
            hr = MFCreateSample(&sample);
            if (SUCCEEDED(hr)) hr = MFCreateMemoryBuffer(std::max<DWORD>(info.cbSize, LARGURA * ALTURA), &room);
            if (SUCCEEDED(hr)) hr = sample->AddBuffer(room.Get());
            out.pSample = sample.Get();
        }
        DWORD status = 0;
        if (SUCCEEDED(hr)) hr = mft_->ProcessOutput(0, 1, &out, &status);
        if (out.pEvents) out.pEvents->Release();
        if (out.pSample && out.pSample != sample.Get()) sample.Attach(out.pSample);
        if (hr == MF_E_TRANSFORM_STREAM_CHANGE) {
            ComPtr<IMFMediaType> type;
            hr = mft_->GetOutputAvailableType(out_, 0, &type);
            if (SUCCEEDED(hr)) hr = mft_->SetOutputType(out_, type.Get(), 0);
            if (SUCCEEDED(hr)) {
                read_parameters();
                return true;
            }
        }
        ComPtr<IMFMediaBuffer> buffer;
        BYTE* data = nullptr;
        DWORD size = 0;
        if (SUCCEEDED(hr)) hr = sample ? sample->ConvertToContiguousBuffer(&buffer) : E_POINTER;
        if (SUCCEEDED(hr)) hr = buffer->Lock(&data, nullptr, &size);
        if (FAILED(hr)) {
            error = formatar(tr("the %s did not deliver the frame (%s)"), name_.c_str(), hex_hr(hr).c_str());
            return false;
        }
        unit_.assign(data, data + size);
        buffer->Unlock();
        EncodedFrame f;
        stream_.rewrite(unit_, f.bytes, f.idr);
        if (f.bytes.empty()) return true;  // only parameters: the frame comes next
        if (stream_.reorders()) {
            error = formatar(tr("the %s reorders the frames, and the goggles would show them late"), name_.c_str());
            return false;
        }
        inside_--;
        since_idr_ = f.idr ? 0 : since_idr_ + 1;
        if (skip_ > 0) {
            skip_--;
            return true;
        }
        // An encoder that does not take the request only has an IDR at the next interval, within a second. If not even
        // then, what comes is better than nothing.
        until_idr_ = f.idr ? 0 : std::max(0, until_idr_ - 1);
        if (until_idr_ == 0) ready.push_back(std::move(f));
        return true;
    }

    bool stopped(std::string& error) {
        const HRESULT hr = events_->failure();
        error = FAILED(hr) ? formatar(tr("the %s stopped (%s)"), name_.c_str(), hex_hr(hr).c_str())
                           : formatar(tr("the %s stopped answering"), name_.c_str());
        return false;
    }

    struct Texture {
        ComPtr<ID3D11Texture2D> nv12;
        ComPtr<ID3D11VideoProcessorOutputView> view;
        ComPtr<IMFMediaBuffer> buffer;
    };

    int fps_ = 100;
    double mbps_ = 24;
    bool bt709_ = true, started_ = false;
    std::string card_, driver_, name_, refused_;
    ComPtr<ID3D11Device> dev_;
    ComPtr<ID3D11DeviceContext> ctx_;
    ComPtr<ID3D11VideoDevice> vdev_;
    ComPtr<ID3D11VideoContext> vctx_;
    ComPtr<ID3D11VideoProcessorEnumerator> venum_;
    ComPtr<ID3D11VideoProcessor> vp_;
    ComPtr<ID3D11VideoProcessorInputView> source_;
    Texture textures_[TEXTURES];  // more than one, because the encoder still reads those of the frames that it holds
    ComPtr<IMFDXGIDeviceManager> manager_;
    ComPtr<IMFTransform> mft_;
    ComPtr<ICodecAPI> codec_;
    ComPtr<Events> events_;
    DWORD in_ = 0, out_ = 0;
    h264::GogglesStream stream_;
    h264::Bytes unit_;
    int inside_ = 0;     // frames that went in and have not come out
    int held_ = 0;       // of those, the ones that only come out when others go in
    int skip_ = 0;       // the ones to throw away when they come out, from before the IDR that was asked for
    int until_idr_ = 0;  // for how many frames more to wait for that IDR
    int since_idr_ = 0;  // frames that came out after the last IDR
    int slices_ = 0;
};

}  // namespace media_foundation
