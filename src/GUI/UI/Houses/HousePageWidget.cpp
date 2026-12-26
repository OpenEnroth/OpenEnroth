#include "HousePageWidget.h"

#include <cassert>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"

#include "Library/Color/ColorTable.h"

static constexpr int PART_SPACING = 13; // A line of text, as between the paragraphs of vanilla.

HousePageWidget::HousePageWidget(DialogueId dialogue) : _dialogue(dialogue) {
    content()->addChild(&_parts, 0, 0);
    content()->addChild(&_notice, 0, 0);
    content()->setAlignment(&_notice, CELL_FILL, CELL_CENTER);

    _parts.setBackgroundTransparentForMouseEvents(true);
    _parts.grid()->setColumn(0, {.stretch = 1});
    _parts.grid()->setRowSpacing(PART_SPACING);
    _parts.grid()->setRow(0, {.stretch = 1});

    _notice.setFont(assets->pFontArrus.get());
    _notice.setWordWrap(true);
    _notice.setAlignment(LABEL_ALIGN_CENTER);
    _notice.setVisible(false);
}

HousePageWidget::~HousePageWidget() = default;

void HousePageWidget::addPart(Widget *part) {
    _partCount++;
    _parts.grid()->setRow(_partCount, {});
    _parts.addChild(part, _partCount, 0);
    _parts.grid()->setRow(_partCount + 1, LayoutTrack(_parts.grid()->row(0)));
}

void HousePageWidget::addStretchingPart(Widget *part) {
    _parts.grid()->setRow(0, {});
    addPart(part);
    _parts.grid()->setRow(_partCount, {.stretch = 1});
}

void HousePageWidget::addText(std::function<std::string()> text, Color color, GUIFont *font) {
    Text &result = *_texts.emplace_back(std::make_unique<Text>());
    result.text = std::move(text);
    result.label.setFont(font ? font : assets->pFontArrus.get());
    result.label.setColor(color);
    result.label.setWordWrap(true);
    result.label.setAlignment(LABEL_ALIGN_CENTER);
    addPart(&result.label);
}

TopicListWidget *HousePageWidget::addTopics(std::string_view idPrefix, const std::vector<DialogueId> &topics, DialogueOptionSpacing spacing) {
    assert(!_topics);
    _topics = std::make_unique<TopicListWidget>(spacing);
    if (spacing == DIALOGUE_OPTIONS_SPREAD) {
        addStretchingPart(_topics.get());
    } else {
        addPart(_topics.get());
    }
    _topics->setOptions(idPrefix, topics);
    _topics->setFollowMode(LIST_FOLLOWS_MOUSE);
    _topics->setFocus();
    return _topics.get();
}

LineEdit *HousePageWidget::addAmount() {
    assert(!_amount);
    _amount = std::make_unique<LineEdit>();
    _amount->setId("House_Amount");
    _amount->setFont(assets->pFontArrus.get());
    _amount->setColor(colorTable.White);
    _amount->setAlignment(LABEL_ALIGN_CENTER);
    _amount->setDigitsOnly(true);
    _amount->setMaxLength(10);
    addPart(_amount.get());
    return _amount.get();
}

void HousePageWidget::setNotice(const std::optional<HouseNotice> &notice) {
    _parts.setVisible(!notice);
    _notice.setVisible(notice.has_value());
    if (!notice)
        return;
    _notice.setText(notice->text);
    _notice.setColor(notice->color);
}

void HousePageWidget::updateTexts() {
    for (const std::unique_ptr<Text> &text : _texts) {
        text->label.setText(text->text());
        text->label.setVisible(!text->label.text().empty());
    }
}
