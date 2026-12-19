#include "Chains.h"

#include <set>
#include <utility>
#include <vector>

std::vector<PixelChain> pixelChains(ImageView<bool> mask) {
    int w = mask.width();
    int h = mask.height();
    auto isSet = [&](Pointi p) {
        return p.x >= 0 && p.x < w && p.y >= 0 && p.y < h && mask[p];
    };
    auto neighbors = [&](Pointi p) {
        std::vector<Pointi> result;
        for (Pointi d : {Pointi(1, 0), Pointi(0, 1), Pointi(-1, 0), Pointi(0, -1)})
            if (isSet(p + d))
                result.push_back(p + d);
        for (Pointi d : {Pointi(1, 1), Pointi(-1, 1), Pointi(1, -1), Pointi(-1, -1)})
            if (isSet(p + d) && !isSet(Pointi(p.x, p.y + d.y)) && !isSet(Pointi(p.x + d.x, p.y)))
                result.push_back(p + d);
        return result;
    };
    auto index = [&](Pointi p) {
        return p.y * w + p.x;
    };

    std::vector<std::vector<Pointi>> adjacent(w * h);
    std::vector<Pointi> nodes;
    std::vector<Pointi> others;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            Pointi p(x, y);
            if (!mask[p])
                continue;
            adjacent[index(p)] = neighbors(p);
            if (adjacent[index(p)].size() != 2) {
                nodes.push_back(p);
            } else {
                others.push_back(p);
            }
        }
    }
    auto isNode = [&](Pointi p) {
        return adjacent[index(p)].size() != 2;
    };

    std::vector<PixelChain> result;
    for (Pointi p : nodes)
        if (adjacent[index(p)].empty())
            result.push_back({{p}, false});

    std::set<std::pair<int, int>> used;
    auto use = [&](Pointi a, Pointi b) {
        return used.insert(std::minmax(index(a), index(b))).second;
    };

    for (const std::vector<Pointi> *starts : {&nodes, &others}) {
        for (Pointi start : *starts) {
            for (Pointi next : adjacent[index(start)]) {
                if (!use(start, next))
                    continue;
                std::vector<Pointi> chain = {start, next};
                Pointi prev = start;
                Pointi cur = next;
                while (!isNode(cur) && cur != start) {
                    const std::vector<Pointi> &options = adjacent[index(cur)];
                    Pointi step = options[0] != prev ? options[0] : options[1];
                    if (!use(cur, step))
                        break;
                    chain.push_back(step);
                    prev = cur;
                    cur = step;
                }
                bool closed = chain.back() == chain.front() && chain.size() > 2;
                result.push_back({std::move(chain), closed});
            }
        }
    }
    return result;
}
