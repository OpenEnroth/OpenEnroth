#include "SaveSlotList.h"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/EngineGlobals.h"

#include "Library/Color/ColorTable.h"
#include "Library/Platform/Interface/Platform.h"

#include "Media/Audio/AudioPlayer.h"

#include "Utility/String/Format.h"

static constexpr int ROW_HEIGHT = 21;

SaveSlotList::SaveSlotList(std::string_view idPrefix) {
    setSize({212, static_cast<int>(_rows.size()) * ROW_HEIGHT});
    setArrowsRepeat(true);
    setWrapAround(false);
    currentMovedByKey().connect(this, [this] {
        _scrollBar.setValue(std::clamp(scrollPosition(), currentIndex() - static_cast<int>(_rows.size()) + 1, currentIndex()));
    });

    for (int i = 0; i < _rows.size(); i++) {
        Button &button = _rows[i].button;
        button.setId(fmt::format("{}_Slot{}", idPrefix, i));
        button.setSize({191, 18});
        button.clicked().connect(this, [this, i](bool isDoubleClick) { clickRow(i, isDoubleClick); });
        addChild(&button, {0, ROW_HEIGHT * i});

        Label &name = _rows[i].name;
        name.setFont(assets->pFontSmallnum.get());
        name.setTruncated(true);
        addChild(&name, {6, 1 + ROW_HEIGHT * i});
    }

    _scrollBar.setId(fmt::format("{}_Scroll", idPrefix));
    _scrollBar.setTrackRect({0, 17, 17, 107});
    _scrollBar.setThumb(assets->getIcon("con_x"), {1, 1}, 89);
    _scrollBar.setPageStep(_rows.size());
    _scrollBar.setArrows({17, 17}, assets->getIcon("ar_up_dn"), {0, -17}, assets->getIcon("ar_dn_dn"), {0, 107}); // The arrows win the rows they share with the track.
    _scrollBar.actionTriggered().connect(this, [] { pAudioPlayer->playUISound(SOUND_StartMainChoice02); });
    addChild(&_scrollBar, {194, 1});
}

SaveSlotList::~SaveSlotList() = default;

void SaveSlotList::setNames(std::vector<std::string> names) {
    _names = std::move(names);
    setCount(std::ssize(_names));
    _scrollBar.setMaximum(count() - static_cast<int>(_rows.size()));
}

void SaveSlotList::setName(int index, std::string name) {
    _names[index] = std::move(name);
}

void SaveSlotList::updateRows(std::optional<std::string_view> typedName) {
    for (int row = 0; row < _rows.size(); row++) {
        Label &name = _rows[row].name;
        int index = scrollPosition() + row;
        if (index >= count()) {
            name.setText("");
            continue;
        }

        bool current = index == currentIndex();
        name.setColor(current ? colorTable.LaserLemon : colorTable.White);
        if (current && typedName) {
            bool cursor = platform->tickCount() % 1000 > 500;
            name.setFixedWidth(175);
            name.setText(fmt::format("{}{}", *typedName, cursor ? "_" : ""));
        } else {
            name.setFixedWidth(185);
            name.setText(_names[index]);
        }
    }
}

bool SaveSlotList::keyPressEvent(const WidgetKeyEvent &event) {
    return !event.isTextInput && ListPanel::keyPressEvent(event);
}

bool SaveSlotList::shortcutOverrideEvent(const WidgetKeyEvent &event) {
    return false;
}

void SaveSlotList::clickRow(int row, bool isDoubleClick) {
    int index = scrollPosition() + row;
    if (index < count()) {
        setCurrentIndex(index);
    } else {
        index = -1;
    }
    _slotClicked.emit(index, isDoubleClick);
}
