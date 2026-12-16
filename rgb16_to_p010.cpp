#include "rgb16_to_p010.h"

#include <algorithm>
#include <cstring>

namespace IOPlugin {

namespace {

struct Coefficients {
    int64_t kr;
    int64_t kg;
    int64_t kb;
    int64_t uFull;
    int64_t vFull;
    int64_t uLimited;
    int64_t vLimited;
};

// Q16 luma weights and Q16 chroma scales: 1 / (2 (1 - Kb)), 1 / (2 (1 - Kr)),
// times 224 / 219 for limited range.
constexpr Coefficients kBt709{13933, 46871, 4732, 35318, 41615, 36124, 42566};
constexpr Coefficients kBt601{19595, 38470, 7471, 36984, 46745, 37829, 47812};
constexpr Coefficients kBt2020{17216, 44434, 3886, 34834, 44443, 35629, 45458};

const Coefficients& CoefficientsFor(const YuvMatrix matrix) {
    switch (matrix) {
        case YuvMatrix::Bt601: return kBt601;
        case YuvMatrix::Bt2020: return kBt2020;
        case YuvMatrix::Bt709:
        default: return kBt709;
    }
}

struct Rgb16 {
    int64_t r;
    int64_t g;
    int64_t b;
};

// Input samples are 16-bit with the 10-bit code in the top bits. Keep all 16
// bits so gradients do not band before the encoder sees them.
inline Rgb16 ReadRgb16(const uint8_t* pixel, const int64_t minimum, const int64_t maximum) {
    uint16_t components[3]{};
    std::memcpy(components, pixel, sizeof(components));
    return {
        std::clamp<int64_t>(components[0], minimum, maximum),
        std::clamp<int64_t>(components[1], minimum, maximum),
        std::clamp<int64_t>(components[2], minimum, maximum),
    };
}

inline int64_t RoundShift(const int64_t value, const int shift) {
    const int64_t half = int64_t(1) << (shift - 1);
    return value >= 0 ? (value + half) >> shift : -((-value + half) >> shift);
}

inline void Store(uint8_t* destination, const int64_t code10) {
    const auto value = static_cast<uint16_t>(code10 << 6);
    std::memcpy(destination, &value, sizeof(value));
}

}  // namespace

void ConvertRgb16ToP010Rows(const uint8_t* source, const size_t sourceStride, uint8_t* destinationY,
                            const size_t destinationYStride, uint8_t* destinationUv,
                            const size_t destinationUvStride, const int width, const int height,
                            const bool fullRange, const YuvMatrix matrix, const int firstChromaRow,
                            const int endChromaRow) {
    const Coefficients& k = CoefficientsFor(matrix);
    const int64_t inputMinimum = fullRange ? 0 : (int64_t(64) << 6);
    const int64_t inputMaximum = fullRange ? 65535 : (int64_t(940) << 6);
    const int64_t lumaMinimum = fullRange ? 0 : 64;
    const int64_t lumaMaximum = fullRange ? 1023 : 940;
    const int64_t chromaMinimum = fullRange ? 0 : 64;
    const int64_t chromaMaximum = fullRange ? 1023 : 960;
    const int64_t uScale = fullRange ? k.uFull : k.uLimited;
    const int64_t vScale = fullRange ? k.vFull : k.vLimited;
    const int lastChromaRow = std::min(endChromaRow, height / 2);

    for (int row = std::max(firstChromaRow, 0); row < lastChromaRow; ++row) {
        uint8_t* yTop = destinationY + static_cast<size_t>(row * 2) * destinationYStride;
        uint8_t* yBottom = yTop + destinationYStride;
        uint8_t* uvRow = destinationUv + static_cast<size_t>(row) * destinationUvStride;
        const uint8_t* top = source + static_cast<size_t>(row * 2) * sourceStride;
        const uint8_t* bottom = top + sourceStride;

        for (int column = 0; column < width / 2; ++column) {
            const size_t even = static_cast<size_t>(column * 2) * 6;
            const size_t odd = even + 6;
            const size_t left = column > 0 ? even - 6 : even;
            const Rgb16 te = ReadRgb16(top + even, inputMinimum, inputMaximum);
            const Rgb16 to = ReadRgb16(top + odd, inputMinimum, inputMaximum);
            const Rgb16 tl = ReadRgb16(top + left, inputMinimum, inputMaximum);
            const Rgb16 be = ReadRgb16(bottom + even, inputMinimum, inputMaximum);
            const Rgb16 bo = ReadRgb16(bottom + odd, inputMinimum, inputMaximum);
            const Rgb16 bl = ReadRgb16(bottom + left, inputMinimum, inputMaximum);

            const auto luma = [&](const Rgb16& p) {
                return std::clamp(RoundShift(k.kr * p.r + k.kg * p.g + k.kb * p.b, 22), lumaMinimum, lumaMaximum);
            };
            const size_t yOffset = static_cast<size_t>(column * 2) * 2;
            Store(yTop + yOffset, luma(te));
            Store(yTop + yOffset + 2, luma(to));
            Store(yBottom + yOffset, luma(be));
            Store(yBottom + yOffset + 2, luma(bo));

            // [1 2 1] horizontally around the even (co-sited) column, averaged
            // over the two rows: weights sum to 8.
            const int64_t r = tl.r + 2 * te.r + to.r + bl.r + 2 * be.r + bo.r;
            const int64_t g = tl.g + 2 * te.g + to.g + bl.g + 2 * be.g + bo.g;
            const int64_t b = tl.b + 2 * te.b + to.b + bl.b + 2 * be.b + bo.b;
            // Units: 10-bit code * 2^25 (6 fractional input bits, 3 for the
            // filter sum, 16 for the coefficients).
            const int64_t y = k.kr * r + k.kg * g + k.kb * b;
            const int64_t u = 512 + RoundShift(((b << 16) - y) * uScale, 41);
            const int64_t v = 512 + RoundShift(((r << 16) - y) * vScale, 41);
            Store(uvRow + static_cast<size_t>(column) * 4, std::clamp(u, chromaMinimum, chromaMaximum));
            Store(uvRow + static_cast<size_t>(column) * 4 + 2, std::clamp(v, chromaMinimum, chromaMaximum));
        }
    }
}

void ConvertRgb16ToP010(const uint8_t* source, const size_t sourceStride, uint8_t* destinationY,
                        const size_t destinationYStride, uint8_t* destinationUv, const size_t destinationUvStride,
                        const int width, const int height, const bool fullRange, const YuvMatrix matrix) {
    ConvertRgb16ToP010Rows(source, sourceStride, destinationY, destinationYStride, destinationUv,
                           destinationUvStride, width, height, fullRange, matrix, 0, height / 2);
}

}
