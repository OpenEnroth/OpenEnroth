#include "DialogueOptionList.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Engine/AssetsManager.h"

#include "GUI/GUIFont.h"

#include "Utility/String/Format.h"

static constexpr int TEXT_X = 16;
static constexpr int TEXT_WIDTH = 144;
static constexpr int BODY_TOP = 138;
static constexpr int BODY_HEIGHT = 174;
static constexpr int MAX_SPACING = 32;

DialogueOptionList::DialogueOptionList() {
    setSize({172, 352});
    setCurrentFollowsMouse(true);
    activated().connect(this, [this](int index) { button(index).click(); });
}

DialogueOptionList::~DialogueOptionList() = default;

void DialogueOptionList::setOptions(std::string_view idPrefix, const std::vector<DialogueId> &topics) {
    _options.clear();
    setCount(std::ssize(topics));
    for (int i = 0; i < count(); i++) {
        Option &option = *_options.emplace_back(std::make_unique<Option>());
        option.button.setId(fmt::format("{}{}", idPrefix, i));
        option.button.clicked().connect(this, [this, topic = topics[i]] { _topicClicked.emit(topic); }); // A slot can destroy this button and this list.
        option.topic = topics[i];
        option.label.setFont(assets->pFontArrus.get());
        option.label.setWordWrap(true);
        option.label.setFixedWidth(TEXT_WIDTH);
        option.label.setAlignment(LABEL_ALIGN_CENTER);
        addChild(&option.button, {TEXT_X, 0});
        setItemButton(i, &option.button);
        addChild(&option.label, {TEXT_X, 0});
    }
}

void DialogueOptionList::setTexts(const std::vector<std::optional<std::string>> &texts) {
    assert(texts.size() == _options.size());
    for (int i = 0; i < count(); i++) {
        Option &option = *_options[i];
        bool shown = texts[i].has_value();
        option.label.setText(texts[i].value_or(""));
        option.button.setVisible(shown);
        option.label.setVisible(shown);
        setItemEnabled(i, shown);
    }
}

bool DialogueOptionList::hasShownOptions() const {
    for (int i = 0; i < count(); i++)
        if (isItemEnabled(i))
            return true;
    return false;
}

std::optional<DialogueId> DialogueOptionList::topicAt(Pointi point) const {
    for (const std::unique_ptr<Option> &option : _options)
        if (option->button.isVisible() && option->button.hitRect().contains(point))
            return option->topic;
    return std::nullopt;
}

void DialogueOptionList::layOut(const DialogueOptionStyle &style, DialogueOptionSpacing spacing, int topShift) {
    GUIFont *font = assets->pFontArrus.get();

    int allTextHeight = 0;
    int shownCount = 0;
    for (int i = 0; i < count(); i++) {
        if (!isItemEnabled(i))
            continue;
        allTextHeight += font->CalcTextHeight(_options[i]->label.text(), TEXT_WIDTH, 0);
        shownCount++;
    }

    // Spread options keep vanilla's gap where the box has room for it, and the block they make is centered in the box.
    int y = topShift;
    int gap = 0;
    if (spacing == DIALOGUE_OPTIONS_SPREAD) {
        int boxHeight = BODY_HEIGHT - topShift;
        int between = style.gap - 1; // Between an option's text and the next option, besides the gap.
        gap = std::min(MAX_SPACING, (boxHeight - allTextHeight) / std::max(shownCount, 1));
        if (shownCount > 1)
            gap = std::min(gap, (boxHeight - allTextHeight) / (shownCount - 1) - between); // So that the block fits.
        gap = std::max(gap, 0);
        int blockHeight = allTextHeight + (shownCount - 1) * (gap + between);
        y = BODY_TOP + topShift + (boxHeight - blockHeight) / 2;
    }

    for (int i = 0; i < count(); i++) {
        if (!isItemEnabled(i))
            continue;

        Option &option = *_options[i];
        const std::string &text = option.label.text();
        int textHeight = font->CalcTextHeight(text, TEXT_WIDTH, 0);
        option.button.setSize({TEXT_WIDTH - 1, textHeight + style.buttonMargin - 1}); // A button takes the column and the row after it too.
        moveChild(&option.button, {TEXT_X, y - style.buttonMargin / 2});
        option.button.setHint(style.textAsHint ? text : std::string());
        option.label.setColor(i == currentIndex() ? style.currentColor : style.color);
        moveChild(&option.label, {TEXT_X, y});

        if (spacing == DIALOGUE_OPTIONS_DENSE) {
            y += font->GetHeight() - 3 + textHeight;
        } else {
            y += textHeight - 1 + style.gap + gap;
        }
    }
}
