#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include "av1_config.h"

namespace {

class BitWriter {
   public:
    void Put(uint32_t value, int bits) {
        for (int bit = bits - 1; bit >= 0; --bit) {
            if (used == 0) bytes.push_back(0);
            if ((value >> bit) & 1u) bytes.back() |= static_cast<uint8_t>(0x80u >> used);
            used = (used + 1) % 8;
        }
    }
    std::vector<uint8_t> Finish() {
        Put(1, 1);  // trailing_one_bit
        while (used != 0) Put(0, 1);
        return bytes;
    }

   private:
    std::vector<uint8_t> bytes;
    int used{0};
};

// 1920x1080 Main profile, level 4.0, 10-bit 4:2:0 with BT.2020 / PQ colour.
std::vector<uint8_t> SequenceHeaderPayload() {
    BitWriter w;
    w.Put(0, 3);   // seq_profile
    w.Put(0, 1);   // still_picture
    w.Put(0, 1);   // reduced_still_picture_header
    w.Put(0, 1);   // timing_info_present_flag
    w.Put(0, 1);   // initial_display_delay_present_flag
    w.Put(0, 5);   // operating_points_cnt_minus_1
    w.Put(0, 12);  // operating_point_idc[0]
    w.Put(8, 5);   // seq_level_idx[0]
    w.Put(0, 1);   // seq_tier[0]
    w.Put(10, 4);  // frame_width_bits_minus_1
    w.Put(10, 4);  // frame_height_bits_minus_1
    w.Put(1919, 11);
    w.Put(1079, 11);
    w.Put(0, 1);  // frame_id_numbers_present_flag
    w.Put(0, 1);  // use_128x128_superblock
    for (int i = 0; i < 6; ++i) w.Put(1, 1);  // filter_intra .. dual_filter
    w.Put(1, 1);  // enable_order_hint
    w.Put(1, 1);  // enable_jnt_comp
    w.Put(1, 1);  // enable_ref_frame_mvs
    w.Put(1, 1);  // seq_choose_screen_content_tools
    w.Put(1, 1);  // seq_choose_integer_mv
    w.Put(6, 3);  // order_hint_bits_minus_1
    w.Put(0, 1);  // enable_superres
    w.Put(1, 1);  // enable_cdef
    w.Put(1, 1);  // enable_restoration
    w.Put(1, 1);  // high_bitdepth
    w.Put(0, 1);  // mono_chrome
    w.Put(1, 1);  // color_description_present_flag
    w.Put(9, 8);
    w.Put(16, 8);
    w.Put(9, 8);
    w.Put(0, 1);  // color_range
    w.Put(2, 2);  // chroma_sample_position: colocated
    w.Put(0, 1);  // separate_uv_delta_q
    w.Put(0, 1);  // film_grain_params_present
    return w.Finish();
}

std::vector<uint8_t> Obu(uint8_t type, const std::vector<uint8_t>& payload) {
    std::vector<uint8_t> obu{static_cast<uint8_t>((type << 3) | 0x02), static_cast<uint8_t>(payload.size())};
    obu.insert(obu.end(), payload.begin(), payload.end());
    return obu;
}

bool Expect(bool condition, const std::string& what) {
    if (!condition) std::cerr << "FAILED: " << what << '\n';
    return condition;
}

}

int main() {
    using namespace IOPlugin;
    bool ok = true;
    const std::vector<uint8_t> payload = SequenceHeaderPayload();

    Av1SequenceInfo info;
    ok &= Expect(ParseAv1SequenceHeader(payload.data(), payload.size(), info), "parse sequence header");
    ok &= Expect(info.profile == 0 && info.level == 8 && info.tier == 0, "profile, level and tier");
    ok &= Expect(info.highBitDepth && !info.twelveBit && !info.monochrome, "bit depth");
    ok &= Expect(info.subsamplingX && info.subsamplingY && info.chromaSamplePosition == 2, "subsampling");

    // A temporal delimiter before the sequence header must be skipped.
    std::vector<uint8_t> extra = Obu(2, {});
    const std::vector<uint8_t> sequenceHeader = Obu(1, payload);
    extra.insert(extra.end(), sequenceHeader.begin(), sequenceHeader.end());

    std::vector<uint8_t> av1c;
    std::string error;
    ok &= Expect(BuildAv1CodecConfigurationRecord(extra.data(), extra.size(), av1c, error), "build av1C: " + error);
    ok &= Expect(av1c.size() == 4 + sequenceHeader.size(), "av1C size");
    if (av1c.size() >= 4) {
        ok &= Expect(av1c[0] == 0x81 && av1c[1] == 0x08 && av1c[2] == 0x4E && av1c[3] == 0x00, "av1C header");
        ok &= Expect(std::vector<uint8_t>(av1c.begin() + 4, av1c.end()) == sequenceHeader, "config OBUs");
    }

    // An existing av1C passes through untouched.
    std::vector<uint8_t> passthrough;
    ok &= Expect(BuildAv1CodecConfigurationRecord(av1c.data(), av1c.size(), passthrough, error) && passthrough == av1c,
                 "av1C passthrough");

    // Samples lose temporal delimiters and padding, and OBUs without a size
    // field get one.
    const std::vector<uint8_t> frame{0x32, 0x03, 0xAA, 0xBB, 0xCC};  // OBU_FRAME with size
    const std::vector<uint8_t> frameNoSize{0x30, 0xAA, 0xBB, 0xCC};  // last OBU, no size
    std::vector<uint8_t> sample = Obu(2, {});
    sample.insert(sample.end(), frame.begin(), frame.end());
    const std::vector<uint8_t> padding = Obu(15, {0, 0});
    sample.insert(sample.end(), padding.begin(), padding.end());
    sample.insert(sample.end(), frameNoSize.begin(), frameNoSize.end());

    std::vector<uint8_t> converted;
    ok &= Expect(ConvertAv1SampleForContainer(sample.data(), sample.size(), converted, error), "convert sample: " + error);
    std::vector<uint8_t> expected = frame;
    expected.insert(expected.end(), frame.begin(), frame.end());
    ok &= Expect(converted == expected, "converted sample bytes");

    const std::vector<uint8_t> truncated{0x32, 0x09, 0x00};
    ok &= Expect(!ConvertAv1SampleForContainer(truncated.data(), truncated.size(), converted, error),
                 "reject truncated OBU");
    return ok ? 0 : 1;
}
