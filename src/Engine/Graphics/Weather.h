#pragma once

#include <vector>

#include "Engine/Graphics/Viewport.h"

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"
#include "Library/Layout/ArtScale.h"

class Weather {
 public:
    /**
     * Puts the snowflakes at random places of the 3D view.
     */
    void Initialize();

    /**
     * Scatters the snowflakes again if the 3D view has another size now. A bigger view gets more of them.
     *
     * @param size                      Size of the view in art pixels.
     */
    void setSize(Sizei size);

    /**
     * Moves the snowflakes on, if it's snowing.
     */
    void update();

    /**
     * Draws the snowflakes, if it's snowing.
     *
     * @param art                       Where the 3D view goes.
     */
    void Draw(const ArtScale &art) const;
    bool OnPlayerTurn(int dangle);

    std::vector<Pointi> Screen_Coord; // In art pixels, from the 3D view's top left corner.
    bool bNight = false;
    bool bRenderSnow = false;

 private:
    [[nodiscard]] bool isSnowing() const;

 private:
    Sizei _size = VIEW_OPENING_SIZE; // Of the 3D view that the snowflakes are in, in art pixels.
};

extern Weather *pWeather;
