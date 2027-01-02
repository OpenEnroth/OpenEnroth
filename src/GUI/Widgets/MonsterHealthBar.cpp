#include "MonsterHealthBar.h"

#include <algorithm>
#include <memory>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Objects/Actor.h"

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"

#include "InterfaceArt.h"

MonsterHealthBar::MonsterHealthBar(const Actor &actor) {
    setTransparentForMouseEvents(true);

    unsigned int length = std::clamp(actor.monsterInfo.hp, 25u, 200u);

    _bar = game_ui_monster_hp_green;
    if (actor.hp <= (0.34 * actor.monsterInfo.hp)) {
        _bar = game_ui_monster_hp_red;
    } else if (actor.hp <= (0.67 * actor.monsterInfo.hp)) {
        _bar = game_ui_monster_hp_yellow;
    }

    unsigned int filled = length;
    if (actor.hp < static_cast<int>(actor.monsterInfo.hp))
        filled = (length * actor.hp) / actor.monsterInfo.hp;
    _length = length;
    _filled = filled;

    setFixedSize({_length, 20});
}

MonsterHealthBar::~MonsterHealthBar() = default;

void MonsterHealthBar::paint(Renderer *renderer) {
    auto draw = [this, renderer](const std::shared_ptr<GraphicsImage> &image, Pointi position) {
        renderer->DrawQuad2D(image, art().rect(position, image->size()));
    };
    renderer->pushClipRect(rect());
    draw(game_ui_monster_hp_background, {0, 0});
    renderer->popClipRect();
    renderer->pushClipRect(art().rect(Recti(0, 0, _filled, 20)));
    draw(_bar, {0, 2});
    renderer->popClipRect();
    draw(game_ui_monster_hp_border_left, {-5, 0});
    draw(game_ui_monster_hp_border_right, {_length, 0});
}
