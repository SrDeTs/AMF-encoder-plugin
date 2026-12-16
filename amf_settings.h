#pragma once

#include <cstdint>
#include <string>

#include "encoder_info.h"
#include "wrapper/plugin_api.h"

namespace IOPlugin {

enum class AdaptiveQuantization : int32_t {
    Off = 0,
    Spatial = 1,          // VBAQ / content adaptive quantization
    SpatialTemporal = 2,  // adds temporal AQ from pre-analysis
};

class AmfSettings final {
   public:
    explicit AmfSettings(const EncoderDescriptor& descriptor);

    void Load(IPropertyProvider* values);
    StatusCode AppendTo(HostListRef* settingsList) const;

    RateControl GetRateControl() const;
    int32_t GetQualityFactor() const;
    int32_t GetQvbrQuality() const;
    int64_t GetBitRate() const;     // bits per second
    int64_t GetMaxBitRate() const;  // bits per second
    int64_t GetBufferSize() const;  // bits
    int32_t GetPreset() const;
    int32_t GetUsage() const;
    bool GetPreAnalysis() const;
    int32_t GetLookahead() const;
    AdaptiveQuantization GetAdaptiveQuantization() const;
    int32_t GetKeyframeSeconds() const;
    int32_t GetBFrames() const;

    static constexpr int32_t kMaxBitRateKbps = 400000;
    static constexpr int32_t kMaxBufferKbits = 800000;

   private:
    void Reset();
    void Normalize();
    bool UsesBitRate() const;
    StatusCode AppendEntry(HostListRef* settingsList, HostUIConfigEntryRef& entry, const char* context) const;

    const EncoderDescriptor& descriptor;
    RateControl rateControl{RateControl::QVBR};
    int32_t qualityFactor{20};
    int32_t qvbrQuality{20};
    int32_t bitRateKbps{20000};
    int32_t maxBitRateKbps{40000};
    int32_t bufferSizeKbps{40000};
    int32_t preset{0};
    int32_t usage{0};
    int32_t preAnalysis{1};
    int32_t lookahead{16};
    int32_t adaptiveQuantization{static_cast<int32_t>(AdaptiveQuantization::SpatialTemporal)};
    int32_t keyframeSeconds{5};
    int32_t bFrames{0};

    std::string idPrefix;
    std::string rateControlId;
    std::string qualityFactorId;
    std::string qvbrQualityId;
    std::string bitRateId;
    std::string maxBitRateId;
    std::string bufferSizeId;
    std::string presetId;
    std::string usageId;
    std::string preAnalysisId;
    std::string lookaheadId;
    std::string adaptiveQuantizationId;
    std::string keyframeId;
    std::string bFramesId;
};

}
