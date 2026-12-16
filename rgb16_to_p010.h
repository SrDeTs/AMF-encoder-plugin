#pragma once

#include <cstddef>
#include <cstdint>

#include "color_info.h"

namespace IOPlugin {

// Converts Resolve's packed 16-bit RGB frames to P010 (10-bit 4:2:0).
// The maths keeps the full 16-bit input precision, uses the matrix of the
// timeline colour space, and places chroma at the left (MPEG-2 / H.273 type 0)
// position that H.264, HEVC and AV1 players assume by default.
void ConvertRgb16ToP010(const uint8_t* source, size_t sourceStride, uint8_t* destinationY,
                        size_t destinationYStride, uint8_t* destinationUv, size_t destinationUvStride,
                        int width, int height, bool fullRange, YuvMatrix matrix = YuvMatrix::Bt709);

// Converts only chroma rows [firstChromaRow, endChromaRow) (two luma rows each),
// so several threads can share one frame.
void ConvertRgb16ToP010Rows(const uint8_t* source, size_t sourceStride, uint8_t* destinationY,
                            size_t destinationYStride, uint8_t* destinationUv, size_t destinationUvStride,
                            int width, int height, bool fullRange, YuvMatrix matrix, int firstChromaRow,
                            int endChromaRow);

}
