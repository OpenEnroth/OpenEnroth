#include "GUI/GUIProgressBar.h"

#include <algorithm>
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
    if (uType != TYPE_Fullscreen)
        updateUiPresentation(); // The HUD is drawn under the bar.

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
        // The picture fills the window like the main menu's painting, the bar is at the interface scale where the
        // picture has it.
        updateFullScreenUiPresentation();
        const UiTransform &transform = render->uiTransform();
        Recti barArea(172, 459, 300, 12);
        Pointi bar = barArea.topLeft();
        if (loading_bg) {
            PaintingPlacement placement = placePainting(loading_bg->size());
            if (placement.factor == 1.0f && transform.scale == 1.0f) {
                Pointi position((transform.size.w - loading_bg->width()) / 2, (transform.size.h - loading_bg->height()) / 2);
                render->DrawQuad2D(loading_bg, position);
            } else {
                render->DrawPainting(loading_bg, placement.rect);
            }
            bar = panelOverPainting(placement, barArea, barArea.size());
        }
        render->SetUIClipRect(Recti(bar.x, bar.y, (double)(300 * uProgressCurrent) / (double)uProgressMax, 12));
        render->DrawQuad2D(progressbar_loading, bar);
        render->ResetUIClipRect();
    }

    render->Present();
}

bool GUIProgressBar::IsActive() {
    return uType != TYPE_None;
}
