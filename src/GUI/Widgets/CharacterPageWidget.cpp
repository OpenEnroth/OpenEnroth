#include "CharacterPageWidget.h"

#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Character.h"

#include "InterfaceColors.h"

CharacterPageWidget::CharacterPageWidget(std::shared_ptr<GraphicsImage> background) {
    setFixedSize({460, 344});
    setBackground(std::move(background));
}

void CharacterPageWidget::addHeaderLabel(Label *label, LabelAlignment alignment) {
    label->setFont(assets->pFontArrus.get());
    label->setAlignment(alignment);
    label->setFixedSize({HEADER_BOX.w - 2 * TEXT_INSET, HEADER_BOX.h});
    addChild(label, {HEADER_BOX.x + TEXT_INSET, HEADER_BOX.y});
}

std::string CharacterPageWidget::skillPointsText(const Character &character) {
    Color color = character.uSkillPoints ? ui_character_bonus_text_color : ui_character_default_text_color;
    return fmt::format("{}: {::}{}", localization->str(LSTR_SKILL_POINTS), color.tag(), character.uSkillPoints);
}
