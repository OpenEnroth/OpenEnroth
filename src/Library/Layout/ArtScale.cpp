#include "ArtScale.h"

#include <algorithm>
#include <cassert>
#include <cmath>

int ArtScale::edge(int art) const {
    return static_cast<int>(std::ceil(static_cast<double>(art) * factor - 0.5)); // Exact in `double`, so `toArt()` agrees about each pixel.
}

Recti ArtScale::rect(const Recti &art) const {
    int x1 = edge(art.x);
    int y1 = edge(art.y);
    int x2 = edge(art.x + art.w);
    int y2 = edge(art.y + art.h);
    return Recti(origin.x + x1, origin.y + y1, x2 - x1, y2 - y1);
}

Pointi ArtScale::toArt(Pointi pixel) const {
    assert(factor > 0.0f);
    return Pointi(static_cast<int>(std::floor((pixel.x - origin.x + 0.5) / factor)),
                  static_cast<int>(std::floor((pixel.y - origin.y + 0.5) / factor)));
}

Sizei ArtScale::coveringSize(Sizei size) const {
    Pointi last = toArt(origin + Pointi(size.w - 1, size.h - 1));
    return Sizei(std::max(0, last.x + 1), std::max(0, last.y + 1));
}
