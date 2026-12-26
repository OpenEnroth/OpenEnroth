#include "MinimapIconsWidget.h"

#include <memory>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Party.h"
#include "Engine/Tables/IconFrameTable.h"
#include "Engine/Timer.h"

#include "GUI/GUIWindow.h"
#include "GUI/Screens/GameUi.h"

#include "Media/MediaPlayer.h"

MinimapIconsWidget::MinimapIconsWidget() {
    setTransparentForMouseEvents(true);
}

//----- (00441498) --------------------------------------------------------
void MinimapIconsWidget::paint(Renderer *renderer) {
    if (pMovie_Track)
        return;
    auto draw = [&](const std::shared_ptr<GraphicsImage> &image, Pointi position) {
        renderer->DrawQuad2D(image, art().rect(position, image->size()));
    };
    if (pParty->TorchlightActive())
        draw(pIconsFrameTable->animationFrame(game_ui_torchLight, animTimer->time()), {0, 0});
    if (pParty->wizardEyeActive())
        draw(pIconsFrameTable->animationFrame(game_ui_wizardEye, animTimer->time()), {138, 0});
}
