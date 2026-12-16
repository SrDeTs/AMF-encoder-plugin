#include "color_info.h"

namespace IOPlugin {

namespace {

bool ValidPrimaries(const int32_t value) {
    return value == 1 || value == 2 || (value >= 4 && value <= 12) || value == 22;
}

bool ValidTransfer(const int32_t value) {
    return value == 1 || value == 2 || (value >= 4 && value <= 18);
}

bool ValidMatrix(const int32_t value) {
    return value == 0 || value == 1 || value == 2 || (value >= 4 && value <= 14);
}

}  // namespace

YuvMatrix ColorInfo::ConversionMatrix() const {
    switch (matrix) {
        case 9:
        case 10:
            return YuvMatrix::Bt2020;
        case 5:
        case 6:
            return YuvMatrix::Bt601;
        case 1:
            return YuvMatrix::Bt709;
        default:
            break;
    }
    // Unspecified matrix: follow the primaries, which Resolve always sets.
    if (primaries == 9) return YuvMatrix::Bt2020;
    if (primaries == 5 || primaries == 6) return YuvMatrix::Bt601;
    return YuvMatrix::Bt709;
}

ColorInfo MakeColorInfo(const bool hasPrimaries, const int32_t primaries, const bool hasTransfer,
                        const int32_t transfer, const bool hasMatrix, const int32_t matrix, const bool fullRange) {
    ColorInfo info;
    info.fullRange = fullRange;
    if (hasPrimaries) info.primaries = ValidPrimaries(primaries) ? primaries : 2;
    if (hasTransfer) info.transfer = ValidTransfer(transfer) ? transfer : 2;
    if (hasMatrix) {
        info.matrix = ValidMatrix(matrix) ? matrix : 2;
    } else if (info.primaries == 9) {
        info.matrix = 9;  // BT.2020 non-constant luminance
    } else if (info.primaries == 5 || info.primaries == 6) {
        info.matrix = 6;
    }
    // Identity/RGB matrix is not valid for 4:2:0 YUV output.
    if (info.matrix == 0) info.matrix = info.primaries == 9 ? 9 : 1;
    return info;
}

}
