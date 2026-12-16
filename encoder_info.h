#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include <AMF/core/Surface.h>

namespace IOPlugin {

constexpr uint32_t MakeFourCC(char a, char b, char c, char d) {
    return (static_cast<uint32_t>(static_cast<uint8_t>(a)) << 24) |
           (static_cast<uint32_t>(static_cast<uint8_t>(b)) << 16) |
           (static_cast<uint32_t>(static_cast<uint8_t>(c)) << 8) |
           static_cast<uint32_t>(static_cast<uint8_t>(d));
}

static_assert(MakeFourCC('a', 'v', 'c', '1') == 0x61766331U);

// Values are bit flags so a descriptor can list the modes it supports, and are
// stored in Resolve presets, so existing values must never change.
enum class RateControl : int32_t {
    CQP = 1,
    VBR = 2,     // peak constrained VBR
    CBR = 4,
    QVBR = 8,    // quality VBR: constant quality with a bit rate cap
    HQVBR = 16,  // high quality VBR (uses pre-encode)
    HQCBR = 32,  // high quality CBR (uses pre-encode)
};

constexpr int32_t kAllRateControls = 1 | 2 | 4 | 8 | 16 | 32;

struct EncoderFormat {
    const char* name{};
    int32_t bitDepth{8};
    uint32_t sampleBits{};
    uint32_t colorModel{};
    uint8_t hSubsampling{2};
    uint8_t vSubsampling{2};
    bool advertiseSubsampling{true};
    bool configureInputOnInit{true};
    amf::AMF_SURFACE_FORMAT surfaceFormat{amf::AMF_SURFACE_UNKNOWN};
};

struct PresetOption {
    int32_t value{};
    const char* label{};
};

struct EncoderDescriptor {
    std::array<uint8_t, 16> uuid{};
    const char* group{};
    uint32_t fourCC{};
    const wchar_t* amfComponent{};
    const char* settingsId{};
    int32_t rateControls{};
    int32_t qualityMin{1};
    int32_t qualityDefault{20};
    int32_t qualityMax{51};
    int32_t defaultPreset{};
    // Highest number of consecutive B-frames the encoder exposes (0 = none).
    int32_t maxBFrames{0};
    std::vector<PresetOption> presets{};
    std::vector<EncoderFormat> formats{};
    std::vector<std::string> containers{};
};

}
