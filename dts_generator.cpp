#include "dts_generator.h"

#include <algorithm>

namespace IOPlugin {

void DtsGenerator::Reset(const int32_t reorderDepth) {
    depth = std::max(reorderDepth, 0);
    inputs.clear();
    firstPts = 0;
    step = 0;
    inputCount = 0;
    hasLast = false;
    lastDts = 0;
}

void DtsGenerator::OnInput(const int64_t pts) {
    if (inputCount == 0) {
        firstPts = pts;
    } else if (inputCount == 1) {
        step = pts - firstPts;
    }
    if (inputCount < 2) ++inputCount;
    inputs.push_back(pts);
}

bool DtsGenerator::CanEmit(const bool draining) const {
    return depth == 0 || draining || inputCount >= 2;
}

int64_t DtsGenerator::Step() const {
    return step > 0 ? step : 1;
}

int64_t DtsGenerator::Next(const int64_t packetPts) {
    int64_t dts = packetPts;
    if (!inputs.empty()) {
        dts = inputs.front() - static_cast<int64_t>(depth) * Step();
        inputs.pop_front();
    }
    dts = std::min(dts, packetPts);
    if (hasLast && dts <= lastDts) dts = std::min(lastDts + 1, packetPts);
    hasLast = true;
    lastDts = dts;
    return dts;
}

}
