#include <iostream>
#include <string>

#include "color_info.h"

namespace {
bool Expect(bool condition, const std::string& what) {
    if (!condition) std::cerr << "FAILED: " << what << '\n';
    return condition;
}
}

int main() {
    using namespace IOPlugin;
    bool ok = true;

    const ColorInfo untagged = MakeColorInfo(false, 0, false, 0, false, 0, false);
    ok &= Expect(untagged.primaries == 1 && untagged.transfer == 1 && untagged.matrix == 1, "untagged is BT.709");
    ok &= Expect(untagged.ConversionMatrix() == YuvMatrix::Bt709 && !untagged.IsHdr(), "untagged matrix");

    const ColorInfo pq = MakeColorInfo(true, 9, true, 16, false, 0, false);
    ok &= Expect(pq.matrix == 9 && pq.IsHdr(), "BT.2020 PQ infers the 2020 matrix");
    ok &= Expect(pq.ConversionMatrix() == YuvMatrix::Bt2020, "PQ conversion matrix");

    const ColorInfo hlg = MakeColorInfo(true, 9, true, 18, true, 9, true);
    ok &= Expect(hlg.IsHdr() && hlg.fullRange, "HLG full range");

    const ColorInfo rec601 = MakeColorInfo(true, 6, true, 6, false, 0, false);
    ok &= Expect(rec601.matrix == 6 && rec601.ConversionMatrix() == YuvMatrix::Bt601, "SMPTE 170M");

    const ColorInfo invalid = MakeColorInfo(true, 99, true, 99, true, 99, false);
    ok &= Expect(invalid.primaries == 2 && invalid.transfer == 2 && invalid.matrix == 2, "invalid is unspecified");

    const ColorInfo identity = MakeColorInfo(true, 1, true, 1, true, 0, false);
    ok &= Expect(identity.matrix == 1, "RGB identity matrix is replaced for YUV output");
    return ok ? 0 : 1;
}
