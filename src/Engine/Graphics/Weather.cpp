#include "Engine/Graphics/Weather.h"

#include <cstdint>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Random/Random.h"

Weather *pWeather = new Weather;

static constexpr int FLAKES_PER_VANILLA_VIEW = 1000;

/**
 * @param index                         Index of a snowflake.
 * @return                              Its size in art pixels, and how many pixels wide the range is that a step to
 *                                      the side is picked from.
 */
static std::pair<int, int> flakeSizeAndDrift(int index) {
    int kind = index % FLAKES_PER_VANILLA_VIEW;
    if (kind >= 950)
        return {4, 10};
    if (kind >= 700)
        return {2, 5};
    return {1, 3};
}

void Weather::Initialize() {
    std::int64_t area = std::int64_t(_size.w) * _size.h;
    Screen_Coord.resize(FLAKES_PER_VANILLA_VIEW * area / (VIEW_OPENING_SIZE.w * VIEW_OPENING_SIZE.h));
    for (Pointi &point : Screen_Coord) {
        point.x = vrng->random(_size.w);
        point.y = vrng->random(_size.h);
    }
}

void Weather::setSize(Sizei size) {
    if (_size == size)
        return;
    _size = size;
    Initialize();
}

void Weather::update() {
    if (!isSnowing())
        return;

    for (int i = 0; i < Screen_Coord.size(); ++i) {
        auto [size, base] = flakeSizeAndDrift(i);
        Screen_Coord[i].x += vrng->random(base) - base / 2;
        Screen_Coord[i].y += vrng->random(size) + size;
        if (Screen_Coord[i].x < 0) {
            Screen_Coord[i].x = vrng->random(base);
        } else if (Screen_Coord[i].x >= _size.w - size) {
            Screen_Coord[i].x = _size.w - vrng->random(base);
        }
        if (Screen_Coord[i].y >= _size.h - size) {
            Screen_Coord[i].y = 0;
            Screen_Coord[i].x = vrng->random(_size.w - size);
        }
    }
}

void Weather::Draw(const ArtScale &art) const {
    if (!isSnowing())
        return;

    for (int i = 0; i < Screen_Coord.size(); ++i) {
        int size = flakeSizeAndDrift(i).first;
        render->FillRect(art.rect(Screen_Coord[i], Sizei(size, size)), colorTable.White);
    }
}

bool Weather::OnPlayerTurn(int dangle) {
    if (!bRenderSnow)
        return false;

    for (Pointi &point : Screen_Coord) {
        point.x += dangle;
        if (point.x < _size.w) {
            if (point.x >= 0)
                continue;
            point.x += _size.w;
        } else {
            point.x -= _size.w;
        }
    }

    return true;
}

bool Weather::isSnowing() const {
    return bRenderSnow && engine->config->graphics.Snow.value();
}
