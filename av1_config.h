#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace IOPlugin {

struct Av1SequenceInfo {
    uint8_t profile{};
    uint8_t level{};
    uint8_t tier{};
    bool highBitDepth{};
    bool twelveBit{};
    bool monochrome{};
    bool subsamplingX{true};
    bool subsamplingY{true};
    uint8_t chromaSamplePosition{};
};

// Parses an AV1 sequence header OBU payload (without the OBU header).
bool ParseAv1SequenceHeader(const uint8_t* payload, size_t size, Av1SequenceInfo& info);

// Builds an AV1CodecConfigurationRecord (av1C) from AMF's extra data, which is
// either a sequence header OBU (low overhead format) or already an av1C.
// The record fields come from the sequence header itself, so they always match
// the stream.
bool BuildAv1CodecConfigurationRecord(const uint8_t* data, size_t size, std::vector<uint8_t>& output,
                                      std::string& error);

// Prepares an encoded temporal unit for MP4/MOV/MKV: removes temporal delimiter
// and padding OBUs (the containers forbid them in samples) and makes sure every
// OBU carries its size field.
bool ConvertAv1SampleForContainer(const uint8_t* data, size_t size, std::vector<uint8_t>& output, std::string& error);

}
