#include "TrueTypeFontSettings.h"

#include <algorithm>
#include <cassert>
#include <cmath>

static int scaleValue(int value, float scale) {
    return static_cast<int>(std::lround(value * scale));
}

TrueTypeFontSettings TrueTypeFontSettings::scaled(float scale) const {
    assert(scale > 0 && effectSize == 1);

    TrueTypeFontSettings result = *this;
    result.ppem = scaleValue(ppem, scale);
    result.baseline = scaleValue(baseline, scale);
    result.effectSize = std::max(1, scaleValue(1, scale));
    result.height = scaleValue(height, scale) + result.effectSize - effectSize;
    result.inkOffset = inkOffset * result.effectSize;
    result.extraAdvance = extraAdvance * result.effectSize;
    return result;
}
