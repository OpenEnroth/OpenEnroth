#include "Engine/Graphics/Renderer/Renderer.h"

#include "Engine/Engine.h"

#include "Engine/Graphics/Weather.h"
#include "Engine/Random/Random.h"

Weather *pWeather = new Weather;

void Weather::DrawSnow(const ArtScale &art) {
    for (unsigned int i = 0; i < Screen_Coord.size(); ++i) {
        int size = 1;
        int base = 3;
        if (i >= 950) {
            size = 4;
            base = 10;
        } else if (i >= 700) {
            size = 2;
            base = 5;
        }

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

        render->FillRect(art.rect(Screen_Coord[i], Sizei(size, size)), colorTable.White);
    }
}

void Weather::Initialize(Sizei size) {
    _size = size;
    for (Pointi &point : Screen_Coord) {
        point.x = vrng->random(size.w);
        point.y = vrng->random(size.h);
    }
}

void Weather::Draw(const ArtScale &art, Sizei size) {
    if (!bRenderSnow || !engine->config->graphics.Snow.value())
        return;
    if (_size != size)
        Initialize(size);
    DrawSnow(art);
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
