// h264.h: what the app does with H.264 without decoding it: finds the NAL units, and puts the video of any
// encoder in the shape that the goggles are known to take.
//
// That shape is the one that comes out of NVENC with the settings in vtx.h, tested on real goggles: an access unit
// delimiter, the SPS and the PPS before each IDR, and the slices, with nothing else. The SPS says that no picture is
// reordered, so that the decoder does not hold any back, and which color matrix was used. Other encoders leave that
// out or say it in their own way, so the end of the SPS, the VUI, is written again here.

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace h264 {

using Bytes = std::vector<uint8_t>;

enum NalType { SLICE = 1, IDR = 5, SPS = 7, PPS = 8 };

struct Nal {
    size_t inicio;     // where the start code begins, 00 00 01 or 00 00 00 01
    size_t cabecalho;  // the byte right after it
};

inline std::vector<Nal> achar_nals(const Bytes& b) {
    std::vector<Nal> r;
    for (size_t i = 0; i + 3 < b.size();) {
        if (b[i] || b[i + 1] || b[i + 2] != 1) {
            i++;
            continue;
        }
        r.push_back({i > 0 && b[i - 1] == 0 ? i - 1 : i, i + 3});
        i += 3;
    }
    return r;
}

// --- Bits -----------------------------------------------------------------------------------

// Reads a NAL without its start code, skipping the bytes that prevent a false one.
class BitReader {
public:
    BitReader(const uint8_t* nal, size_t n) {
        size_t zeros = 0;
        for (size_t i = 0; i < n; i++) {
            if (zeros >= 2 && nal[i] == 3) {
                zeros = 0;
                continue;
            }
            zeros = nal[i] == 0 ? zeros + 1 : 0;
            bytes_.push_back(nal[i]);
        }
    }

    uint32_t bits(int n) {
        uint32_t v = 0;
        for (; n > 0; n--, at_++) {
            if (at_ / 8 >= bytes_.size()) {
                past_the_end_ = true;
                return 0;
            }
            v = (v << 1) | ((bytes_[at_ / 8] >> (7 - at_ % 8)) & 1);
        }
        return v;
    }

    uint32_t ue() {
        int zeros = 0;
        while (zeros < 32 && !bits(1) && !past_the_end_) zeros++;
        if (zeros == 32) past_the_end_ = true;
        return past_the_end_ ? 0 : (uint32_t)((1ull << zeros) - 1 + bits(zeros));
    }

    int32_t se() {
        const uint32_t v = ue();
        return v & 1 ? (int32_t)(v / 2 + 1) : -(int32_t)(v / 2);
    }

    size_t at() const { return at_; }
    void rewind() { at_ = 0; }
    bool ok() const { return !past_the_end_; }

private:
    Bytes bytes_;
    size_t at_ = 0;
    bool past_the_end_ = false;
};

class BitWriter {
public:
    void bits(uint32_t v, int n) {
        for (int i = n - 1; i >= 0; i--, at_++) {
            if (at_ % 8 == 0) bytes_.push_back(0);
            bytes_.back() |= uint8_t(((v >> i) & 1) << (7 - at_ % 8));
        }
    }

    void ue(uint32_t v) {
        int n = 0;
        while (((uint64_t)v + 1) >> (n + 1)) n++;
        bits(0, n);
        bits(v + 1, n + 1);
    }

    // The NAL, with the stop bit and the bytes that prevent a false start code.
    Bytes nal() {
        bits(1, 1);
        Bytes r;
        size_t zeros = 0;
        for (const uint8_t b : bytes_) {
            if (zeros >= 2 && b <= 3) {
                r.push_back(3);
                zeros = 0;
            }
            zeros = b == 0 ? zeros + 1 : 0;
            r.push_back(b);
        }
        return r;
    }

private:
    Bytes bytes_;
    size_t at_ = 0;
};

// --- The SPS --------------------------------------------------------------------------------

struct SpsInfo {
    int profile = 0, level = 0;
    uint32_t references = 0;
    size_t vui_flag = 0;  // the position of the bit that says whether there is a VUI
};

// Without the start code. Empty if it is malformed.
inline std::optional<SpsInfo> read_sps(BitReader& r) {
    SpsInfo s;
    r.bits(8);  // the header of the NAL
    s.profile = (int)r.bits(8);
    r.bits(8);  // the constraints
    s.level = (int)r.bits(8);
    r.ue();  // seq_parameter_set_id
    const int high[] = {100, 110, 122, 244, 44, 83, 86, 118, 128, 138, 139, 134, 135};
    if (std::find(std::begin(high), std::end(high), s.profile) != std::end(high)) {
        const uint32_t chroma = r.ue();
        if (chroma == 3) r.bits(1);
        r.ue();
        r.ue();  // the bit depths
        r.bits(1);
        if (r.bits(1)) {  // the scaling matrices
            for (int i = 0; i < (chroma == 3 ? 12 : 8); i++) {
                if (!r.bits(1)) continue;
                for (int j = 0, last = 8, next = 8; j < (i < 6 ? 16 : 64) && r.ok(); j++) {
                    if (next) next = (last + r.se() + 256) % 256;
                    if (next) last = next;
                }
            }
        }
    }
    r.ue();  // log2_max_frame_num
    const uint32_t order = r.ue();
    if (order == 0) {
        r.ue();
    } else if (order == 1) {
        r.bits(1);
        r.se();
        r.se();
        for (uint32_t n = r.ue(); n > 0 && r.ok(); n--) r.se();
    }
    s.references = r.ue();
    r.bits(1);
    r.ue();
    r.ue();                      // the size, in macroblocks
    if (!r.bits(1)) r.bits(1);   // frame_mbs_only_flag, and mb_adaptive_frame_field_flag
    r.bits(1);                   // direct_8x8_inference_flag
    if (r.bits(1))
        for (int i = 0; i < 4; i++) r.ue();  // the crop
    s.vui_flag = r.at();
    r.bits(1);
    if (!r.ok()) return {};
    return s;
}

// The same SPS, with the VUI that the goggles are known to take. Empty if it is malformed.
inline Bytes with_our_vui(const uint8_t* nal, size_t n, int fps, bool bt709, SpsInfo* info = nullptr) {
    BitReader r(nal, n);
    const auto s = read_sps(r);
    if (!s) return {};
    if (info) *info = *s;
    BitWriter w;
    r.rewind();
    for (size_t i = 0; i < s->vui_flag; i++) w.bits(r.bits(1), 1);
    w.bits(1, 1);
    w.bits(1, 1);  // the aspect ratio: square pixels
    w.bits(1, 8);
    w.bits(0, 1);  // no overscan information
    w.bits(1, 1);  // the video signal: unspecified format, from 16 to 235, and only the matrix of the color
    w.bits(5, 3);
    w.bits(0, 1);
    w.bits(1, 1);
    w.bits(2, 8);
    w.bits(2, 8);
    w.bits(bt709 ? 1 : 5, 8);
    w.bits(0, 1);  // no position of the chroma samples
    w.bits(1, 1);  // the timing: a frame every two ticks
    w.bits(1, 32);
    w.bits(2u * (uint32_t)fps, 32);
    w.bits(1, 1);
    w.bits(0, 2);  // no HRD
    w.bits(0, 1);  // no pic_struct
    w.bits(1, 1);  // the restrictions
    w.bits(1, 1);
    w.ue(0);
    w.ue(0);
    w.ue(13);
    w.ue(9);
    w.ue(0);  // no picture is reordered
    w.ue(std::max<uint32_t>(s->references, 1));
    return w.nal();
}

// --- The video for the goggles --------------------------------------------------------------

class GogglesStream {
public:
    GogglesStream(int fps = 100, bool bt709 = true) : fps_(fps), bt709_(bt709) {}

    // Takes an access unit in Annex B, or only the parameters, which some encoders deliver apart from the video. In the
    // latter case, there are no slices and out is left empty.
    void rewrite(const Bytes& unit, Bytes& out, bool& idr) {
        const auto nals = achar_nals(unit);
        idr = false;
        slices_ = 0;
        out.clear();
        Bytes slices;
        for (size_t i = 0; i < nals.size(); i++) {
            const size_t from = nals[i].cabecalho;
            size_t to = i + 1 < nals.size() ? nals[i + 1].inicio : unit.size();
            while (to > from && unit[to - 1] == 0) to--;  // a NAL does not end in zero: these are padding
            if (to == from) continue;
            const uint8_t* nal = unit.data() + from;
            const int type = nal[0] & 0x1f;
            if (type == SPS) {
                const Bytes sps = with_our_vui(nal, to - from, fps_, bt709_, &info_);
                if (sps.empty()) continue;
                parameters_.clear();
                add(parameters_, sps.data(), sps.size());
                has_sps_ = true;
                has_pps_ = false;
            } else if (type == PPS && has_sps_) {
                add(parameters_, nal, to - from);
                has_pps_ = true;
            } else if (type >= SLICE && type <= IDR) {
                idr = idr || type == IDR;
                slices_++;
                BitReader r(nal, std::min<size_t>(to - from, 16));
                r.bits(8);
                r.ue();
                if (r.ue() % 5 == 1) reorders_ = true;  // a B slice
                add(slices, nal, to - from);
            }
        }
        if (slices.empty()) return;
        const uint8_t delimiter[] = {9, uint8_t(idr ? 0x10 : 0x30)};  // what is inside: I, or I and P
        add(out, delimiter, sizeof delimiter);
        if (idr) out.insert(out.end(), parameters_.begin(), parameters_.end());
        out.insert(out.end(), slices.begin(), slices.end());
    }

    bool has_parameters() const { return has_sps_ && has_pps_; }
    bool reorders() const { return reorders_; }  // whether a B picture ever came, which the goggles would show late
    const SpsInfo& info() const { return info_; }
    int slices() const { return slices_; }  // of the last unit

private:
    static void add(Bytes& b, const uint8_t* nal, size_t n) {
        const uint8_t start[] = {0, 0, 0, 1};
        b.insert(b.end(), start, start + 4);
        b.insert(b.end(), nal, nal + n);
    }

    int fps_;
    bool bt709_;
    Bytes parameters_;  // the last SPS, already rewritten, and its PPS
    SpsInfo info_;
    int slices_ = 0;
    bool has_sps_ = false, has_pps_ = false, reorders_ = false;
};

}  // namespace h264
