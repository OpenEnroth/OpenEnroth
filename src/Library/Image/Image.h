#pragma once

#include <cassert>
#include <span>
#include <memory>
#include <algorithm>
#include <type_traits>
#include <utility>

#include "Library/Color/Color.h"
#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"

#include "Utility/Memory/FreeDeleter.h"

class Blob;

namespace detail {
template<class T>
class ViewPointer {
 public:
    T *get() const {
        return _ptr;
    }

    void reset(T *ptr) {
        _ptr = ptr;
    }

 private:
    T *_ptr = nullptr;
};

template<class T, class Storage>
class ImageBase {
 public:
    [[nodiscard]] std::span<T> pixels() {
        return {_pixels.get(), _pixels.get() + _width * _height};
    }

    [[nodiscard]] std::span<const T> pixels() const {
        return const_cast<ImageBase &>(*this).pixels();
    }

    [[nodiscard]] int width() const {
        return _width;
    }

    [[nodiscard]] int height() const {
        return _height;
    }

    [[nodiscard]] Sizei size() const {
        return {_width, _height};
    }

    [[nodiscard]] Recti geometry() const {
        return {0, 0, _width, _height};
    }

    [[nodiscard]] std::span<T> operator[](size_t y) {
        assert(y < _height);
        return {_pixels.get() + y * _width, _pixels.get() + (y + 1) * _width};
    }

    [[nodiscard]] std::span<const T> operator[](size_t y) const {
        return const_cast<ImageBase &>(*this)[y];
    }

    [[nodiscard]] T &operator[](Pointi point) {
        return (*this)[point.y][point.x];
    }

    [[nodiscard]] const T &operator[](Pointi point) const {
        return const_cast<ImageBase &>(*this)[point];
    }

    explicit operator bool() const {
        return static_cast<bool>(_pixels.get());
    }

    void reset() {
        _width = 0;
        _height = 0;
        _pixels.reset();
    }

    void fill(const T &color) {
        std::fill_n(pixels().data(), pixels().size(), color);
    }

    [[nodiscard]] friend bool operator==(const ImageBase &l, const ImageBase &r) {
        return l.size() == r.size() && std::ranges::equal(l.pixels(), r.pixels());
    }

 protected: // Directly accessible from derived classes.
    int _width = 0;
    int _height = 0;
    Storage _pixels;
};
} // namespace detail


/**
 * `Image` is a class holding a 2d image, with pixels of type `T`.
 *
 * @see ImageView
 */
template<class T>
class Image : public detail::ImageBase<T, std::unique_ptr<T, FreeDeleter>> {
 public:
    Image() = default;
    Image(const Image &) = delete; // Non-copyable.
    Image(Image &&) = default; // Movable.
    Image &operator=(const Image &) = delete; // Non-copyable.
    Image &operator=(Image &&) = default; // Movable.

    /**
     * Takes over the pixels of an image whose pixels aren't const, leaving that image empty.
     *
     * @param other                     Image to take the pixels from.
     */
    Image(Image<std::remove_const_t<T>> &&other) noexcept requires std::is_const_v<T> {
        *this = std::move(other);
    }

    /**
     * Same as the constructor above, for an image that already exists. Its old pixels are freed.
     *
     * @param other                     Image to take the pixels from.
     * @return                          This image.
     */
    Image &operator=(Image<std::remove_const_t<T>> &&other) noexcept requires std::is_const_v<T> {
        this->_width = std::exchange(other._width, 0);
        this->_height = std::exchange(other._height, 0);
        this->_pixels = std::move(other._pixels);
        return *this;
    }

    /**
     * Constructs an uninitialized image of given size.
     *
     * @param width                     Required image width.
     * @param height                    Required image height.
     * @return                          Uninitialized image of given size. If width or height is zero, then returns an
     *                                  empty image.
     */
    static Image uninitialized(int width, int height) {
        assert(width >= 0 && height >= 0);
        if (width == 0 || height == 0)
            return Image();

        Image result;
        result._width = width;
        result._height = height;
        result._pixels.reset(static_cast<T *>(malloc(width * height * sizeof(T))));
        return result;
    }

    static Image uninitialized(Sizei size) {
        return uninitialized(size.w, size.h);
    }

    /**
     * Creates a solid-filled image of given size.
     *
     * @param color                     Color to use to fill the image.
     * @param width                     Required image width.
     * @param height                    Required image height.
     * @return                          Solid-filled image of given size. If width or height is zero, then returns an
     *                                  empty image.
     */
    static Image solid(T color, int width, int height) {
        Image result = uninitialized(width, height);
        std::fill_n(result.pixels().data(), result.pixels().size(), color);
        return result;
    }

    static Image solid(T color, Sizei size) {
        return solid(color, size.w, size.h);
    }

    /**
     * Creates an image by copying the provided pixel buffer.
     *
     * @param pixels                    Pixel buffer to copy.
     * @param width                     Pixel buffer width.
     * @param height                    Pixel buffer height.
     * @return                          Newly allocated `Image` containing a copy of the provided pixel buffer.
     */
    static Image copy(const T *pixels, int width, int height) {
        Image result = uninitialized(width, height);
        std::copy_n(pixels, result.pixels().size(), result.pixels().data());
        return result;
    }

    static Image copy(const T *pixels, Sizei size) {
        return copy(pixels, size.w, size.h);
    }

    /**
     * Creates a copy of another image.
     *
     * @param other                     Image to copy.
     * @return                          Newly allocated `Image` containing a copy of `other`.
     */
    static Image copy(const Image &other) {
        return copy(other.pixels().data(), other.size());
    }

    // The rest is inherited from ImageBase.

 private:
    template<class> friend class Image;
};


/**
 * `ImageView` to `Image` is what `std::string_view` is to `std::string`.
 */
template<class T>
class ImageView : public detail::ImageBase<const T, detail::ViewPointer<const T>> {
 public:
    ImageView() = default;

    // Default copy & move are OK.

    ImageView(const T *pixels, int width, int height) {
        if (width == 0 || height == 0)
            return; // Default-constructed values are OK.

        this->_width = width;
        this->_height = height;
        this->_pixels.reset(pixels);
    }

    ImageView(const T *pixels, Sizei size) : ImageView(pixels, size.w, size.h) {}

    ImageView(const Image<T> &image) { // NOLINT: intentionally implicit.
        this->_width = image.width();
        this->_height = image.height();
        this->_pixels.reset(image.pixels().data());
    }
};

using RgbaImage = Image<Color>;
using RgbaImageView = ImageView<Color>;
using GrayscaleImage = Image<uint8_t>;
using GrayscaleImageView = ImageView<uint8_t>;
