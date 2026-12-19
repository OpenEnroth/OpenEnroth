#include "Fitting.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numbers>

static Vec2d centroid(std::span<const Vec2d> points) {
    Vec2d sum;
    for (Vec2d p : points)
        sum += p;
    return sum / static_cast<double>(points.size());
}

LineFit fitLine(std::span<const Vec2d> points) {
    assert(points.size() >= 2);

    LineFit result;
    result.center = centroid(points);
    double xx = 0;
    double xy = 0;
    double yy = 0;
    for (Vec2d p : points) {
        Vec2d e = p - result.center;
        xx += e.x * e.x;
        xy += e.x * e.y;
        yy += e.y * e.y;
    }
    if (xy == 0) {
        result.direction = xx >= yy ? Vec2d(1, 0) : Vec2d(0, 1);
    } else if (xx == yy) {
        result.direction = Vec2d(std::numbers::sqrt2 / 2, xy > 0 ? std::numbers::sqrt2 / 2 : -std::numbers::sqrt2 / 2);
    } else {
        double angle = 0.5 * std::atan2(2 * xy, xx - yy);
        result.direction = Vec2d(std::cos(angle), std::sin(angle));
    }
    for (Vec2d p : points) {
        Vec2d e = p - result.center;
        result.residual = std::max(result.residual, std::abs(result.direction.x * e.y - result.direction.y * e.x));
    }
    return result;
}

CircleFit fitCircle(std::span<const Vec2d> points) {
    assert(points.size() >= 3);

    // Fitting u^2 + v^2 = a u + b v + c around the centroid, where the sums of u and v vanish and c separates out.
    Vec2d mean = centroid(points);
    double uu = 0;
    double uv = 0;
    double vv = 0;
    double uw = 0;
    double vw = 0;
    double ww = 0;
    for (Vec2d p : points) {
        Vec2d e = p - mean;
        double w = e.x * e.x + e.y * e.y;
        uu += e.x * e.x;
        uv += e.x * e.y;
        vv += e.y * e.y;
        uw += e.x * w;
        vw += e.y * w;
        ww += w;
    }
    double det = uu * vv - uv * uv;
    assert(det != 0);
    double a = (vv * uw - uv * vw) / det;
    double b = (uu * vw - uv * uw) / det;
    double c = ww / static_cast<double>(points.size());

    CircleFit result;
    result.center = mean + Vec2d(a / 2, b / 2);
    result.radius = std::sqrt(std::max(c + a * a / 4 + b * b / 4, 0.0));
    double sum = 0;
    for (Vec2d p : points) {
        double d = std::hypot(p.x - result.center.x, p.y - result.center.y) - result.radius;
        sum += d * d;
    }
    result.rms = std::sqrt(sum / static_cast<double>(points.size()));
    return result;
}
