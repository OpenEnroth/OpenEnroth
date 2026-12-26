#include "HouseSpeakersWidget.h"

#include <memory>
#include <vector>

#include "Engine/AssetsManager.h"

#include "Library/Color/ColorTable.h"

#include "Utility/String/Format.h"

#include "GUI/Screens/HouseScreen.h"

static constexpr int MAX_NAMED_SPEAKERS = 3;
static constexpr int MAX_SPACE = 46; // Between two rows, as vanilla has between two portraits.

HouseSpeakersWidget::HouseSpeakersWidget() {
    setBackgroundTransparentForMouseEvents(true);
    grid()->setColumnSpacing(2);
    for (int column : {0, 1})
        grid()->setColumn(column, {.stretch = 1});
}

HouseSpeakersWidget::~HouseSpeakersWidget() = default;

void HouseSpeakersWidget::setSpeakers(const std::vector<HouseNpcDesc> &speakers) {
    _speakers.clear();
    for (int row = 0; row < grid()->rowCount(); row++)
        grid()->setRow(row, {});

    // Rows of the grid: space, portraits, names, space, portraits and so on.
    int row = 0;
    bool isPaired = speakers.size() > MAX_NAMED_SPEAKERS;
    int firstPaired = speakers.size() == 6 ? 0 : 1;
    for (int i = 0; i < speakers.size(); i++) {
        bool isRight = isPaired && i > firstPaired && (i - firstPaired) % 2 == 1;
        bool isLeft = isPaired && i >= firstPaired && !isRight && i + 1 < speakers.size();
        if (!isRight)
            grid()->setRow(3 * row, row == 0 ? LayoutTrack{.stretch = 1} : LayoutTrack{.maxSize = MAX_SPACE, .stretch = 2});

        Speaker &speaker = *_speakers.emplace_back(std::make_unique<Speaker>());
        speaker.portrait.setPortrait(speakers[i].icon);
        Button *button = speaker.portrait.button();
        button->setId(fmt::format("House_Npc{}", i));
        button->setHint(speakers[i].label);
        button->clicked().connect(this, [this, i] { _speakerClicked.emit(i); });
        addChild(&speaker.portrait, 3 * row + 1, isRight ? 1 : 0, 1, isLeft || isRight ? 1 : 2);
        setAlignment(&speaker.portrait, isLeft ? CELL_END : isRight ? CELL_START : CELL_CENTER, CELL_START);

        if (!isPaired) {
            speaker.name.setFont(assets->pFontCreate.get());
            speaker.name.setColor(colorTable.EasternBlue);
            speaker.name.setWordWrap(true);
            speaker.name.setAlignment(LABEL_ALIGN_CENTER);
            speaker.name.setText(speakers[i].name);
            addChild(&speaker.name, 3 * row + 2, 0, 1, 2);
        }
        if (!isLeft)
            row++;
    }
    grid()->setRow(3 * row, {.stretch = 1});
}
