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
#include "GUI/Widgets/Panel.h"
#include "GUI/Widgets/Picture.h"

#include "Utility/IndexedArray.h"

static constexpr IndexedArray<const char *, PartyAlignment_Good, PartyAlignment_Evil> ProgressBarResourceByAlignment = {
    {PartyAlignment_Good, "bardata-b"},
    {PartyAlignment_Neutral, "bardata"},
    {PartyAlignment_Evil, "bardata-c"}
};

GUIProgressBar *pGameLoadingUI_ProgressBar = new GUIProgressBar();

namespace {

/**
 * Red bar that grows across the loading box as the map loads.
 */
class LoadingBar : public Widget {
 public:
    explicit LoadingBar(int length) {
        setMouseTransparent(true);
        box().setMinSize({length, 16});
        box().setMaxSize({length, 16});
    }

    virtual void paint() override {
        render->FillRect(rect(), colorTable.Red);
    }
};

} // namespace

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

        CanvasPanel box;
        box.setBackground(progressbar_dungeon);
        Picture icon(pIconsFrameTable->animationFrame(turnHourIconId, 0_ticks));
        box.addChild(&icon, Pointi(20, 24));
        LoadingBar bar(static_cast<int>(std::lround(113.0 * uProgressCurrent / uProgressMax)));
        box.addChild(&bar, Pointi(94, 42));
        Pointi viewShift((pViewport.w - LEGACY_VIEWPORT.w) / 2, (pViewport.h - LEGACY_VIEWPORT.h) / 2); // The box stays centered in the 3D view.
        box.layoutBox().layout(Recti(Pointi(80, 122) + viewShift, progressbar_dungeon->size()));
        box.paint();
    } else {
        Recti barArea(172, 459, 300, 12); // The slot of the bar in the picture.
        float progress = static_cast<float>(uProgressCurrent) / uProgressMax;
        if (loading_bg) {
            PaintingPlacement placement = placePainting(loading_bg->size());
            render->DrawPainting(loading_bg, placement.rect);
            // The bar is clipped to the slot like vanilla's and scaled with the picture.
            int width = std::min(progressbar_loading->width(), static_cast<int>(std::lround(barArea.w * progress)));
            if (width > 0) {
                Recti source(0, 0, width, barArea.h);
                render->DrawPainting(progressbar_loading, paintingPixels(placement, Recti(barArea.topLeft(), source.size())), source);
            }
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
