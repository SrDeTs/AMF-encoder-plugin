#include <cstdint>
#include <iostream>
#include <vector>

#include "dts_generator.h"

namespace {

// Simulates an encoder with a given decode order and checks the DTS rules
// containers enforce: strictly increasing and never above PTS.
bool CheckOrder(int32_t bFrames, const std::vector<int64_t>& decodeOrderPts, int64_t step) {
    IOPlugin::DtsGenerator generator;
    generator.Reset(bFrames);
    size_t emitted = 0;
    bool ok = true;
    int64_t last = INT64_MIN;
    for (size_t frame = 0; frame < decodeOrderPts.size(); ++frame) {
        generator.OnInput(static_cast<int64_t>(frame) * step);
        // The encoder releases a packet once it has seen enough frames.
        while (emitted < decodeOrderPts.size() && emitted + static_cast<size_t>(bFrames) <= frame &&
               generator.CanEmit(false)) {
            const int64_t pts = decodeOrderPts[emitted++];
            const int64_t dts = generator.Next(pts);
            if (dts > pts || dts <= last) ok = false;
            last = dts;
        }
    }
    while (emitted < decodeOrderPts.size()) {
        const int64_t pts = decodeOrderPts[emitted++];
        const int64_t dts = generator.Next(pts);
        if (dts > pts || dts <= last) ok = false;
        last = dts;
    }
    if (!ok) std::cerr << "FAILED: DTS order for " << bFrames << " B-frames\n";
    return ok;
}

}

int main() {
    bool ok = true;
    // No reordering: DTS equals PTS.
    {
        IOPlugin::DtsGenerator generator;
        generator.Reset(0);
        generator.OnInput(0);
        ok &= generator.CanEmit(false) && generator.Next(0) == 0;
        generator.OnInput(1000);
        ok &= generator.Next(1000) == 1000;
        if (!ok) std::cerr << "FAILED: no reordering\n";
    }
    // With B-frames packets wait for the second input.
    {
        IOPlugin::DtsGenerator generator;
        generator.Reset(2);
        generator.OnInput(0);
        const bool waits = !generator.CanEmit(false) && generator.CanEmit(true);
        if (!waits) std::cerr << "FAILED: B-frame hold\n";
        ok &= waits;
    }
    // I P B B with one B-frame between references: I0 P2 B1 P4 B3 ...
    ok &= CheckOrder(1, {0, 2000, 1000, 4000, 3000, 6000, 5000, 7000}, 1000);
    // Two B-frames: I0 P3 B1 B2 P6 B4 B5 P7
    ok &= CheckOrder(2, {0, 3000, 1000, 2000, 6000, 4000, 5000, 7000}, 1000);
    // Three B-frames with a pyramid: I0 P4 B2 B1 B3 P8 B6 B5 B7
    ok &= CheckOrder(3, {0, 4000, 2000, 1000, 3000, 8000, 6000, 5000, 7000}, 1000);
    // Adaptive mini-GOP may use fewer B-frames than allowed.
    ok &= CheckOrder(3, {0, 1000, 3000, 2000, 4000, 5000}, 1000);
    return ok ? 0 : 1;
}
