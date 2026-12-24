#include "MinimapIcons.h"

#include <memory>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Party.h"
#include "Engine/Tables/IconFrameTable.h"
#include "Engine/Timer.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIGame.h"

#include "Media/MediaPlayer.h"

MinimapIcons::MinimapIcons() {
    setTransparentForMouseEvents(true);
}

//----- (00441498) --------------------------------------------------------
void MinimapIcons::paint(Renderer *renderer) {
    if (pMovie_Track)
        return;
    auto draw = [&](const std::shared_ptr<GraphicsImage> &image, Pointi position) {
        renderer->DrawQuad2D(image, art().rect(position, image->size()));
    };
    if (current_screen_type == SCREEN_GAME ||
        current_screen_type == SCREEN_MENU ||
        current_screen_type == SCREEN_OPTIONS ||
        current_screen_type == SCREEN_REST ||
        current_screen_type == SCREEN_SPELL_BOOK ||
        current_screen_type == SCREEN_CHEST ||
        current_screen_type == SCREEN_SAVEGAME ||
        current_screen_type == SCREEN_LOADGAME ||
        current_screen_type == SCREEN_CHEST_INVENTORY ||
        current_screen_type == SCREEN_BOOKS ||
        current_screen_type == SCREEN_BRANCHLESS_NPC_DIALOG ||
        current_screen_type == SCREEN_QUICK_REFERENCE) {
        if (pParty->TorchlightActive())
            draw(pIconsFrameTable->animationFrame(game_ui_torchLight, animTimer->time()), {0, 0});
        if (pParty->wizardEyeActive())
            draw(pIconsFrameTable->animationFrame(game_ui_wizardEye, animTimer->time()), {138, 0});
    }
}
