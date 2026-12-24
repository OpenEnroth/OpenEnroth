#include "MonsterHealthBar.h"

#include <algorithm>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Objects/Actor.h"

#include "GUI/UI/UIGame.h"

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
    Recti area = rect();
    renderer->SetUIClipRect(area);
    renderer->DrawQuad2D(game_ui_monster_hp_background, area.topLeft());
    renderer->SetUIClipRect(Recti(area.topLeft(), Sizei(_filled, area.h)));
    renderer->DrawQuad2D(_bar, area.topLeft() + Pointi(0, 2));
    renderer->ResetUIClipRect();
    renderer->DrawQuad2D(game_ui_monster_hp_border_left, area.topLeft() - Pointi(5, 0));
    renderer->DrawQuad2D(game_ui_monster_hp_border_right, area.topRight());
}
