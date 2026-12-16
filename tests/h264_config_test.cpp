#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include "h264_config.h"

int main() {
    const std::vector<uint8_t> header = {
        0x00, 0x00, 0x00, 0x01, 0x67, 0x4d, 0x00, 0x2a, 0xaa,
        0x00, 0x00, 0x01, 0x68, 0xee, 0x3c, 0x80,
    };
    const std::vector<uint8_t> expectedHeader = {
        0x01, 0x4d, 0x00, 0x2a, 0xff, 0xe1, 0x00, 0x05, 0x67, 0x4d, 0x00, 0x2a, 0xaa,
        0x01, 0x00, 0x04, 0x68, 0xee, 0x3c, 0x80,
    };

    std::vector<uint8_t> output;
    std::string error;
    if (!IOPlugin::BuildH264DecoderConfigurationRecord(header.data(), header.size(), output, error) ||
        output != expectedHeader) {
        std::cerr << "avcC conversion failed: " << error << '\n';
        return 1;
    }
    if (!IOPlugin::BuildH264DecoderConfigurationRecord(expectedHeader.data(), expectedHeader.size(), output, error) ||
        output != expectedHeader) {
        std::cerr << "avcC pass-through failed: " << error << '\n';
        return 1;
    }

    // High profile avcC must carry chroma format and bit depth (ISO/IEC 14496-15).
    const std::vector<uint8_t> highHeader = {
        0x00, 0x00, 0x00, 0x01, 0x67, 0x64, 0x00, 0x28, 0xac, 0xd9, 0x40, 0x78, 0x02, 0x27, 0xe5, 0xc0, 0x44,
        0x00, 0x00, 0x03, 0x00, 0x04, 0x00, 0x00, 0x03, 0x00, 0xf0, 0x3c, 0x60, 0xc6, 0x58,
        0x00, 0x00, 0x00, 0x01, 0x68, 0xeb, 0xe3, 0xcb, 0x22, 0xc0,
    };
    if (!IOPlugin::BuildH264DecoderConfigurationRecord(highHeader.data(), highHeader.size(), output, error) ||
        output.size() < 4 || output[1] != 0x64 ||
        !(output[output.size() - 4] == 0xfd && output[output.size() - 3] == 0xf8 &&
          output[output.size() - 2] == 0xf8 && output[output.size() - 1] == 0x00)) {
        std::cerr << "High profile avcC extension missing: " << error << '\n';
        return 1;
    }

    // Trailing zero bytes between NAL units are not part of the NAL unit.
    const std::vector<uint8_t> trailingZeros = {
        0x00, 0x00, 0x00, 0x01, 0x65, 0xaa, 0x00, 0x00,
        0x00, 0x00, 0x01, 0x41, 0xbb,
    };
    const std::vector<uint8_t> expectedTrimmed = {
        0x00, 0x00, 0x00, 0x02, 0x65, 0xaa,
        0x00, 0x00, 0x00, 0x02, 0x41, 0xbb,
    };
    if (!IOPlugin::ConvertH264SampleToLengthPrefixed(trailingZeros.data(), trailingZeros.size(), output, error) ||
        output != expectedTrimmed) {
        std::cerr << "Trailing zero bytes were kept in a NAL unit\n";
        return 1;
    }

    const std::vector<uint8_t> annexB = {
        0x00, 0x00, 0x00, 0x01, 0x09, 0x10,
        0x00, 0x00, 0x01, 0x65, 0xaa, 0xbb,
    };
    const std::vector<uint8_t> expectedSample = {
        0x00, 0x00, 0x00, 0x02, 0x09, 0x10,
        0x00, 0x00, 0x00, 0x03, 0x65, 0xaa, 0xbb,
    };
    if (!IOPlugin::ConvertH264SampleToLengthPrefixed(annexB.data(), annexB.size(), output, error) ||
        output != expectedSample) {
        std::cerr << "H.264 Annex B conversion failed: " << error << '\n';
        return 1;
    }
    if (!IOPlugin::ConvertH264SampleToLengthPrefixed(expectedSample.data(), expectedSample.size(), output, error) ||
        output != expectedSample) {
        std::cerr << "H.264 length-prefixed pass-through failed: " << error << '\n';
        return 1;
    }
    if (!IOPlugin::H264SampleContainsIdr(annexB.data(), annexB.size()) ||
        !IOPlugin::H264SampleContainsIdr(expectedSample.data(), expectedSample.size())) {
        std::cerr << "H.264 IDR detection failed\n";
        return 1;
    }

    const std::vector<uint8_t> invalid = {0x01, 0x02, 0x03};
    if (IOPlugin::ConvertH264SampleToLengthPrefixed(invalid.data(), invalid.size(), output, error) || error.empty()) {
        std::cerr << "Invalid H.264 packet was accepted\n";
        return 1;
    }
    return 0;
}
