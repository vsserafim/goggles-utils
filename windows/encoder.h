// encoder.h: what the VTX engine asks of an H.264 encoder. There are two: the one in the NVIDIA driver, in vtx.h, and
// the one that the driver of any card offers through Windows, in encoder_mf.h, which is experimental.

#pragma once

#include "text.h"

#include <d3d11.h>

#include <cstdint>
#include <string>
#include <vector>

struct EncodedFrame {
    std::vector<uint8_t> bytes;  // an access unit in Annex B
    bool idr = false;
};

struct FrameEncoder {
    uint64_t n = 0;                                         // frames that went in
    double ms_mapear = 0, ms_codificar = 0, ms_buscar = 0;  // of the last one: preparing it, encoding it and getting it back

    virtual ~FrameEncoder() = default;

    // input is the 1920 x 1080 BGRA texture that each call to encode reads.
    virtual bool start(ID3D11Device* dev, ID3D11Texture2D* input, int fps, double mbps, bool bt709, std::string& error) = 0;

    // Encodes what is in the input. ready gets what came out, in order: almost always this same frame, but nothing or an
    // earlier one with an encoder that holds frames. After an idr is asked for, nothing from before it comes out.
    virtual bool encode(bool idr, std::vector<EncodedFrame>& ready, std::string& error) = 0;

    virtual std::string describe() const = 0;  // for the log; empty if there is nothing to say
};
