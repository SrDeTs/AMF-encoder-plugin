#include "av1_config.h"

namespace IOPlugin {

namespace {

constexpr uint8_t kObuSequenceHeader = 1;
constexpr uint8_t kObuTemporalDelimiter = 2;
constexpr uint8_t kObuPadding = 15;

class BitReader {
   public:
    BitReader(const uint8_t* data, const size_t size) : data(data), size(size) {}

    uint32_t Read(const int bits) {
        uint32_t value = 0;
        for (int index = 0; index < bits; ++index) {
            if (position >= size * 8) {
                overrun = true;
                return 0;
            }
            const uint8_t byte = data[position / 8];
            value = (value << 1) | ((byte >> (7 - position % 8)) & 1U);
            ++position;
        }
        return value;
    }

    bool Flag() { return Read(1) != 0; }

    uint32_t Uvlc() {
        int leadingZeros = 0;
        while (!overrun && Read(1) == 0) {
            if (++leadingZeros >= 32) {
                overrun = true;
                return 0;
            }
        }
        if (leadingZeros == 0) return 0;
        return Read(leadingZeros) + ((1U << leadingZeros) - 1);
    }

    bool Overrun() const { return overrun; }

   private:
    const uint8_t* data;
    size_t size;
    size_t position{0};
    bool overrun{false};
};

bool ReadLeb128(const uint8_t* data, const size_t size, size_t& offset, uint64_t& value) {
    value = 0;
    for (int index = 0; index < 8; ++index) {
        if (offset >= size) return false;
        const uint8_t byte = data[offset++];
        value |= static_cast<uint64_t>(byte & 0x7f) << (index * 7);
        if ((byte & 0x80) == 0) return true;
    }
    return false;
}

void WriteLeb128(std::vector<uint8_t>& output, uint64_t value) {
    do {
        uint8_t byte = value & 0x7f;
        value >>= 7;
        if (value != 0) byte |= 0x80;
        output.push_back(byte);
    } while (value != 0);
}

struct Obu {
    uint8_t type{};
    const uint8_t* header{};  // OBU header (1 or 2 bytes)
    size_t headerSize{};
    const uint8_t* payload{};
    size_t payloadSize{};
};

// Iterates OBUs in a low overhead bitstream. An OBU without a size field
// extends to the end of the buffer, as the AV1 specification allows for the
// last OBU.
bool NextObu(const uint8_t* data, const size_t size, size_t& offset, Obu& obu) {
    if (offset >= size) return false;
    const uint8_t first = data[offset];
    if ((first & 0x80) != 0) return false;  // forbidden bit
    obu.type = static_cast<uint8_t>((first >> 3) & 0x0f);
    const bool extension = (first & 0x04) != 0;
    const bool hasSize = (first & 0x02) != 0;
    obu.header = data + offset;
    obu.headerSize = extension ? 2 : 1;
    size_t cursor = offset + obu.headerSize;
    if (cursor > size) return false;
    uint64_t payloadSize = size - cursor;
    if (hasSize && !ReadLeb128(data, size, cursor, payloadSize)) return false;
    if (payloadSize > size - cursor) return false;
    obu.payload = data + cursor;
    obu.payloadSize = static_cast<size_t>(payloadSize);
    offset = cursor + obu.payloadSize;
    return true;
}

void AppendObuWithSize(std::vector<uint8_t>& output, const Obu& obu) {
    output.push_back(static_cast<uint8_t>(obu.header[0] | 0x02));
    if (obu.headerSize == 2) output.push_back(obu.header[1]);
    WriteLeb128(output, obu.payloadSize);
    output.insert(output.end(), obu.payload, obu.payload + obu.payloadSize);
}

}  // namespace

bool ParseAv1SequenceHeader(const uint8_t* payload, const size_t size, Av1SequenceInfo& info) {
    if (payload == nullptr || size == 0) return false;
    BitReader bits(payload, size);
    info = {};
    info.profile = static_cast<uint8_t>(bits.Read(3));
    bits.Read(1);  // still_picture
    const bool reducedStillPictureHeader = bits.Flag();
    if (reducedStillPictureHeader) {
        info.level = static_cast<uint8_t>(bits.Read(5));
    } else {
        bool decoderModelInfoPresent = false;
        int bufferDelayLength = 0;
        if (bits.Flag()) {  // timing_info_present_flag
            bits.Read(32);  // num_units_in_display_tick
            bits.Read(32);  // time_scale
            if (bits.Flag()) bits.Uvlc();  // equal_picture_interval -> num_ticks_per_picture_minus_1
            decoderModelInfoPresent = bits.Flag();
            if (decoderModelInfoPresent) {
                bufferDelayLength = static_cast<int>(bits.Read(5)) + 1;
                bits.Read(32);  // num_units_in_decoding_tick
                bits.Read(5);   // buffer_removal_time_length_minus_1
                bits.Read(5);   // frame_presentation_time_length_minus_1
            }
        }
        const bool initialDisplayDelayPresent = bits.Flag();
        const int operatingPoints = static_cast<int>(bits.Read(5)) + 1;
        for (int index = 0; index < operatingPoints; ++index) {
            bits.Read(12);  // operating_point_idc
            const auto level = static_cast<uint8_t>(bits.Read(5));
            uint8_t tier = 0;
            if (level > 7) tier = static_cast<uint8_t>(bits.Read(1));
            if (decoderModelInfoPresent && bits.Flag()) {
                bits.Read(bufferDelayLength);  // decoder_buffer_delay
                bits.Read(bufferDelayLength);  // encoder_buffer_delay
                bits.Read(1);                  // low_delay_mode_flag
            }
            if (initialDisplayDelayPresent && bits.Flag()) bits.Read(4);
            if (index == 0) {
                info.level = level;
                info.tier = tier;
            }
        }
    }

    const int widthBits = static_cast<int>(bits.Read(4)) + 1;
    const int heightBits = static_cast<int>(bits.Read(4)) + 1;
    bits.Read(widthBits);
    bits.Read(heightBits);
    if (!reducedStillPictureHeader && bits.Flag()) {  // frame_id_numbers_present_flag
        bits.Read(4);
        bits.Read(3);
    }
    bits.Read(1);  // use_128x128_superblock
    bits.Read(1);  // enable_filter_intra
    bits.Read(1);  // enable_intra_edge_filter
    bool enableOrderHint = false;
    if (!reducedStillPictureHeader) {
        bits.Read(1);  // enable_interintra_compound
        bits.Read(1);  // enable_masked_compound
        bits.Read(1);  // enable_warped_motion
        bits.Read(1);  // enable_dual_filter
        enableOrderHint = bits.Flag();
        if (enableOrderHint) {
            bits.Read(1);  // enable_jnt_comp
            bits.Read(1);  // enable_ref_frame_mvs
        }
        uint32_t forceScreenContentTools = 2;
        if (!bits.Flag()) forceScreenContentTools = bits.Read(1);  // seq_choose_screen_content_tools
        if (forceScreenContentTools > 0) {
            if (!bits.Flag()) bits.Read(1);  // seq_choose_integer_mv / seq_force_integer_mv
        }
        if (enableOrderHint) bits.Read(3);
    }
    bits.Read(1);  // enable_superres
    bits.Read(1);  // enable_cdef
    bits.Read(1);  // enable_restoration

    // color_config()
    info.highBitDepth = bits.Flag();
    if (info.profile == 2 && info.highBitDepth) info.twelveBit = bits.Flag();
    info.monochrome = info.profile == 1 ? false : bits.Flag();
    uint32_t primaries = 2;
    uint32_t transfer = 2;
    uint32_t matrix = 2;
    if (bits.Flag()) {
        primaries = bits.Read(8);
        transfer = bits.Read(8);
        matrix = bits.Read(8);
    }
    if (info.monochrome) {
        bits.Read(1);  // color_range
        info.subsamplingX = true;
        info.subsamplingY = true;
        info.chromaSamplePosition = 0;
    } else if (primaries == 1 && transfer == 13 && matrix == 0) {
        info.subsamplingX = false;
        info.subsamplingY = false;
    } else {
        bits.Read(1);  // color_range
        if (info.profile == 0) {
            info.subsamplingX = true;
            info.subsamplingY = true;
        } else if (info.profile == 1) {
            info.subsamplingX = false;
            info.subsamplingY = false;
        } else if (info.twelveBit) {
            info.subsamplingX = bits.Flag();
            info.subsamplingY = info.subsamplingX ? bits.Flag() : false;
        } else {
            info.subsamplingX = true;
            info.subsamplingY = false;
        }
        if (info.subsamplingX && info.subsamplingY) info.chromaSamplePosition = static_cast<uint8_t>(bits.Read(2));
    }
    return !bits.Overrun();
}

bool BuildAv1CodecConfigurationRecord(const uint8_t* data, const size_t size, std::vector<uint8_t>& output,
                                      std::string& error) {
    output.clear();
    error.clear();
    if (data == nullptr || size == 0) {
        error = "AV1 codec header is empty";
        return false;
    }
    if (size >= 4 && data[0] == 0x81) {
        output.assign(data, data + size);
        return true;
    }

    size_t offset = 0;
    Obu obu;
    while (NextObu(data, size, offset, obu)) {
        if (obu.type != kObuSequenceHeader) continue;
        Av1SequenceInfo info;
        if (!ParseAv1SequenceHeader(obu.payload, obu.payloadSize, info)) {
            error = "AV1 sequence header could not be parsed";
            return false;
        }
        output.push_back(0x81);  // marker + version 1
        output.push_back(static_cast<uint8_t>((info.profile << 5) | (info.level & 0x1f)));
        output.push_back(static_cast<uint8_t>((info.tier << 7) | (info.highBitDepth ? 0x40 : 0) |
                                              (info.twelveBit ? 0x20 : 0) | (info.monochrome ? 0x10 : 0) |
                                              (info.subsamplingX ? 0x08 : 0) | (info.subsamplingY ? 0x04 : 0) |
                                              (info.chromaSamplePosition & 0x03)));
        output.push_back(0x00);  // no initial_presentation_delay
        AppendObuWithSize(output, obu);
        return true;
    }
    error = "AV1 codec header does not contain a sequence header OBU";
    return false;
}

bool ConvertAv1SampleForContainer(const uint8_t* data, const size_t size, std::vector<uint8_t>& output,
                                  std::string& error) {
    output.clear();
    error.clear();
    if (data == nullptr || size == 0) {
        error = "AV1 encoded packet is empty";
        return false;
    }
    output.reserve(size + 8);
    size_t offset = 0;
    Obu obu;
    while (offset < size) {
        if (!NextObu(data, size, offset, obu)) {
            output.clear();
            error = "AV1 encoded packet contains a malformed OBU";
            return false;
        }
        if (obu.type == kObuTemporalDelimiter || obu.type == kObuPadding) continue;
        AppendObuWithSize(output, obu);
    }
    if (output.empty()) {
        error = "AV1 encoded packet contains no frame data";
        return false;
    }
    return true;
}

}
