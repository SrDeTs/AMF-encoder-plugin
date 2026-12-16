#pragma once

#include <cstdint>

namespace IOPlugin {

// Smallest level that fits the frame size, frame rate and (when known) the
// peak bit rate. Signalling the right level keeps 4K and high frame rate
// exports playable on hardware decoders that check it.
//   peakBitRate: bits per second, 0 when the rate control does not cap it.

// H.264 level_idc (10 = 1.0, 31 = 3.1, 52 = 5.2, ...), High profile limits.
int32_t SelectH264Level(int width, int height, double frameRate, int64_t peakBitRate);

struct HevcLevel {
    int32_t levelIdc{};  // general_level_idc: level * 30
    bool highTier{};
};
HevcLevel SelectHevcLevel(int width, int height, double frameRate, int64_t peakBitRate);

// AV1 seq_level_idx (0 = 2.0, 4 = 3.0, 8 = 4.0, 12 = 5.0, 16 = 6.0, ...).
int32_t SelectAv1Level(int width, int height, double frameRate, int64_t peakBitRate);

}
