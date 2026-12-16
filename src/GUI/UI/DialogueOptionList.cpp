#include "DialogueOptionList.h"

#include <algorithm>
#include <memory>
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
static constexpr int BUTTON_X = 12;
static constexpr int BUTTON_WIDTH = 140;

DialogueOptionList::DialogueOptionList() {
    setMouseTransparent(true);
    setSize({172, 352});
}

DialogueOptionList::~DialogueOptionList() = default;

void DialogueOptionList::setOptions(std::string_view idPrefix, UIMessageType message, const std::vector<int> &params) {
    _options.clear();
    for (int i = 0; i < std::ssize(params); i++) {
        Option &option = *_options.emplace_back(std::make_unique<Option>());
        option.button.setId(fmt::format("{}{}", idPrefix, i));
        option.button.setMessage(message, params[i]);
        option.label.setFont(assets->pFontArrus.get());
        option.label.setWordWrap(true);
        option.label.setFixedWidth(TEXT_WIDTH);
        option.label.setAlignment(LABEL_ALIGN_CENTER);
        addChild(&option.button, {BUTTON_X, 0});
        addChild(&option.label, {TEXT_X, 0});
        option.button.setVisible(false);
        option.label.setVisible(false);
    }
}

std::vector<Button *> DialogueOptionList::buttons() {
    std::vector<Button *> result;
    for (const std::unique_ptr<Option> &option : _options)
        result.push_back(&option->button);
    return result;
}

void DialogueOptionList::setParam(int index, int param) {
    Button &button = _options[index]->button;
    button.setMessage(button.message(), param);
}

void DialogueOptionList::update(const std::vector<std::string> &texts, int selected, const DialogueOptionStyle &style,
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

    int gap = 0;
    int offset = topShift;
    if (spacing == DIALOGUE_OPTIONS_SPREAD) {
        gap = std::min(MAX_SPACING, (BODY_HEIGHT - topShift - allTextHeight) / std::max(count, 1));
        offset += (BODY_HEIGHT - topShift - gap * count - allTextHeight) / 2 - gap / 2 + BODY_TOP;
    }

    for (int i = 0; i < std::ssize(texts); i++) {
        Option &option = *_options[i];
        bool shown = takesRoom(i);
        option.button.setVisible(shown);
        option.label.setVisible(shown && !texts[i].empty());
        if (!shown)
            continue;

        int textHeight = font->CalcTextHeight(texts[i], TEXT_WIDTH, 0);
        int y = gap + offset;
        option.button.setSize({BUTTON_WIDTH, textHeight + style.buttonMargin});
        moveChild(&option.button, {BUTTON_X, y});
        option.label.setText(texts[i]);
        option.button.setHint(style.textAsHint ? texts[i] : std::string());
        option.label.setColor(i == selected ? style.selectedColor : style.color);
        moveChild(&option.label, {TEXT_X, y});

        if (spacing == DIALOGUE_OPTIONS_DENSE) {
            offset += font->GetHeight() - 3 + textHeight;
        } else {
            offset = y + textHeight - 1 + style.gap;
        }
    }
}

void DialogueOptionList::hide() {
    for (const std::unique_ptr<Option> &option : _options) {
        option->button.setVisible(false);
        option->label.setVisible(false);
    }
}
