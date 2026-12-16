#include "h264_config.h"

#include <limits>

namespace IOPlugin {

namespace {

size_t FindStartCode(const uint8_t* data, const size_t size, const size_t begin, size_t& prefixSize) {
    for (size_t offset = begin; offset + 3 <= size; ++offset) {
        if (offset + 4 <= size && data[offset] == 0 && data[offset + 1] == 0 && data[offset + 2] == 0 &&
            data[offset + 3] == 1) {
            prefixSize = 4;
            return offset;
        }
        if (data[offset] == 0 && data[offset + 1] == 0 && data[offset + 2] == 1) {
            prefixSize = 3;
            return offset;
        }
    }
    return size;
}

void AppendU16(std::vector<uint8_t>& output, const uint16_t value) {
    output.push_back(static_cast<uint8_t>(value >> 8));
    output.push_back(static_cast<uint8_t>(value));
}

void AppendU32(std::vector<uint8_t>& output, const uint32_t value) {
    output.push_back(static_cast<uint8_t>(value >> 24));
    output.push_back(static_cast<uint8_t>(value >> 16));
    output.push_back(static_cast<uint8_t>(value >> 8));
    output.push_back(static_cast<uint8_t>(value));
}

uint32_t ReadU32(const uint8_t* data) {
    return (static_cast<uint32_t>(data[0]) << 24) | (static_cast<uint32_t>(data[1]) << 16) |
           (static_cast<uint32_t>(data[2]) << 8) | static_cast<uint32_t>(data[3]);
}

// Reads the fields of an H.264 SPS that avcC repeats for High profiles.
bool ReadHighProfileSpsFields(const std::vector<uint8_t>& sps, uint32_t& chromaFormat, uint32_t& lumaBitDepthMinus8,
                              uint32_t& chromaBitDepthMinus8) {
    std::vector<uint8_t> rbsp;
    rbsp.reserve(sps.size());
    int zeros = 0;
    for (size_t index = 1; index < sps.size(); ++index) {  // skip the NAL header
        const uint8_t byte = sps[index];
        if (zeros >= 2 && byte == 3) {  // emulation_prevention_three_byte
            zeros = 0;
            continue;
        }
        zeros = byte == 0 ? zeros + 1 : 0;
        rbsp.push_back(byte);
    }

    size_t bit = 0;
    bool overrun = false;
    const auto readBit = [&]() -> uint32_t {
        if (bit >= rbsp.size() * 8) {
            overrun = true;
            return 0;
        }
        const uint32_t value = (rbsp[bit / 8] >> (7 - bit % 8)) & 1U;
        ++bit;
        return value;
    };
    const auto readUe = [&]() -> uint32_t {
        int leadingZeros = 0;
        while (!overrun && readBit() == 0) {
            if (++leadingZeros > 31) {
                overrun = true;
                return 0;
            }
        }
        uint32_t value = 0;
        for (int index = 0; index < leadingZeros; ++index) value = (value << 1) | readBit();
        return (1U << leadingZeros) - 1 + value;
    };

    bit = 24;  // profile_idc, constraint flags, level_idc (NAL header already skipped)
    readUe();  // seq_parameter_set_id
    chromaFormat = readUe();
    if (chromaFormat == 3) readBit();  // separate_colour_plane_flag
    lumaBitDepthMinus8 = readUe();
    chromaBitDepthMinus8 = readUe();
    return !overrun && chromaFormat <= 3 && lumaBitDepthMinus8 <= 6 && chromaBitDepthMinus8 <= 6;
}

bool IsLengthPrefixedSample(const uint8_t* data, const size_t size) {
    size_t offset = 0;
    while (offset < size) {
        if (size - offset < 4) return false;
        const uint32_t naluSize = ReadU32(data + offset);
        offset += 4;
        if (naluSize == 0 || naluSize > size - offset) return false;
        offset += naluSize;
    }
    return offset == size;
}

}  // namespace

bool BuildH264DecoderConfigurationRecord(const uint8_t* data, const size_t size, std::vector<uint8_t>& output,
                                         std::string& error) {
    output.clear();
    error.clear();
    if (data == nullptr || size == 0) {
        error = "H.264 codec header is empty";
        return false;
    }

    if (size >= 7 && data[0] == 1) {
        output.assign(data, data + size);
        return true;
    }

    std::vector<std::vector<uint8_t>> sequenceParameterSets;
    std::vector<std::vector<uint8_t>> pictureParameterSets;
    size_t prefixSize = 0;
    size_t start = FindStartCode(data, size, 0, prefixSize);
    if (start != 0) {
        error = "H.264 codec header is not Annex B or avcC";
        return false;
    }

    while (start != size) {
        const size_t naluStart = start + prefixSize;
        size_t nextPrefixSize = 0;
        const size_t next = FindStartCode(data, size, naluStart, nextPrefixSize);
        size_t naluEnd = next;
        while (naluEnd > naluStart && data[naluEnd - 1] == 0) --naluEnd;
        if (naluStart < naluEnd) {
            const uint8_t type = data[naluStart] & 0x1f;
            if (type == 7) {
                sequenceParameterSets.emplace_back(data + naluStart, data + naluEnd);
            } else if (type == 8) {
                pictureParameterSets.emplace_back(data + naluStart, data + naluEnd);
            }
        }
        start = next;
        prefixSize = nextPrefixSize;
    }

    if (sequenceParameterSets.empty() || pictureParameterSets.empty() ||
        sequenceParameterSets.front().size() < 4) {
        error = "H.264 codec header does not contain valid SPS and PPS units";
        return false;
    }
    if (sequenceParameterSets.size() > 31 || pictureParameterSets.size() > 255) {
        error = "H.264 codec header contains too many parameter sets";
        return false;
    }

    const std::vector<uint8_t>& firstSps = sequenceParameterSets.front();
    output.reserve(size + 8);
    output.push_back(1);
    output.push_back(firstSps[1]);
    output.push_back(firstSps[2]);
    output.push_back(firstSps[3]);
    output.push_back(0xff);  // reserved + four-byte NAL length
    output.push_back(static_cast<uint8_t>(0xe0 | sequenceParameterSets.size()));

    for (const std::vector<uint8_t>& nalu : sequenceParameterSets) {
        if (nalu.size() > std::numeric_limits<uint16_t>::max()) {
            output.clear();
            error = "H.264 SPS is too large";
            return false;
        }
        AppendU16(output, static_cast<uint16_t>(nalu.size()));
        output.insert(output.end(), nalu.begin(), nalu.end());
    }

    output.push_back(static_cast<uint8_t>(pictureParameterSets.size()));
    for (const std::vector<uint8_t>& nalu : pictureParameterSets) {
        if (nalu.size() > std::numeric_limits<uint16_t>::max()) {
            output.clear();
            error = "H.264 PPS is too large";
            return false;
        }
        AppendU16(output, static_cast<uint16_t>(nalu.size()));
        output.insert(output.end(), nalu.begin(), nalu.end());
    }

    // ISO/IEC 14496-15: High, High 10, High 4:2:2 and High 4:4:4 records carry
    // the chroma format and bit depths after the PPS list.
    const uint8_t profileIdc = firstSps[1];
    if (profileIdc == 100 || profileIdc == 110 || profileIdc == 122 || profileIdc == 144) {
        uint32_t chromaFormat = 1;
        uint32_t lumaBitDepthMinus8 = 0;
        uint32_t chromaBitDepthMinus8 = 0;
        if (!ReadHighProfileSpsFields(firstSps, chromaFormat, lumaBitDepthMinus8, chromaBitDepthMinus8)) {
            output.clear();
            error = "H.264 High profile SPS could not be parsed";
            return false;
        }
        output.push_back(static_cast<uint8_t>(0xfc | chromaFormat));
        output.push_back(static_cast<uint8_t>(0xf8 | lumaBitDepthMinus8));
        output.push_back(static_cast<uint8_t>(0xf8 | chromaBitDepthMinus8));
        output.push_back(0);  // numOfSequenceParameterSetExt
    }
    return true;
}

bool ConvertH264SampleToLengthPrefixed(const uint8_t* data, const size_t size, std::vector<uint8_t>& output,
                                      std::string& error) {
    output.clear();
    error.clear();
    if (data == nullptr || size == 0) {
        error = "H.264 encoded packet is empty";
        return false;
    }

    size_t prefixSize = 0;
    size_t start = FindStartCode(data, size, 0, prefixSize);
    if (start != 0) {
        if (!IsLengthPrefixedSample(data, size)) {
            error = "H.264 encoded packet is neither Annex B nor length-prefixed";
            return false;
        }
        output.assign(data, data + size);
        return true;
    }

    output.reserve(size);
    while (start != size) {
        const size_t naluStart = start + prefixSize;
        size_t nextPrefixSize = 0;
        const size_t next = FindStartCode(data, size, naluStart, nextPrefixSize);
        size_t naluEnd = next;
        // trailing_zero_8bits belong to the byte stream, not to the NAL unit.
        while (naluEnd > naluStart && data[naluEnd - 1] == 0) --naluEnd;
        if (naluStart < naluEnd) {
            const size_t naluSize = naluEnd - naluStart;
            if (naluSize > std::numeric_limits<uint32_t>::max()) {
                output.clear();
                error = "H.264 encoded NAL unit is too large";
                return false;
            }
            AppendU32(output, static_cast<uint32_t>(naluSize));
            output.insert(output.end(), data + naluStart, data + naluEnd);
        }
        start = next;
        prefixSize = nextPrefixSize;
    }

    if (output.empty()) {
        error = "H.264 Annex B packet contains no NAL units";
        return false;
    }
    return true;
}

bool H264SampleContainsIdr(const uint8_t* data, const size_t size) {
    if (data == nullptr || size == 0) return false;

    size_t prefixSize = 0;
    size_t start = FindStartCode(data, size, 0, prefixSize);
    if (start == 0) {
        while (start != size) {
            const size_t naluStart = start + prefixSize;
            size_t nextPrefixSize = 0;
            const size_t next = FindStartCode(data, size, naluStart, nextPrefixSize);
            if (naluStart < next && (data[naluStart] & 0x1f) == 5) return true;
            start = next;
            prefixSize = nextPrefixSize;
        }
        return false;
    }

    size_t offset = 0;
    while (offset < size) {
        if (size - offset < 4) return false;
        const uint32_t naluSize = ReadU32(data + offset);
        offset += 4;
        if (naluSize == 0 || naluSize > size - offset) return false;
        if ((data[offset] & 0x1f) == 5) return true;
        offset += naluSize;
    }
    return false;
}

}
