#pragma once

#include <algorithm>
#include <type_traits>

#include "Point.h"
#include "Size.h"

template<class T>
struct Rect {
    T x = 0;
    T y = 0;
    T w = 0;
    T h = 0;

    constexpr Rect() = default;
    constexpr Rect(T x, T y, T w, T h): x(x), y(y), w(w), h(h) {}
    constexpr Rect(Point<T> topLeft, Size<T> size): x(topLeft.x), y(topLeft.y), w(size.w), h(size.h) {}
    constexpr Rect(Point<T> topLeft, Point<T> bottomRight) : x(topLeft.x), y(topLeft.y), w(bottomRight.x - topLeft.x), h(bottomRight.y - topLeft.y) {}

    [[nodiscard]] bool contains(const Point<T> &point) const {
        return x <= point.x && point.x < x + w && y <= point.y && point.y < y + h;
    }

    [[nodiscard]] bool contains(const Rect<T> &rect) const {
        return x <= rect.x && rect.x + rect.w <= x + w && y <= rect.y && rect.y + rect.h <= y + h;
    }

    [[nodiscard]] Point<T> topLeft() const {
        return {x, y};
    }

    [[nodiscard]] Point<T> bottomRight() const {
        return {x + w, y + h};
    }

    [[nodiscard]] Point<T> topRight() const {
        return {x + w, y};
    }

    [[nodiscard]] Point<T> bottomLeft() const {
        return {x, y + h};
    }

    [[nodiscard]] Point<T> center() const {
        return {x + w / 2, y + h / 2};
    }

    [[nodiscard]] Size<T> size() const {
        return {w, h};
    }

    [[nodiscard]] Rect<float> toFloat() const requires std::is_integral_v<T> {
        return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h)};
    }

    template<class U>
    [[nodiscard]] bool intersects(const Rect<U> &other) const {
        // Rect, unlike BBox, doesn't include its bottom/right border. So an empty rect (w=0, h=0) intersects nothing.
        return
            x < other.x + other.w && x + w > other.x &&
            y < other.y + other.h && y + h > other.y;
    }

    /**
     * @param l                         First rectangle.
     * @param r                         Second rectangle.
     * @return                          Intersection of two rectangles. Can return an empty rect with negative size
     *                                  if the rectangles don't intersect.
     */
    [[nodiscard]] friend Rect<T> operator&(const Rect<T> &l, const Rect<T> &r) {
        T x1 = std::max(l.x, r.x);
        T y1 = std::max(l.y, r.y);
        T x2 = std::min(l.x + l.w, r.x + r.w);
        T y2 = std::min(l.y + l.h, r.y + r.h);
        return Rect<T>{x1, y1, x2 - x1, y2 - y1};
    }

    Rect<T>& operator&=(const Rect<T> &other) {
        return *this = *this & other;
    }

    /**
     * @param l                         First rectangle.
     * @param r                         Second rectangle.
     * @return                          Bounding box of two rectangles (smallest rectangle that contains both).
     */
    [[nodiscard]] friend Rect<T> operator|(const Rect<T> &l, const Rect<T> &r) {
        T x1 = std::min(l.x, r.x);
        T y1 = std::min(l.y, r.y);
        T x2 = std::max(l.x + l.w, r.x + r.w);
        T y2 = std::max(l.y + l.h, r.y + r.h);
        return Rect<T>{x1, y1, x2 - x1, y2 - y1};
    }

    Rect<T>& operator|=(const Rect<T> &other) {
        return *this = *this | other;
    }

    [[nodiscard]] bool isEmpty() const {
        return w <= 0 || h <= 0;
    }

    [[nodiscard]] friend bool operator==(const Rect &l, const Rect &r) = default;

    [[nodiscard]] explicit operator bool() const {
        return !isEmpty();
    }

    [[nodiscard]] bool operator!() const {
        return isEmpty();
    }
};

using Recti = Rect<int>;
using Rectf = Rect<float>;
