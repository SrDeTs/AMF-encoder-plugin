#include "codec_levels.h"

#include <cmath>

namespace IOPlugin {

namespace {

struct H264Limit {
    int32_t level;
    int64_t maxMacroblocksPerSecond;
    int64_t maxFrameMacroblocks;
    int64_t maxBitRateKbps;  // Main-profile value; High profile allows 1.25x
};

constexpr H264Limit kH264Limits[] = {
    {10, 1485, 99, 64},           {11, 3000, 396, 192},         {12, 6000, 396, 384},
    {13, 11880, 396, 768},        {20, 11880, 396, 2000},       {21, 19800, 792, 4000},
    {22, 20250, 1620, 4000},      {30, 40500, 1620, 10000},     {31, 108000, 3600, 14000},
    {32, 216000, 5120, 20000},    {40, 245760, 8192, 20000},    {41, 245760, 8192, 50000},
    {42, 522240, 8704, 50000},    {50, 589824, 22080, 135000},  {51, 983040, 36864, 240000},
    {52, 2073600, 36864, 240000}, {60, 4177920, 139264, 240000}, {61, 8355840, 139264, 480000},
    {62, 16711680, 139264, 800000},
};

struct HevcLimit {
    int32_t levelIdc;
    int64_t maxLumaPictureSize;
    int64_t maxLumaSampleRate;
    int64_t mainTierKbps;
    int64_t highTierKbps;  // 0 when the level has no high tier
};

constexpr HevcLimit kHevcLimits[] = {
    {30, 36864, 552960, 128, 0},
    {60, 122880, 3686400, 1500, 0},
    {63, 245760, 7372800, 3000, 0},
    {90, 552960, 16588800, 6000, 0},
    {93, 983040, 33177600, 10000, 0},
    {120, 2228224, 66846720, 12000, 30000},
    {123, 2228224, 133693440, 20000, 50000},
    {150, 8912896, 267386880, 25000, 100000},
    {153, 8912896, 534773760, 40000, 160000},
    {156, 8912896, 1069547520, 60000, 240000},
    {180, 35651584, 1069547520, 60000, 240000},
    {183, 35651584, 2139095040, 120000, 480000},
    {186, 35651584, 4278190080LL, 240000, 800000},
};

struct Av1Limit {
    int32_t seqLevelIdx;
    int64_t maxPictureSize;
    int64_t maxWidth;
    int64_t maxHeight;
    int64_t maxDisplayRate;
    int64_t mainTierKbps;
};

constexpr Av1Limit kAv1Limits[] = {
    {0, 147456, 2048, 1152, 4423680, 1500},
    {1, 278784, 2816, 1584, 8363520, 3000},
    {4, 665856, 4352, 2448, 19975680, 6000},
    {5, 1065024, 5504, 3096, 31950720, 10000},
    {8, 2359296, 6144, 3456, 70778880, 12000},
    {9, 2359296, 6144, 3456, 141557760, 20000},
    {12, 8912896, 8192, 4352, 267386880, 30000},
    {13, 8912896, 8192, 4352, 534773760, 40000},
    {14, 8912896, 8192, 4352, 1069547520, 60000},
    {15, 8912896, 8192, 4352, 1069547520, 60000},
    {16, 35651584, 16384, 8704, 1069547520, 60000},
    {17, 35651584, 16384, 8704, 2139095040, 100000},
    {18, 35651584, 16384, 8704, 4278190080LL, 160000},
    {19, 35651584, 16384, 8704, 4278190080LL, 160000},
};

double SafeFrameRate(const double frameRate) {
    return std::isfinite(frameRate) && frameRate > 0.0 ? frameRate : 30.0;
}

}  // namespace

int32_t SelectH264Level(const int width, const int height, const double frameRate, const int64_t peakBitRate) {
    const int64_t widthMbs = (static_cast<int64_t>(width) + 15) / 16;
    const int64_t heightMbs = (static_cast<int64_t>(height) + 15) / 16;
    const int64_t frameMbs = widthMbs * heightMbs;
    const double mbRate = static_cast<double>(frameMbs) * SafeFrameRate(frameRate);
    for (const H264Limit& limit : kH264Limits) {
        if (frameMbs > limit.maxFrameMacroblocks) continue;
        // Each dimension is limited to sqrt(8 * MaxFS) macroblocks.
        if (widthMbs * widthMbs > 8 * limit.maxFrameMacroblocks) continue;
        if (heightMbs * heightMbs > 8 * limit.maxFrameMacroblocks) continue;
        if (mbRate > static_cast<double>(limit.maxMacroblocksPerSecond)) continue;
        if (peakBitRate > 0 && peakBitRate > limit.maxBitRateKbps * 1250) continue;
        return limit.level;
    }
    return 62;
}

HevcLevel SelectHevcLevel(const int width, const int height, const double frameRate, const int64_t peakBitRate) {
    const int64_t pictureSize = static_cast<int64_t>(width) * height;
    const double sampleRate = static_cast<double>(pictureSize) * SafeFrameRate(frameRate);
    for (const HevcLimit& limit : kHevcLimits) {
        if (pictureSize > limit.maxLumaPictureSize) continue;
        // Each dimension is limited to sqrt(8 * MaxLumaPs).
        if (static_cast<int64_t>(width) * width > 8 * limit.maxLumaPictureSize) continue;
        if (static_cast<int64_t>(height) * height > 8 * limit.maxLumaPictureSize) continue;
        if (sampleRate > static_cast<double>(limit.maxLumaSampleRate)) continue;
        if (peakBitRate <= 0 || peakBitRate <= limit.mainTierKbps * 1000) return {limit.levelIdc, false};
        if (limit.highTierKbps > 0 && peakBitRate <= limit.highTierKbps * 1000) return {limit.levelIdc, true};
    }
    return {186, true};
}

int32_t SelectAv1Level(const int width, const int height, const double frameRate, const int64_t peakBitRate) {
    const int64_t pictureSize = static_cast<int64_t>(width) * height;
    const double displayRate = static_cast<double>(pictureSize) * SafeFrameRate(frameRate);
    for (const Av1Limit& limit : kAv1Limits) {
        if (pictureSize > limit.maxPictureSize || width > limit.maxWidth || height > limit.maxHeight) continue;
        if (displayRate > static_cast<double>(limit.maxDisplayRate)) continue;
        if (peakBitRate > 0 && peakBitRate > limit.mainTierKbps * 1000) continue;
        return limit.seqLevelIdx;
    }
    return 19;
}

}
