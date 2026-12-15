#include "GUI/GUIProgressBar.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Party.h"

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Tables/IconFrameTable.h"
#include "Engine/Random/Random.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIPainting.h"
#include "GUI/UiPresentation.h"

#include "Utility/IndexedArray.h"

static constexpr IndexedArray<const char *, PartyAlignment_Good, PartyAlignment_Evil> ProgressBarResourceByAlignment = {
    {PartyAlignment_Good, "bardata-b"},
    {PartyAlignment_Neutral, "bardata"},
    {PartyAlignment_Evil, "bardata-c"}
};

GUIProgressBar *pGameLoadingUI_ProgressBar = new GUIProgressBar();

bool GUIProgressBar::Initialize(Type type) {
    if (loading_bg)
        return false;

    Release();

    if (type == TYPE_None)
        return true;
    assert(type == TYPE_Box || type == TYPE_Fullscreen);
    uType = type;

    turnHourIconId = pIconsFrameTable->animationId("turnhour");

    if (uType == TYPE_Fullscreen) {
        loading_bg = assets->getIcon(fmt::format("loading{}.pcx", vrng->random(5) + 1));

        uProgressCurrent = 0;
        uX = 122;
        uY = 151;
        uWidth = 449;
        uHeight = 56;
        uProgressMax = 8;

        progressbar_loading = assets->getIcon("loadprog");
        Draw();
        return true;
    } else {
        progressbar_dungeon = assets->getIcon(ProgressBarResourceByAlignment[pParty->alignment]);
    }

    uProgressCurrent = 0;
    uProgressMax = 8;
    Draw();
    return true;
}

void GUIProgressBar::Reset(int maxProgress) {
    uProgressCurrent = 0;
    uProgressMax = maxProgress;
}

void GUIProgressBar::Progress() {
    uProgressCurrent = std::min(uProgressCurrent + 1, uProgressMax);
    Draw();
}

void GUIProgressBar::Release() {
    assets->evict(std::move(loading_bg));

    uType = TYPE_None;
}

void GUIProgressBar::Draw() {
    if (uType != TYPE_Fullscreen) {
        updateUiPresentation(); // The HUD is drawn under the bar.
    } else {
        updateFullScreenUiPresentation();
        render->ClearTarget(); // The picture can leave bars at the sides of the window.
    }

    // render->BeginScene3D();
    render->BeginScene2D();

    if (uType != TYPE_Fullscreen) {
        engine->DrawGUI();
        GUI_UpdateWindows();
        pParty->updateCharactersAndHirelingsEmotions();

        render->setUiOffset({(pViewport.w - LEGACY_VIEWPORT.w) / 2, (pViewport.h - LEGACY_VIEWPORT.h) / 2}); // Centered in the 3D view.
        render->DrawQuad2D(progressbar_dungeon, {80, 122});
        render->DrawQuad2D(pIconsFrameTable->animationFrame(turnHourIconId, 0_ticks), {100, 146});
        render->FillRect(Recti(174, 164, floorf((double)(113 * uProgressCurrent) / (double)uProgressMax + 0.5f), 16), colorTable.Red);
        render->setUiOffset({0, 0});
    } else {
        Recti barArea(172, 459, 300, 12); // The slot of the bar in the picture.
        float progress = static_cast<float>(uProgressCurrent) / uProgressMax;
        if (loading_bg) {
            PaintingPlacement placement = placePainting(loading_bg->size());
            render->DrawPainting(loading_bg, placement.rect);
            // The bar is scaled with the picture to fill the slot.
            Recti slot = paintingPixels(placement, barArea);
            int width = static_cast<int>(std::lround(slot.w * progress));
            int sourceWidth = static_cast<int>(std::lround(progressbar_loading->width() * progress));
            if (width > 0 && sourceWidth > 0)
                render->DrawPainting(progressbar_loading, Recti(slot.topLeft(), Sizei(width, slot.h)),
                                     Recti(0, 0, sourceWidth, progressbar_loading->height()));
        } else {
            render->SetUIClipRect(Recti(barArea.topLeft(), Sizei(barArea.w * progress, barArea.h)));
            render->DrawQuad2D(progressbar_loading, barArea.topLeft());
            render->ResetUIClipRect();
        }
    }

    render->Present();
}

bool GUIProgressBar::IsActive() {
    return uType != TYPE_None;
}
