#include <algorithm>

#include "color_info.h"
#include "wrapper/plugin_api.h"

namespace IOPlugin {

namespace {

bool ReadInteger(IPropertyProvider* properties, PropertyID id, int32_t& value) {
    PropertyType type = propTypeNull;
    const void* data = nullptr;
    int count = 0;
    if (properties->GetProperty(id, &type, &data, &count) != errNone || data == nullptr || count < 1) return false;
    switch (type) {
        case propTypeInt8: value = *static_cast<const int8_t*>(data); return true;
        case propTypeUInt8: value = *static_cast<const uint8_t*>(data); return true;
        case propTypeInt16: value = *static_cast<const int16_t*>(data); return true;
        case propTypeUInt16: value = *static_cast<const uint16_t*>(data); return true;
        case propTypeInt32: value = *static_cast<const int32_t*>(data); return true;
        case propTypeUInt32: value = static_cast<int32_t>(*static_cast<const uint32_t*>(data)); return true;
        default: return false;
    }
}

// The SDK documents the HDR values as "float array" but has no float property
// type, so accept doubles and fall back to reading raw 32-bit floats.
int ReadReals(IPropertyProvider* properties, PropertyID id, double* values, const int maximum) {
    PropertyType type = propTypeNull;
    const void* data = nullptr;
    int count = 0;
    if (properties->GetProperty(id, &type, &data, &count) != errNone || data == nullptr || count < 1) return 0;
    const int used = std::min(count, maximum);
    if (type == propTypeDouble) {
        for (int index = 0; index < used; ++index) values[index] = static_cast<const double*>(data)[index];
        return used;
    }
    if (type == propTypeUInt32 || type == propTypeInt32) {
        for (int index = 0; index < used; ++index) values[index] = static_cast<const float*>(data)[index];
        return used;
    }
    return 0;
}

}  // namespace

ColorInfo ReadColorInfo(IPropertyProvider* properties, const bool fullRange) {
    if (properties == nullptr) return MakeColorInfo(false, 0, false, 0, false, 0, fullRange);

    int32_t primaries = 0;
    int32_t transfer = 0;
    int32_t matrix = 0;
    const bool hasPrimaries = ReadInteger(properties, pIOPropColorPrimaries, primaries);
    const bool hasTransfer = ReadInteger(properties, pIOTransferCharacteristics, transfer);
    const bool hasMatrix = ReadInteger(properties, pIOColorMatrix, matrix);
    ColorInfo info = MakeColorInfo(hasPrimaries, primaries, hasTransfer, transfer, hasMatrix, matrix, fullRange);

    double primaryValues[6]{};
    double whiteValues[2]{};
    double luminance[2]{};
    const int primaryCount = ReadReals(properties, pIOPropHDRPrimaries, primaryValues, 6);
    const int whiteCount = ReadReals(properties, pIOPropHDRWhitePoint, whiteValues, 2);
    const int luminanceCount = ReadReals(properties, pIOPropHDRMasterLum, luminance, 2);
    const auto inUnitRange = [](const double value) { return value > 0.0 && value < 1.0; };
    if (primaryCount == 6 && whiteCount == 2 && luminanceCount >= 1 &&
        std::all_of(primaryValues, primaryValues + 6, inUnitRange) && inUnitRange(whiteValues[0]) &&
        inUnitRange(whiteValues[1])) {
        info.hasMasteringDisplay = true;
        for (int index = 0; index < 3; ++index) {
            info.displayPrimaries[index][0] = primaryValues[index * 2];
            info.displayPrimaries[index][1] = primaryValues[index * 2 + 1];
        }
        info.whitePoint[0] = whiteValues[0];
        info.whitePoint[1] = whiteValues[1];
        // Resolve may send [min, max] or [max, min]; keep the larger one as max.
        const double first = luminance[0];
        const double second = luminanceCount > 1 ? luminance[1] : 0.0;
        info.maxLuminance = std::max(first, second);
        info.minLuminance = std::min(first, second);
    }

    int32_t maxCll = 0;
    int32_t maxFall = 0;
    const bool hasCll = ReadInteger(properties, pIOPropHDRMaxCLL, maxCll);
    const bool hasFall = ReadInteger(properties, pIOPropHDRMaxFALL, maxFall);
    if (hasCll || hasFall) {
        info.hasContentLight = true;
        info.maxCll = static_cast<uint16_t>(std::clamp(maxCll, 0, 65535));
        info.maxFall = static_cast<uint16_t>(std::clamp(maxFall, 0, 65535));
    }
    return info;
}

}
