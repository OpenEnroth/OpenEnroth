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
    setBackgroundTransparentForMouseEvents(true);
    setFocusPolicy(FOCUS_STRONG);
    setSize({172, 352});
}

DialogueOptionList::~DialogueOptionList() = default;

void DialogueOptionList::setOptions(std::string_view idPrefix, const std::vector<DialogueId> &topics) {
    _options.clear();
    for (int i = 0; i < std::ssize(topics); i++) {
        Option &option = *_options.emplace_back(std::make_unique<Option>());
        option.button.setId(fmt::format("{}{}", idPrefix, i));
        option.button.hovered().connect(this, [this, i] { _currentOption = i; });
        option.button.clicked().connect(this, [this, topic = topics[i]] { _topicClicked.emit(topic); }); // A slot can destroy this button and this list.
        option.topic = topics[i];
        option.label.setFont(assets->pFontArrus.get());
        option.label.setWordWrap(true);
        option.label.setFixedWidth(TEXT_WIDTH);
        option.label.setAlignment(LABEL_ALIGN_CENTER);
        addChild(&option.button, {TEXT_X, 0});
        addChild(&option.label, {TEXT_X, 0});
        option.button.setVisible(false);
        option.label.setVisible(false);
    }
    _currentOption = topics.empty() ? -1 : 0;
}

std::optional<DialogueId> DialogueOptionList::topicAt(Pointi point) const {
    for (const std::unique_ptr<Option> &option : _options)
        if (option->button.isVisible() && option->button.hitRect().contains(point))
            return option->topic;
    return std::nullopt;
}

void DialogueOptionList::update(const std::vector<std::string> &texts, const DialogueOptionStyle &style,
                                DialogueOptionSpacing spacing, int topShift) {
    assert(texts.size() == _options.size());

    GUIFont *font = assets->pFontArrus.get();
    auto takesRoom = [&](int i) { return style.emptyOptionsTakeRoom || !texts[i].empty(); };

    int allTextHeight = 0;
    int count = 0;
    for (int i = 0; i < std::ssize(texts); i++) {
        if (!takesRoom(i))
            continue;
        allTextHeight += font->CalcTextHeight(texts[i], TEXT_WIDTH, 0);
        count++;
    }

    // Spread options keep vanilla's gap where the box has room for it, and the block they make is centered in the box.
    int y = topShift;
    int gap = 0;
    if (spacing == DIALOGUE_OPTIONS_SPREAD) {
        int boxHeight = BODY_HEIGHT - topShift;
        int between = style.gap - 1; // Between an option's text and the next option, besides the gap.
        gap = std::min(MAX_SPACING, (boxHeight - allTextHeight) / std::max(count, 1));
        if (count > 1)
            gap = std::min(gap, (boxHeight - allTextHeight) / (count - 1) - between); // So that the block fits.
        gap = std::max(gap, 0);
        int blockHeight = allTextHeight + (count - 1) * (gap + between);
        y = BODY_TOP + topShift + (boxHeight - blockHeight) / 2;
    }

    for (int i = 0; i < std::ssize(texts); i++) {
        _options[i]->button.setVisible(takesRoom(i));
        _options[i]->label.setVisible(takesRoom(i) && !texts[i].empty());
    }
    if (_currentOption >= 0 && !_options[_currentOption]->button.isVisible())
        _currentOption = -1;

    for (int i = 0; i < std::ssize(texts); i++) {
        Option &option = *_options[i];
        if (!takesRoom(i))
            continue;

        int textHeight = font->CalcTextHeight(texts[i], TEXT_WIDTH, 0);
        option.button.setSize({TEXT_WIDTH - 1, textHeight + style.buttonMargin - 1}); // A button takes the column and the row after it too.
        moveChild(&option.button, {TEXT_X, y - style.buttonMargin / 2});
        option.label.setText(texts[i]);
        option.button.setHint(style.textAsHint ? texts[i] : std::string());
        option.label.setColor(i == _currentOption ? style.currentColor : style.color);
        moveChild(&option.label, {TEXT_X, y});

        if (spacing == DIALOGUE_OPTIONS_DENSE) {
            y += font->GetHeight() - 3 + textHeight;
        } else {
            y += textHeight - 1 + style.gap + gap;
        }
    }
}

void DialogueOptionList::hide() {
    for (const std::unique_ptr<Option> &option : _options) {
        option->button.setVisible(false);
        option->label.setVisible(false);
    }
}

bool DialogueOptionList::keyPressEvent(const WidgetKeyEvent &event) {
    int count = size();
    if (count == 0 || event.isAutoRepeat)
        return false;

    if (event.matches(INPUT_ACTION_DIALOG_PRESS)) {
        if (_currentOption >= 0 && _options[_currentOption]->button.isVisible())
            _options[_currentOption]->button.click();
        return true;
    }

    if (event.matches(INPUT_ACTION_DIALOG_DOWN)) {
        stepCurrentOption(1);
    } else if (event.matches(INPUT_ACTION_DIALOG_UP)) {
        stepCurrentOption(-1);
    } else {
        return false;
    }
    return true;
}

bool DialogueOptionList::shortcutOverrideEvent(const WidgetKeyEvent &event) {
    return size() > 0 && (event.matches(INPUT_ACTION_DIALOG_PRESS) || event.matches(INPUT_ACTION_DIALOG_UP) || event.matches(INPUT_ACTION_DIALOG_DOWN));
}

void DialogueOptionList::stepCurrentOption(int step) {
    int count = size();
    int from = _currentOption >= 0 ? _currentOption : (step > 0 ? count - 1 : 0);
    for (int distance = 1; distance <= count; distance++) {
        int i = ((from + distance * step) % count + count) % count;
        if (_options[i]->button.isVisible()) {
            _currentOption = i;
            return;
        }
    }
}
