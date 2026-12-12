#include "Slopes.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <map>
#include <numbers>
#include <numeric>
#include <utility>
#include <vector>

#include "PixelMath.h"

static std::vector<Pointi> makeRegularSlopes() {
    std::vector<Pointi> result;
    for (int x = -3; x <= 3; x++)
        for (int y = -3; y <= 3; y++)
            if ((x || y) && std::gcd(std::abs(x), std::abs(y)) == 1)
                result.emplace_back(x, y);
    return result;
}

std::span<const Pointi> regularSlopes() {
    static const std::vector<Pointi> result = makeRegularSlopes();
    return result;
}

SlopeSnap snapToSlope(Vec2d direction, double toleranceDegrees) {
    double angle = std::atan2(direction.y, direction.x);
    SlopeSnap result;
    double best = 0;
    bool found = false;
    for (Pointi slope : regularSlopes()) {
        double diff = std::abs(floorMod(std::atan2(slope.y, slope.x) - angle + std::numbers::pi, 2 * std::numbers::pi) - std::numbers::pi);
        if (!found || diff < best) {
            result.slope = slope;
            best = diff;
            found = true;
        }
    }
    result.snapped = toDegrees(best) <= toleranceDegrees;
    return result;
}

namespace {
/**
 * One step of the placement: the cheapest way found to each pixel, in the order the pixels were first reached.
 */
class PlacementLayer {
 public:
    struct Entry {
        Pointi position;
        double cost = 0;
        Pointi from;
    };

    void offer(Pointi position, double cost, Pointi from) {
        auto [pos, inserted] = _index.try_emplace(std::pair(position.x, position.y), _entries.size());
        if (inserted) {
            _entries.push_back({position, cost, from});
        } else if (cost < _entries[pos->second].cost) {
            _entries[pos->second].cost = cost;
            _entries[pos->second].from = from;
        }
    }

    [[nodiscard]] const Entry *find(Pointi position) const {
        auto pos = _index.find(std::pair(position.x, position.y));
        return pos == _index.end() ? nullptr : &_entries[pos->second];
    }

    [[nodiscard]] const std::vector<Entry> &entries() const {
        return _entries;
    }

 private:
    std::vector<Entry> _entries;
    std::map<std::pair<int, int>, size_t> _index;
};
} // namespace

static double distanceSqr(Vec2d a, Vec2d b) {
    return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y);
}

std::optional<std::vector<Pointi>> placeOnSlopes(std::span<const Vec2d> ideal, std::span<const SlopeSnap> edges) {
    static constexpr double maxErrorSqr = 2.6;
    static constexpr double freeEdgePenalty = 0.5;

    assert(ideal.size() == edges.size());
    int m = ideal.size();
    int x0 = roundHalfEven(ideal[0].x);
    int y0 = roundHalfEven(ideal[0].y);

    std::optional<double> bestCost;
    std::vector<PlacementLayer> bestLayers;
    Pointi bestStart;
    for (int startX = x0 - 1; startX <= x0 + 1; startX++) {
        for (int startY = y0 - 1; startY <= y0 + 1; startY++) {
            Pointi start(startX, startY);
            std::vector<PlacementLayer> layers(1);
            layers[0].offer(start, distanceSqr(Vec2d(start.x, start.y), ideal[0]), start);
            for (int i = 0; i < m; i++) {
                const SlopeSnap &edge = edges[i];
                Vec2d target = ideal[(i + 1) % m];
                Vec2d d(edge.slope.x, edge.slope.y);
                PlacementLayer next;
                for (const PlacementLayer::Entry &entry : layers.back().entries()) {
                    Vec2d from(entry.position.x, entry.position.y);
                    auto consider = [&](Vec2d candidate) {
                        double error = distanceSqr(candidate, target);
                        if (error > maxErrorSqr)
                            return;
                        double cost = entry.cost + error + (edge.snapped ? 0.0 : freeEdgePenalty);
                        next.offer(Pointi(static_cast<int>(candidate.x), static_cast<int>(candidate.y)), cost, entry.position);
                    };
                    if (edge.snapped) {
                        Vec2d offset = target - from;
                        double t0 = (offset.x * d.x + offset.y * d.y) / (d.x * d.x + d.y * d.y);
                        int lo = std::max(1, static_cast<int>(std::floor(t0)) - 1);
                        int hi = static_cast<int>(std::ceil(t0)) + 1;
                        for (int t = lo; t <= hi; t++)
                            consider(from + d * static_cast<double>(t));
                    } else {
                        int tx = roundHalfEven(target.x);
                        int ty = roundHalfEven(target.y);
                        for (int dx = -1; dx <= 1; dx++)
                            for (int dy = -1; dy <= 1; dy++)
                                consider(Vec2d(tx + dx, ty + dy));
                    }
                }
                bool empty = next.entries().empty();
                layers.push_back(std::move(next));
                if (empty)
                    break;
            }

            if (layers.size() != static_cast<size_t>(m) + 1)
                continue;
            const PlacementLayer::Entry *closing = layers.back().find(start);
            if (closing && (!bestCost || closing->cost < *bestCost)) {
                bestCost = closing->cost;
                bestLayers = std::move(layers);
                bestStart = start;
            }
        }
    }
    if (!bestCost)
        return std::nullopt;

    std::vector<Pointi> result(m);
    result[0] = bestStart;
    Pointi position = bestStart;
    for (int i = m; i > 1; i--) {
        position = bestLayers[i].find(position)->from;
        result[i - 1] = position;
    }
    return result;
}
