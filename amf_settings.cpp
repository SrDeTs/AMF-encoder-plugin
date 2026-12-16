#include "amf_settings.h"

#include <algorithm>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <vector>

namespace IOPlugin {

namespace {

constexpr int32_t ValueOf(const RateControl mode) {
    return static_cast<int32_t>(mode);
}

struct RateControlOption {
    RateControl mode;
    const char* label;
};

// Order shown in Resolve. Quality VBR first: it targets a constant quality like
// CQP but lets the rate control and adaptive quantization spend bits where the
// eye notices them, with a cap so files stay a sensible size.
constexpr RateControlOption kRateControlOptions[] = {
    {RateControl::QVBR, "Quality VBR"},
    {RateControl::CQP, "Constant QP"},
    {RateControl::HQVBR, "High Quality VBR"},
    {RateControl::VBR, "Variable Bitrate"},
    {RateControl::HQCBR, "High Quality CBR"},
    {RateControl::CBR, "Constant Bitrate"},
};

int32_t FirstRateControl(const int32_t available) {
    for (const RateControlOption& option : kRateControlOptions) {
        if ((available & ValueOf(option.mode)) != 0) return ValueOf(option.mode);
    }
    return 0;
}

int32_t Nearest(const int32_t value, std::initializer_list<int32_t> options) {
    int32_t best = *options.begin();
    for (const int32_t option : options) {
        if (std::abs(option - value) < std::abs(best - value)) best = option;
    }
    return best;
}

bool IsSingleMode(const int32_t value) {
    return value > 0 && (value & (value - 1)) == 0 && (value & kAllRateControls) == value;
}

}  // namespace

AmfSettings::AmfSettings(const EncoderDescriptor& descriptor) : descriptor(descriptor) {
    idPrefix = std::string("amf_") + descriptor.settingsId + "_";
    rateControlId = idPrefix + "rate_control";
    qualityFactorId = idPrefix + "quality_factor";
    qvbrQualityId = idPrefix + "qvbr_quality";
    bitRateId = idPrefix + "bitrate";
    maxBitRateId = idPrefix + "max_bitrate";
    bufferSizeId = idPrefix + "buffer_size";
    presetId = idPrefix + "preset";
    usageId = idPrefix + "usage";
    preAnalysisId = idPrefix + "pre_analysis";
    lookaheadId = idPrefix + "lookahead";
    adaptiveQuantizationId = idPrefix + "adaptive_quantization";
    keyframeId = idPrefix + "keyframe_seconds";
    bFramesId = idPrefix + "b_frames";
    Reset();
}

void AmfSettings::Reset() {
    rateControl = static_cast<RateControl>(FirstRateControl(descriptor.rateControls));
    qualityFactor = descriptor.qualityDefault;
    qvbrQuality = 20;
    bitRateKbps = 20000;
    maxBitRateKbps = 40000;
    bufferSizeKbps = 40000;
    preset = descriptor.defaultPreset;
    usage = 0;
    preAnalysis = 1;
    lookahead = 16;
    adaptiveQuantization = static_cast<int32_t>(AdaptiveQuantization::SpatialTemporal);
    keyframeSeconds = 5;
    bFrames = std::min(descriptor.maxBFrames, 2);
    Normalize();
}

void AmfSettings::Normalize() {
    const int32_t selectedMode = static_cast<int32_t>(rateControl);
    if (!IsSingleMode(selectedMode) || (descriptor.rateControls & selectedMode) == 0) {
        rateControl = static_cast<RateControl>(FirstRateControl(descriptor.rateControls));
    }

    qualityFactor = std::clamp(qualityFactor, descriptor.qualityMin, descriptor.qualityMax);
    qvbrQuality = std::clamp(qvbrQuality, 1, 51);
    bitRateKbps = std::clamp(bitRateKbps, 100, kMaxBitRateKbps);
    maxBitRateKbps = std::clamp(maxBitRateKbps, bitRateKbps, kMaxBitRateKbps);
    bufferSizeKbps = std::clamp(bufferSizeKbps, 100, kMaxBufferKbits);
    usage = std::clamp(usage, 0, 5);
    preAnalysis = preAnalysis != 0 ? 1 : 0;
    lookahead = Nearest(lookahead, {0, 8, 16, 32});
    adaptiveQuantization = std::clamp(adaptiveQuantization, 0, 2);
    keyframeSeconds = Nearest(keyframeSeconds, {1, 2, 5, 10});
    bFrames = std::clamp(bFrames, 0, std::max(descriptor.maxBFrames, 0));

    bool knownPreset = false;
    for (const PresetOption& option : descriptor.presets) {
        if (option.value == preset) {
            knownPreset = true;
            break;
        }
    }
    if (!knownPreset && !descriptor.presets.empty()) {
        preset = descriptor.presets.front().value;
        for (const PresetOption& option : descriptor.presets) {
            if (option.value == descriptor.defaultPreset) {
                preset = option.value;
                break;
            }
        }
    }
}

void AmfSettings::Load(IPropertyProvider* values) {
    if (values == nullptr) return;

    uint8_t resetRequested = 0;
    if (values->GetUINT8("amf_reset", resetRequested) && resetRequested != 0) {
        Reset();
        return;
    }

    int32_t rawValue = 0;
    if (values->GetINT32(rateControlId.c_str(), rawValue)) rateControl = static_cast<RateControl>(rawValue);
    if (values->GetINT32(qualityFactorId.c_str(), rawValue)) qualityFactor = rawValue;
    if (values->GetINT32(qvbrQualityId.c_str(), rawValue)) qvbrQuality = rawValue;
    if (values->GetINT32(bitRateId.c_str(), rawValue)) bitRateKbps = rawValue;
    if (values->GetINT32(maxBitRateId.c_str(), rawValue)) maxBitRateKbps = rawValue;
    if (values->GetINT32(bufferSizeId.c_str(), rawValue)) bufferSizeKbps = rawValue;
    if (values->GetINT32(presetId.c_str(), rawValue)) preset = rawValue;
    if (values->GetINT32(usageId.c_str(), rawValue)) usage = rawValue;
    if (values->GetINT32(preAnalysisId.c_str(), rawValue)) preAnalysis = rawValue;
    if (values->GetINT32(lookaheadId.c_str(), rawValue)) lookahead = rawValue;
    if (values->GetINT32(adaptiveQuantizationId.c_str(), rawValue)) adaptiveQuantization = rawValue;
    if (values->GetINT32(keyframeId.c_str(), rawValue)) keyframeSeconds = rawValue;
    if (values->GetINT32(bFramesId.c_str(), rawValue)) bFrames = rawValue;

    Normalize();
}

bool AmfSettings::UsesBitRate() const {
    return rateControl != RateControl::CQP && rateControl != RateControl::QVBR;
}

StatusCode AmfSettings::AppendEntry(HostListRef* settingsList, HostUIConfigEntryRef& entry,
                                     const char* context) const {
    if (!entry.IsSuccess() || settingsList == nullptr || !settingsList->Append(&entry)) {
        g_Log(logLevelError, "AMF settings: failed to add %s", context);
        return errFail;
    }
    return errNone;
}

StatusCode AmfSettings::AppendTo(HostListRef* settingsList) const {
    if (settingsList == nullptr || !settingsList->IsValid()) return errInvalidParam;
    const bool isAv1 = descriptor.fourCC == MakeFourCC('a', 'v', '0', '1');

    if (!descriptor.presets.empty()) {
        HostUIConfigEntryRef entry(presetId);
        std::vector<std::string> labels;
        std::vector<int32_t> values;
        for (const PresetOption& option : descriptor.presets) {
            labels.emplace_back(option.label);
            values.push_back(option.value);
        }
        entry.MakeComboBox("Encoder Preset", labels, values, preset);
        entry.SetTriggersUpdate(true);
        if (const StatusCode status = AppendEntry(settingsList, entry, "preset"); status != errNone) return status;
    }

    {
        HostUIConfigEntryRef entry(rateControlId);
        std::vector<std::string> labels;
        std::vector<int32_t> values;
        for (const RateControlOption& option : kRateControlOptions) {
            if ((descriptor.rateControls & ValueOf(option.mode)) == 0) continue;
            labels.emplace_back(option.label);
            values.push_back(ValueOf(option.mode));
        }
        entry.MakeComboBox("Rate Control", labels, values, static_cast<int32_t>(rateControl));
        entry.SetTriggersUpdate(true);
        if (const StatusCode status = AppendEntry(settingsList, entry, "rate control"); status != errNone) return status;
    }

    {
        HostUIConfigEntryRef entry(qualityFactorId);
        entry.MakeSlider(isAv1 ? "Q Index" : "QP", "lower is better", qualityFactor, descriptor.qualityMin,
                         descriptor.qualityMax, descriptor.qualityDefault);
        entry.SetTriggersUpdate(true);
        entry.SetHidden(rateControl != RateControl::CQP);
        if (const StatusCode status = AppendEntry(settingsList, entry, "quality factor"); status != errNone) return status;
    }

    {
        HostUIConfigEntryRef entry(qvbrQualityId);
        entry.MakeSlider("Quality Level", "lower is better", qvbrQuality, 1, 51, 20);
        entry.SetTriggersUpdate(true);
        entry.SetHidden(rateControl != RateControl::QVBR);
        if (const StatusCode status = AppendEntry(settingsList, entry, "quality level"); status != errNone) return status;
    }

    {
        HostUIConfigEntryRef entry(bitRateId);
        entry.MakeSlider("Bit Rate", "kb/s", bitRateKbps, 100, kMaxBitRateKbps, 20000);
        entry.SetHidden(!UsesBitRate());
        if (const StatusCode status = AppendEntry(settingsList, entry, "bit rate"); status != errNone) return status;
    }

    {
        HostUIConfigEntryRef entry(maxBitRateId);
        entry.MakeSlider(rateControl == RateControl::QVBR ? "Bit Rate Cap" : "Max Bit Rate", "kb/s", maxBitRateKbps,
                         100, kMaxBitRateKbps, 40000);
        entry.SetHidden(rateControl != RateControl::VBR && rateControl != RateControl::HQVBR &&
                        rateControl != RateControl::QVBR);
        if (const StatusCode status = AppendEntry(settingsList, entry, "maximum bit rate"); status != errNone) return status;
    }

    {
        HostUIConfigEntryRef entry(bufferSizeId);
        entry.MakeSlider("Buffer Size", "kbit", bufferSizeKbps, 100, kMaxBufferKbits, 40000);
        entry.SetHidden(rateControl == RateControl::CQP);
        if (const StatusCode status = AppendEntry(settingsList, entry, "buffer size"); status != errNone) return status;
    }

    if (descriptor.maxBFrames > 0) {
        HostUIConfigEntryRef entry(bFramesId);
        std::vector<std::string> labels;
        std::vector<int32_t> values;
        for (int32_t count = 0; count <= descriptor.maxBFrames; ++count) {
            labels.push_back(count == 0 ? std::string("Off") : std::to_string(count));
            values.push_back(count);
        }
        entry.MakeComboBox("B-Frames", labels, values, bFrames);
        if (const StatusCode status = AppendEntry(settingsList, entry, "B-frames"); status != errNone) return status;
    }

    {
        HostUIConfigEntryRef entry(keyframeId);
        entry.MakeComboBox("Keyframe Every", {"1 second", "2 seconds", "5 seconds", "10 seconds"}, {1, 2, 5, 10},
                           keyframeSeconds);
        if (const StatusCode status = AppendEntry(settingsList, entry, "keyframe interval"); status != errNone) {
            return status;
        }
    }

    {
        HostUIConfigEntryRef separator("amf_separator");
        separator.MakeSeparator();
        if (const StatusCode status = AppendEntry(settingsList, separator, "AMF separator"); status != errNone) return status;
    }

    {
        HostUIConfigEntryRef label("amf_label");
        label.MakeLabel("AMF Quality Tools");
        if (const StatusCode status = AppendEntry(settingsList, label, "AMF label"); status != errNone) return status;
    }

    {
        HostUIConfigEntryRef entry(preAnalysisId);
        entry.MakeComboBox("Pre-Analysis", {"Off", "On"}, {0, 1}, preAnalysis);
        entry.SetTriggersUpdate(true);
        if (const StatusCode status = AppendEntry(settingsList, entry, "pre-analysis"); status != errNone) return status;
    }

    {
        HostUIConfigEntryRef entry(lookaheadId);
        entry.MakeComboBox("Look-Ahead", {"Off", "8 frames", "16 frames", "32 frames"}, {0, 8, 16, 32}, lookahead);
        entry.SetHidden(preAnalysis == 0);
        if (const StatusCode status = AppendEntry(settingsList, entry, "look-ahead"); status != errNone) return status;
    }

    {
        HostUIConfigEntryRef entry(adaptiveQuantizationId);
        entry.MakeComboBox("Adaptive Quantization", {"Off", "Spatial", "Spatial + Temporal"}, {0, 1, 2},
                           adaptiveQuantization);
        entry.SetHidden(rateControl == RateControl::CQP);
        if (const StatusCode status = AppendEntry(settingsList, entry, "adaptive quantization"); status != errNone) {
            return status;
        }
    }

    {
        HostUIConfigEntryRef entry(usageId);
        const std::vector<std::string> labels = isAv1
                                                   ? std::vector<std::string>{"Transcoding", "Low Latency",
                                                                              "Ultra Low Latency", "Webcam",
                                                                              "High Quality", "Low Latency High Quality"}
                                                   : std::vector<std::string>{"Transcoding", "Ultra Low Latency",
                                                                              "Low Latency", "Webcam", "High Quality",
                                                                              "Low Latency High Quality"};
        entry.MakeComboBox("Usage", labels, {0, 1, 2, 3, 4, 5}, usage);
        if (const StatusCode status = AppendEntry(settingsList, entry, "usage"); status != errNone) return status;
    }

    {
        HostUIConfigEntryRef reset("amf_reset");
        reset.MakeButton("Reset");
        reset.SetTriggersUpdate(true);
        if (const StatusCode status = AppendEntry(settingsList, reset, "reset button"); status != errNone) return status;
    }

    return errNone;
}

RateControl AmfSettings::GetRateControl() const { return rateControl; }

int32_t AmfSettings::GetQualityFactor() const { return qualityFactor; }

int32_t AmfSettings::GetQvbrQuality() const { return qvbrQuality; }

int64_t AmfSettings::GetBitRate() const { return int64_t(bitRateKbps) * 1000; }

int64_t AmfSettings::GetMaxBitRate() const { return int64_t(maxBitRateKbps) * 1000; }

int64_t AmfSettings::GetBufferSize() const { return int64_t(bufferSizeKbps) * 1000; }

int32_t AmfSettings::GetPreset() const { return preset; }

int32_t AmfSettings::GetUsage() const { return usage; }

bool AmfSettings::GetPreAnalysis() const { return preAnalysis != 0; }

int32_t AmfSettings::GetLookahead() const { return preAnalysis != 0 ? lookahead : 0; }

AdaptiveQuantization AmfSettings::GetAdaptiveQuantization() const {
    return static_cast<AdaptiveQuantization>(adaptiveQuantization);
}

int32_t AmfSettings::GetKeyframeSeconds() const { return keyframeSeconds; }

int32_t AmfSettings::GetBFrames() const { return bFrames; }

}
