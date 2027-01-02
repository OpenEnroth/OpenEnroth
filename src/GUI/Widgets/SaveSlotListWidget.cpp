#include "SaveSlotListWidget.h"

#include <memory>
#include <string_view>
#include <utility>

#include "Engine/AssetsManager.h"

#include "Library/Color/ColorTable.h"

#include "Media/Audio/AudioPlayer.h"

SaveSlotListWidget::SaveSlotListWidget(std::string_view idPrefix, std::shared_ptr<GraphicsImage> menu, Pointi position) :
    TextListWidget(fmt::format("{}_Slot", idPrefix), 7, {193, 19}, 2) {
    setFont(assets->pFontSmallnum.get());
    setTextColors(colorTable.White, colorTable.LaserLemon);
    setTextMargins(7, 1);
    setRowsImage(std::move(menu), Recti(position, Sizei(193, 6 * 21))); // The seventh row in the art has the frame of the list under it.

    grid()->setColumnMinimumWidth(0, 195);
    scrollBar()->setId(fmt::format("{}_Scroll", idPrefix));
    scrollBar()->setTrack({0, 17, 17, 107});
    scrollBar()->setThumb(assets->getIcon("con_x"), {1, 1}, 89);
    scrollBar()->setArrows({17, 17}, assets->getIcon("ar_up_dn"), {0, -17}, assets->getIcon("ar_dn_dn"), {0, 107});
    scrollBar()->arrowPressed().connect(this, [] { pAudioPlayer->playUISound(SOUND_StartMainChoice02); });
}

SaveSlotListWidget::~SaveSlotListWidget() = default;
