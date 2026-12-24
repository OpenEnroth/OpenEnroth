#pragma once

#include <array>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"
#include "Library/Layout/ArtScale.h"

class Weather {
 public:
    /**
     * Puts the snowflakes at random places of the 3D view.
     *
     * @param size                      Size of the view in art pixels.
     */
    void Initialize(Sizei size);

    /**
     * Moves the snowflakes on and draws them, if it's snowing.
     *
     * @param art                       Where the 3D view goes.
     * @param size                      Size of the view in art pixels.
     */
    void Draw(const ArtScale &art, Sizei size);
    bool OnPlayerTurn(int dangle);

    std::array<Pointi, 1000> Screen_Coord; // In art pixels, from the 3D view's top left corner.
    bool bNight = false;
    bool bRenderSnow = false;

 private:
    void DrawSnow(const ArtScale &art);

 private:
    Sizei _size; // Of the 3D view that the snowflakes are in.
};

extern Weather *pWeather;
