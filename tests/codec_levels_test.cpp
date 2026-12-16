#include <iostream>
#include <string>

#include "codec_levels.h"

namespace {
bool Expect(int actual, int expected, const std::string& what) {
    if (actual != expected) std::cerr << "FAILED: " << what << ": got " << actual << ", expected " << expected << '\n';
    return actual == expected;
}
}

int main() {
    using namespace IOPlugin;
    bool ok = true;
    ok &= Expect(SelectH264Level(1920, 1080, 30.0, 20'000'000), 40, "H.264 1080p30 20 Mbps");
    ok &= Expect(SelectH264Level(1920, 1080, 60.0, 0), 42, "H.264 1080p60");
    ok &= Expect(SelectH264Level(3840, 2160, 30.0, 0), 51, "H.264 2160p30");
    ok &= Expect(SelectH264Level(3840, 2160, 60.0, 0), 52, "H.264 2160p60");
    ok &= Expect(SelectH264Level(1920, 1080, 30.0, 60'000'000), 41, "H.264 1080p30 60 Mbps");

    ok &= Expect(SelectHevcLevel(1920, 1080, 30.0, 0).levelIdc, 120, "HEVC 1080p30");
    ok &= Expect(SelectHevcLevel(1920, 1080, 60.0, 0).levelIdc, 123, "HEVC 1080p60");
    ok &= Expect(SelectHevcLevel(3840, 2160, 30.0, 0).levelIdc, 150, "HEVC 2160p30");
    ok &= Expect(SelectHevcLevel(3840, 2160, 60.0, 0).levelIdc, 153, "HEVC 2160p60");
    const HevcLevel highTier = SelectHevcLevel(3840, 2160, 30.0, 100'000'000);
    ok &= Expect(highTier.highTier ? 1 : 0, 1, "HEVC 2160p30 100 Mbps uses high tier");

    ok &= Expect(SelectAv1Level(1920, 1080, 30.0, 0), 8, "AV1 1080p30");
    ok &= Expect(SelectAv1Level(1920, 1080, 60.0, 0), 9, "AV1 1080p60");
    ok &= Expect(SelectAv1Level(3840, 2160, 30.0, 0), 12, "AV1 2160p30");
    ok &= Expect(SelectAv1Level(3840, 2160, 60.0, 0), 13, "AV1 2160p60");
    return ok ? 0 : 1;
}
