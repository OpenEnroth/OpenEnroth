#include "SaveSlotListWidget.h"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"

#include "Library/Color/ColorTable.h"

#include "Media/Audio/AudioPlayer.h"


static constexpr int NAME_WIDTH = 185;

SaveSlotListWidget::SaveSlotListWidget(std::string_view idPrefix) {
    grid()->setRowSpacing(3);
    grid()->setColumn(0, {.minSize = 6});
    grid()->setColumn(2, {.minSize = 3});
    setArrowsRepeat(true);
    setWrapAround(false);
    currentIndexChanged().connect(this, &SaveSlotListWidget::showCurrent);

    for (int i = 0; i < _rows.size(); i++) {
        Button &button = _rows[i].button;
        button.setId(fmt::format("{}_Slot{}", idPrefix, i));
        button.setFixedSize({191, 18});
        button.clicked().connect(this, [this, i] { clickRow(i); });
        button.doubleClicked().connect(this, [this] {
            if (_isSameSlotClicked)
                _slotDoubleClicked.emit();
        });
        addChild(&button, i, 0, 1, 2);

        Label &name = _rows[i].name;
        name.setFont(assets->pFontSmallnum.get());
        name.setTruncated(true);
        name.setFixedWidth(NAME_WIDTH);
        addChild(&name, i, 1);
        setAlignment(&name, CELL_FILL, CELL_CENTER);
    }

    _scrollBar.setId(fmt::format("{}_Scroll", idPrefix));
    _scrollBar.setTrack({0, 17, 17, 107});
    _scrollBar.setThumb(assets->getIcon("con_x"), {1, 1}, 89);
    _scrollBar.setPageStep(_rows.size());
    _scrollBar.setArrows({17, 17}, assets->getIcon("ar_up_dn"), {0, -17}, assets->getIcon("ar_dn_dn"), {0, 107});
    _scrollBar.actionTriggered().connect(this, [] { pAudioPlayer->playUISound(SOUND_StartMainChoice02); });
    addChild(&_scrollBar, 0, 3, _rows.size());
    setAlignment(&_scrollBar, CELL_START, CELL_CENTER);
}

SaveSlotListWidget::~SaveSlotListWidget() = default;

void SaveSlotListWidget::setNames(std::vector<std::string> names) {
    _names = std::move(names);
    setCount(std::ssize(_names));
    _scrollBar.setMaximum(count() - static_cast<int>(_rows.size()));
}

void SaveSlotListWidget::setName(int index, std::string name) {
    _names[index] = std::move(name);
}

void SaveSlotListWidget::showCurrent() {
    _scrollBar.setValue(std::clamp(scrollPosition(), currentIndex() - static_cast<int>(_rows.size()) + 1, currentIndex()));
}

std::optional<Pointi> SaveSlotListWidget::currentNamePosition() const {
    int row = currentIndex() - scrollPosition();
    if (currentIndex() == -1 || row < 0 || row >= _rows.size())
        return std::nullopt;
    return art().toArt(_rows[row].name.rect().topLeft());
}

void SaveSlotListWidget::updateRows() {
    for (int row = 0; row < _rows.size(); row++) {
        Label &name = _rows[row].name;
        int index = scrollPosition() + row;
        bool current = index == currentIndex();
        name.setColor(current ? colorTable.LaserLemon : colorTable.White);
        name.setText(index < count() && (!current || _currentNameVisible) ? _names[index] : std::string());
    }
}

void SaveSlotListWidget::clickRow(int row) {
    int index = scrollPosition() + row;
    _isSameSlotClicked = index == std::exchange(_clickedSlot, index) && index < count();
    if (index < count())
        setCurrentIndex(index);
    _rowClicked.emit();
}
