#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <random>
#include <vector>

#include "rgb16_to_p010.h"
#include "row_worker_pool.h"

namespace {

void WritePixel(uint8_t* destination, const uint16_t r, const uint16_t g, const uint16_t b) {
    const uint16_t components[] = {
        static_cast<uint16_t>(r << 6),
        static_cast<uint16_t>(g << 6),
        static_cast<uint16_t>(b << 6),
    };
    std::memcpy(destination, components, sizeof(components));
}

uint16_t ReadCode(const uint8_t* source) {
    uint16_t value = 0;
    std::memcpy(&value, source, sizeof(value));
    return value >> 6;
}

bool CheckUniformFrame(const uint16_t r, const uint16_t g, const uint16_t b, const bool fullRange,
                       const uint16_t expectedY, const uint16_t expectedU, const uint16_t expectedV,
                       const IOPlugin::YuvMatrix matrix = IOPlugin::YuvMatrix::Bt709) {
    constexpr size_t sourceStride = 16;
    constexpr size_t yStride = 8;
    constexpr size_t uvStride = 8;
    std::array<uint8_t, sourceStride * 2> source{};
    std::array<uint8_t, yStride * 2> y{};
    std::array<uint8_t, uvStride> uv{};

    for (size_t row = 0; row < 2; ++row) {
        WritePixel(source.data() + row * sourceStride, r, g, b);
        WritePixel(source.data() + row * sourceStride + 6, r, g, b);
    }

    IOPlugin::ConvertRgb16ToP010(source.data(), sourceStride, y.data(), yStride, uv.data(), uvStride, 2, 2,
                                 fullRange, matrix);

    const bool valid = ReadCode(y.data()) == expectedY && ReadCode(y.data() + 2) == expectedY &&
                       ReadCode(y.data() + yStride) == expectedY &&
                       ReadCode(y.data() + yStride + 2) == expectedY && ReadCode(uv.data()) == expectedU &&
                       ReadCode(uv.data() + 2) == expectedV;
    if (!valid) {
        std::cerr << "RGB(" << r << ", " << g << ", " << b << ") produced YUV(" << ReadCode(y.data())
                  << ", " << ReadCode(uv.data()) << ", " << ReadCode(uv.data() + 2) << ")\n";
    }
    return valid;
}

// Splitting a frame between threads must give exactly the single-thread result.
bool CheckThreadedMatchesSingle() {
    constexpr int width = 254;
    constexpr int height = 142;
    const size_t sourceStride = static_cast<size_t>(width) * 6 + 10;
    const size_t yStride = static_cast<size_t>(width) * 2 + 32;
    const size_t uvStride = yStride;
    std::vector<uint8_t> source(sourceStride * height);
    std::mt19937 random(7);
    for (auto& byte : source) byte = static_cast<uint8_t>(random());

    std::vector<uint8_t> ySingle(yStride * height), uvSingle(uvStride * height / 2);
    std::vector<uint8_t> yThreaded(ySingle.size()), uvThreaded(uvSingle.size());
    IOPlugin::ConvertRgb16ToP010(source.data(), sourceStride, ySingle.data(), yStride, uvSingle.data(), uvStride, width,
                                 height, false, IOPlugin::YuvMatrix::Bt2020);
    IOPlugin::RowWorkerPool pool(4);
    pool.Run(height / 2, [&](int begin, int end) {
        IOPlugin::ConvertRgb16ToP010Rows(source.data(), sourceStride, yThreaded.data(), yStride, uvThreaded.data(),
                                         uvStride, width, height, false, IOPlugin::YuvMatrix::Bt2020, begin, end);
    });
    const bool same = ySingle == yThreaded && uvSingle == uvThreaded;
    if (!same) std::cerr << "Threaded conversion differs from single-thread conversion\n";
    return same;
}

}

int main() {
    bool valid = true;
    valid &= CheckUniformFrame(64, 64, 64, false, 64, 512, 512);
    valid &= CheckUniformFrame(940, 940, 940, false, 940, 512, 512);
    valid &= CheckUniformFrame(940, 64, 64, false, 250, 409, 960);
    valid &= CheckUniformFrame(1023, 0, 0, true, 217, 395, 1023);
    // BT.2020 non-constant luminance: pure red in video range.
    valid &= CheckUniformFrame(940, 64, 64, false, 294, 387, 960, IOPlugin::YuvMatrix::Bt2020);
    // BT.601: pure red in video range.
    valid &= CheckUniformFrame(940, 64, 64, false, 326, 361, 960, IOPlugin::YuvMatrix::Bt601);
    valid &= CheckThreadedMatchesSingle();
    return valid ? 0 : 1;
}
