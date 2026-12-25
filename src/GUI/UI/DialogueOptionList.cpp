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


static constexpr int TEXT_MARGIN = 3; // Of an option's button above and below its text.
static constexpr int MAX_SPACE = 32; // Between two spread options.

DialogueOptionList::DialogueOptionList(DialogueOptionSpacing spacing) : _spacing(spacing) {
    grid()->setColumn(0, {.stretch = 1});
    currentIndexChanged().connect(this, &DialogueOptionList::updateColors);
}

DialogueOptionList::~DialogueOptionList() = default;

void DialogueOptionList::setColors(Color color, Color currentColor) {
    _color = color;
    _currentColor = currentColor;
    updateColors();
}

void DialogueOptionList::setOptions(std::string_view idPrefix, const std::vector<DialogueId> &topics) {
    setCount(std::ssize(topics));
    _options.clear();
    _needsCurrent = true;
    for (int i = 0; i < count(); i++) {
        Option &option = *_options.emplace_back(std::make_unique<Option>());
        option.button.setId(fmt::format("{}{}", idPrefix, i));
        option.button.clicked().connect(this, [this, topic = topics[i]] { _topicClicked.emit(topic); }); // A slot can destroy this button.
        option.topic = topics[i];
        option.label.setFont(assets->pFontArrus.get());
        option.label.setWordWrap(true);
        option.label.setAlignment(LABEL_ALIGN_CENTER);
        option.label.layoutBox()->setMargins({0, TEXT_MARGIN, 0, TEXT_MARGIN});
        addChild(&option.button, 2 * i + 1, 0);
        setItemButton(i, &option.button);
        addChild(&option.label, 2 * i + 1, 0);
    }
    updateRows();
    updateColors();
}

void DialogueOptionList::setTexts(const std::vector<std::string> &texts) {
    assert(texts.size() == _options.size());
    for (int i = 0; i < count(); i++) {
        Option &option = *_options[i];
        option.shown = !texts[i].empty();
        option.label.setText(texts[i]);
        option.button.setHint(_textAsHint ? option.label.text() : std::string());
        option.button.setVisible(option.shown);
        option.label.setVisible(option.shown);
        setItemEnabled(i, option.shown);
    }
    if (auto first = std::ranges::find(_options, true, [](const auto &option) { return option->shown; }); _needsCurrent && first != _options.end()) {
        if (currentIndex() < 0)
            setCurrentIndex(first - _options.begin());
        _needsCurrent = false;
    }
    updateRows();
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

void DialogueOptionList::updateRows() {
    LayoutTrack none = {.maxSize = 0};
    LayoutTrack outside = none; // Above the first shown option and below the last one.
    LayoutTrack between = none;
    if (_spacing == DIALOGUE_OPTIONS_SPREAD) {
        outside = {.stretch = 1}; // The options get the same share of the height each, with their texts in the middle.
        between = {.maxSize = MAX_SPACE, .stretch = 2};
    } else {
        int space = assets->pFontArrus->GetHeight() - 3 - 2 * TEXT_MARGIN;
        between = {.minSize = space, .maxSize = space};
    }

    bool isFirst = true;
    for (int i = 0; i < count(); i++) {
        bool shown = _options[i]->shown;
        grid()->setRow(2 * i, !shown ? none : isFirst ? outside : between);
        isFirst = isFirst && !shown;
    }
    grid()->setRow(2 * count(), outside);
    for (int row = 2 * count() + 1; row < grid()->rowCount(); row++)
        grid()->setRow(row, {}); // Of the options before `setOptions()`.
}

void DialogueOptionList::updateColors() {
    for (int i = 0; i < _options.size(); i++)
        _options[i]->label.setColor(i == currentIndex() ? _currentColor : _color);
}
