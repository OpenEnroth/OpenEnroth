#include "DialogueOptionList.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Party.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIFont.h"
#include "GUI/UI/Popups/SkillPopup.h"


static constexpr int TEXT_X = 16;
static constexpr int TEXT_WIDTH = 144;
static constexpr int BODY_TOP = 138;
static constexpr int BODY_HEIGHT = 174;
static constexpr int MAX_SPACING = 32;

DialogueOptionList::DialogueOptionList() {
    setFixedSize({172, 352});
}

DialogueOptionList::~DialogueOptionList() = default;

void DialogueOptionList::setOptions(std::string_view idPrefix, const std::vector<DialogueId> &topics) {
    setCount(std::ssize(topics));
    _options.clear();
    for (int i = 0; i < count(); i++) {
        Option &option = *_options.emplace_back(std::make_unique<Option>());
        option.button.setId(fmt::format("{}{}", idPrefix, i));
        option.button.clicked().connect(this, [this, topic = topics[i]] { _topicClicked.emit(topic); }); // A slot can destroy this button.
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
        option.shown = texts[i].has_value();
        option.label.setText(texts[i].value_or(""));
        option.button.setVisible(option.shown);
        option.label.setVisible(option.shown);
        setItemEnabled(i, !option.label.text().empty());
    }
}

bool DialogueOptionList::hasShownOptions() const {
    return std::ranges::any_of(_options, [](const auto &option) { return option->shown; });
}

std::optional<DialogueId> DialogueOptionList::topicAt(Pointi point) {
    int index = indexAt(point);
    return index >= 0 ? std::optional(topic(index)) : std::nullopt;
}

std::optional<PopupSubject> DialogueOptionList::popupSubjectAt(Pointi point) {
    std::optional<DialogueId> topic = topicAt(point);
    if (!topic || !IsSkillLearningDialogue(*topic) || !pParty->hasActiveCharacter())
        return std::nullopt;

    Skill skill = GetLearningDialogueSkill(*topic);
    const Character &character = pParty->activeCharacter();
    if (skillMaxMasteryPerClass[character.classType][skill] == MASTERY_NONE || character.pActiveSkills[skill])
        return std::nullopt;
    return skillSubject(pParty->activeCharacterIndex(), skill);
}

void DialogueOptionList::layOut(const DialogueOptionStyle &style, DialogueOptionSpacing spacing, int topShift) {
    GUIFont *font = assets->pFontArrus.get();

    int allTextHeight = 0;
    int shownCount = 0;
    for (int i = 0; i < count(); i++) {
        if (!_options[i]->shown)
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
        Option &option = *_options[i];
        if (!option.shown)
            continue;

        const std::string &text = option.label.text();
        int textHeight = font->CalcTextHeight(text, TEXT_WIDTH, 0);
        option.button.setFixedSize({TEXT_WIDTH, textHeight + style.buttonMargin});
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
