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
#include "GUI/LoadingBar.h"
#include "GUI/PaintingLoadingBar.h"
#include "GUI/UI/PaintingPicture.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Picture.h"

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
    pParty->updateCharactersAndHirelingsEmotions();
    return true;
}

void GUIProgressBar::Reset(int maxProgress) {
    uProgressCurrent = 0;
    uProgressMax = maxProgress;
}

void GUIProgressBar::Progress() {
    uProgressCurrent = std::min(uProgressCurrent + 1, uProgressMax);
    Draw();
    if (uType != TYPE_Fullscreen)
        pParty->updateCharactersAndHirelingsEmotions();
}

void GUIProgressBar::Release() {
    assets->evict(std::move(loading_bg));

    uType = TYPE_None;
}

void GUIProgressBar::Draw() {
    if (uType == TYPE_Fullscreen) {
        drawFullScreen();
    } else {
        drawBox();
    }
}

void GUIProgressBar::drawFullScreen() {
    updateFullScreenUiPresentation();
    render->ClearTarget(); // The picture can leave bars at the sides of the window.
    render->BeginScene2D();

    PaintingPicture picture(loading_bg);
    PaintingLoadingBar bar(&picture, progressbar_loading, static_cast<float>(uProgressCurrent) / uProgressMax);
    picture.paint();
    bar.paint();

    render->Present();
}

void GUIProgressBar::drawBox() {
    presentUi([] {}, [this] { // The world stays as the last frame has drawn it.
        CanvasPanel box;
        box.setBackground(progressbar_dungeon);
        Picture icon(pIconsFrameTable->animationFrame(turnHourIconId, 0_ticks));
        box.addChild(&icon, Pointi(20, 24));
        LoadingBar bar(static_cast<int>(std::lround(113.0 * uProgressCurrent / uProgressMax)));
        box.addChild(&bar, Pointi(94, 42));
        Sizei size = progressbar_dungeon->size();
        box.layoutBox().layout(Recti(pViewport.center() - Pointi(size.w / 2, size.h / 2), size));
        box.paint();
    });
}

bool GUIProgressBar::IsActive() {
    return uType != TYPE_None;
}
