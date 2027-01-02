#include "TopicListWidget.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"

#include "GUI/GUIFont.h"

#include "SkillPopup.h"

static constexpr int TEXT_MARGIN = 3; // Of a topic's button above and below its text.
static constexpr int MAX_SPACE = 32; // Between two spread topics.

TopicListWidget::TopicListWidget(TopicSpacing spacing) : _spacing(spacing) {
    grid()->setColumnStretch(0, 1);
    currentIndexChanged().connect(this, [this] {
        _hiddenIndex = -1;
        updateColors();
    });
}

TopicListWidget::~TopicListWidget() = default;

void TopicListWidget::setColors(Color color, Color currentColor) {
    _color = color;
    _currentColor = currentColor;
    updateColors();
}

void TopicListWidget::setTopics(std::string_view idPrefix, const std::vector<DialogueId> &topics) {
    setCount(std::ssize(topics));
    _hiddenIndex = -1;
    _topics.clear();
    for (int i = 0; i < count(); i++) {
        Topic &topic = *_topics.emplace_back(std::make_unique<Topic>());
        topic.button.setId(fmt::format("{}{}", idPrefix, i));
        topic.button.clicked().connect(this, [this, id = topics[i]] { _topicClicked.emit(id); }); // A slot can destroy this button.
        topic.id = topics[i];
        topic.label.setFont(assets->pFontArrus.get());
        topic.label.setWordWrap(true);
        topic.label.setAlignment(LABEL_ALIGN_CENTER);
        topic.label.layout()->setMargins({0, TEXT_MARGIN, 0, TEXT_MARGIN});
        addChild(&topic.button, 2 * i + 1, 0);
        setEntryButton(i, &topic.button);
        addChild(&topic.label, 2 * i + 1, 0);
    }
    updateRows();
    updateColors();
}

void TopicListWidget::setTexts(const std::vector<std::string> &texts) {
    assert(texts.size() == _topics.size());
    int playersIndex = _hiddenIndex >= 0 ? _hiddenIndex : currentIndex();
    for (int i = 0; i < count(); i++) {
        Topic &topic = *_topics[i];
        topic.shown = !texts[i].empty();
        topic.label.setText(texts[i]);
        topic.button.setHint(_textAsHint ? topic.label.text() : std::string());
        topic.button.setVisible(topic.shown);
        topic.label.setVisible(topic.shown);
        setEntryEnabled(i, topic.shown);
    }
    if (playersIndex >= 0 && _topics[playersIndex]->shown) {
        setCurrentIndex(playersIndex);
        _hiddenIndex = -1;
    } else {
        if (currentIndex() < 0)
            setCurrentIndex(nextIndex(NAVIGATION_DOWN));
        _hiddenIndex = playersIndex;
    }
    updateRows();
}

std::optional<PopupSubject> TopicListWidget::popupSubjectAt(Pointi point) {
    std::optional<DialogueId> topic = topicAt(point);
    if (!topic || !IsSkillLearningDialogue(*topic) || !pParty->hasActiveCharacter())
        return std::nullopt;

    Skill skill = GetLearningDialogueSkill(*topic);
    const Character &character = pParty->activeCharacter();
    if (skillMaxMasteryPerClass[character.classType][skill] == MASTERY_NONE || character.pActiveSkills[skill])
        return std::nullopt;
    return skillSubject(character, skill);
}

std::optional<DialogueId> TopicListWidget::topicAt(Pointi point) {
    int index = indexAt(point);
    return index >= 0 ? std::optional(topic(index)) : std::nullopt;
}

void TopicListWidget::updateRows() {
    LayoutTrack none = {.maxSize = 0};
    LayoutTrack outside = none; // Above the first shown topic and below the last one.
    LayoutTrack between = none;
    if (_spacing == TOPICS_SPREAD) {
        outside = {.stretch = 1}; // The topics get the same share of the height each, with their texts in the middle.
        between = {.maxSize = MAX_SPACE, .stretch = 2};
    } else {
        int space = assets->pFontArrus->GetHeight() - 3 - 2 * TEXT_MARGIN;
        between = {.minSize = space, .maxSize = space};
    }

    bool isFirst = true;
    for (int i = 0; i < count(); i++) {
        bool shown = _topics[i]->shown;
        grid()->setRow(2 * i, !shown ? none : isFirst ? outside : between);
        isFirst = isFirst && !shown;
    }
    grid()->setRow(2 * count(), outside);
    for (int row = 2 * count() + 1; row < grid()->rowCount(); row++)
        grid()->setRow(row, LayoutTrack()); // Rows left over from a longer list.
}

void TopicListWidget::updateColors() {
    for (int i = 0; i < _topics.size(); i++)
        _topics[i]->label.setColor(i == currentIndex() ? _currentColor : _color);
}
