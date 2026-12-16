#pragma once

#include <cstdint>

namespace IOPlugin {

class IPropertyProvider;

// Matrix used when the plugin itself converts Resolve's RGB frames to YUV.
enum class YuvMatrix : uint8_t {
    Bt709,
    Bt601,
    Bt2020,
};

// Colour description of the exported stream, in ITU-T H.273 code points.
// These end up in the bitstream (VUI / sequence header) so players show the
// colours that were graded in Resolve.
struct ColorInfo {
    int32_t primaries{1};
    int32_t transfer{1};
    int32_t matrix{1};
    bool fullRange{false};

    bool hasMasteringDisplay{false};
    // CIE 1931 xy for R, G, B, then white point, as in SMPTE ST 2086.
    double displayPrimaries[3][2]{};
    double whitePoint[2]{};
    double maxLuminance{0.0};  // cd/m2
    double minLuminance{0.0};  // cd/m2
    bool hasContentLight{false};
    uint16_t maxCll{0};
    uint16_t maxFall{0};

    bool IsHdr() const { return transfer == 16 || transfer == 18; }
    YuvMatrix ConversionMatrix() const;
};

// Pure helper so the mapping can be unit tested without Resolve.
// Values outside the H.273 tables become "unspecified" (2) and missing values
// default to BT.709, which is what Resolve uses for an untagged SDR timeline.
ColorInfo MakeColorInfo(bool hasPrimaries, int32_t primaries, bool hasTransfer, int32_t transfer, bool hasMatrix,
                        int32_t matrix, bool fullRange);

// Reads the colour properties Resolve passes to the encoder.
ColorInfo ReadColorInfo(IPropertyProvider* properties, bool fullRange);

}
