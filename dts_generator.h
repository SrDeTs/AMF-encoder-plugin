#pragma once

#include <cstdint>
#include <deque>

namespace IOPlugin {

// Decode timestamps for streams with B-frames.
//
// Frames go into the encoder in presentation order and come out in decode
// order. The n-th packet out is decoded when the n-th frame went in, shifted
// back by the reorder delay (number of B-frames times the frame step), so
//   dts[n] = inputPts[n] - bFrames * step.
// This keeps DTS strictly increasing and never above the packet's PTS for any
// B-frame pattern of at most bFrames consecutive B-frames, pyramid included.
class DtsGenerator final {
   public:
    void Reset(int32_t reorderDepth);
    void OnInput(int64_t pts);

    // With reordering, the frame step is only known after two inputs, so hold
    // packets until then unless the encoder is draining.
    bool CanEmit(bool draining) const;

    // DTS for the next packet in decode order, given its PTS.
    int64_t Next(int64_t packetPts);

    int32_t ReorderDepth() const { return depth; }

   private:
    int64_t Step() const;

    int32_t depth{0};
    std::deque<int64_t> inputs;
    int64_t firstPts{0};
    int64_t step{0};
    int32_t inputCount{0};
    bool hasLast{false};
    int64_t lastDts{0};
};

}
