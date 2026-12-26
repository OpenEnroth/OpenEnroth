#include "MonsterHealthBar.h"

#include <memory>

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Objects/Actor.h"

#include "GUI/UI/UIGame.h"

void drawMonsterHealthBar(Actor *actor, Recti window) {
    // bar length
    unsigned int bar_length;
    if (actor->monsterInfo.hp <= 25) {
        bar_length = 25;
    } else if (actor->monsterInfo.hp < 200) {
        bar_length = actor->monsterInfo.hp;
    } else {
        bar_length = 200;
    }

    // bar colour
    std::shared_ptr<GraphicsImage> bar_image = game_ui_monster_hp_green;
    if (actor->hp <= (0.34 * actor->monsterInfo.hp)) {
        bar_image = game_ui_monster_hp_red;
    } else if (actor->hp <= (0.67 * actor->monsterInfo.hp)) {
        bar_image = game_ui_monster_hp_yellow;
    }

    // how much of bar is filled
    unsigned int bar_filled_length = bar_length;
    if (actor->hp < (int)actor->monsterInfo.hp)
        bar_filled_length = (bar_length * actor->hp) / actor->monsterInfo.hp;

    // centralise for clipping and draw
    unsigned int uX = window.x + (signed int)(window.w - bar_length) / 2;

    render->SetUIClipRect(Recti(uX, window.y + 32, bar_length, 20));
    render->DrawQuad2D(game_ui_monster_hp_background, {static_cast<int>(uX), window.y + 32});

    render->SetUIClipRect(Recti(uX, window.y + 32, bar_filled_length, 20));
    render->DrawQuad2D(bar_image, {static_cast<int>(uX), window.y + 34});

    // draw hp bar ends
    render->ResetUIClipRect();
    render->DrawQuad2D(game_ui_monster_hp_border_left, {static_cast<int>(uX) - 5, window.y + 32});
    render->DrawQuad2D(game_ui_monster_hp_border_right, {static_cast<int>(uX + bar_length), window.y + 32});
}
