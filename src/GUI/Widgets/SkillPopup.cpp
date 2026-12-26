#include "SkillPopup.h"

#include <algorithm>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Party.h"

#include "GUI/GUIFont.h"

#include "Library/Color/ColorTable.h"

#include "TextPopup.h"

static constexpr Color ui_character_skillinfo_can_learn = colorTable.White;
static constexpr Color ui_character_skillinfo_can_learn_gm = colorTable.Yellow;
static constexpr Color ui_character_skillinfo_cant_learn = colorTable.Red;

//----- (00417AD4) --------------------------------------------------------
static Color GetSkillColor(Class uPlayerClass, Skill uPlayerSkillType, Mastery skill_mastery) {
    if (skillMaxMasteryPerClass[uPlayerClass][uPlayerSkillType] >= skill_mastery)
        return ui_character_skillinfo_can_learn;
    for (Class promotionClass : promotionsForClass(uPlayerClass))
        if (skillMaxMasteryPerClass[promotionClass][uPlayerSkillType] >= skill_mastery)
            return ui_character_skillinfo_can_learn_gm;
    return ui_character_skillinfo_cant_learn;
}

//----- (00417BB5) --------------------------------------------------------
PopupSubject skillSubject(int characterIndex, Skill skill) {
    const Character &character = pParty->pCharacters[characterIndex];
    int nameWidth = 0;
    for (LstrId name : {LSTR_NORMAL, LSTR_EXPERT, LSTR_MASTER, LSTR_GRAND_1, LSTR_BONUS_2})
        nameWidth = std::max(nameWidth, assets->pFontSmallnum->GetLineWidth(localization->str(name)));

    std::string text = localization->skillDescription(skill);
    if (!localization->skillDescriptionNormal(skill).empty()) {
        text += "\n\n";
        for (Mastery mastery : allSkillMasteries()) {
            text += fmt::format("{::}{}\t{:03}:\t{:03}{}\t000\n", GetSkillColor(character.classType, skill, mastery).tag(),
                                localization->masteryName(mastery), nameWidth + 3, nameWidth + 10, localization->skillDescription(skill, mastery));
        }
    }

    int bonus = character.getActualSkillValue(skill).level() - character.getSkillValue(skill).level();
    if (bonus != 0)
        text += fmt::format("{::}\n{}\t{:03}:\t{:03}+{}\n", colorTable.White.tag(), localization->str(LSTR_BONUS_2), nameWidth + 3, nameWidth + 10, bonus);

    return textSubject(localization->skillName(skill), std::move(text));
}
