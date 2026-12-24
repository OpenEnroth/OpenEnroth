#include "SpellPopup.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Localization.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Spells/Spells.h"

#include "GUI/GUIFont.h"

#include "Library/Color/ColorTable.h"

/**
 * @param info                          Texts of a spell.
 * @return                              The spell's description, then what each mastery gives, in two columns.
 */
static std::string spellText(const SpellInfo &info) {
    GUIFont *font = assets->pFontSmallnum.get();
    std::array rows = {std::pair(LSTR_NORMAL, &info.pBasicSkillDesc), std::pair(LSTR_EXPERT, &info.pExpertSkillDesc),
                       std::pair(LSTR_MASTER, &info.pMasterSkillDesc), std::pair(LSTR_GRAND_1, &info.pGrandmasterSkillDesc)};

    int nameWidth = 0;
    for (auto [name, text] : rows)
        nameWidth = std::max(nameWidth, font->GetLineWidth(localization->str(name)));

    std::string result = info.pDescription + "\n";
    for (auto [name, text] : rows)
        result += fmt::format("\n\t000{}\t{:03}:\t{:03}{}", localization->str(name), nameWidth + 3, nameWidth + 10, *text);
    return result;
}

SpellPopup::SpellPopup(SpellId spell, Mastery mastery) : PopupBox(POPUP_BELOW_MOUSE) {
    setFixedWidth(460);
    setMinSize({460, 150});
    grid()->setColumn(0, {.minSize = 96, .maxSize = 96});
    grid()->setColumn(1, {.stretch = 1});
    grid()->setRow(1, {.stretch = 1});
    grid()->setColumnSpacing(12);
    grid()->setRowSpacing(10);

    const SpellInfo &info = pSpellStats->pInfos[spell];
    Label *text = makeText(assets->pFontSmallnum.get(), colorTable.White, spellText(info));
    addChild(makeTitle(assets->pFontArrus.get(), colorTable.PaleCanary, info.name), 0, 1);
    addChild(text, 1, 1);
    setAlignment(text, CELL_FILL, CELL_START);

    GUIFont *comic = assets->pFontComic.get();
    Label *cost = makeTitle(comic, colorTable.White, fmt::format("{}\n{}", localization->str(LSTR_SP_COST), pSpellDatas[spell].mana_per_skill[mastery]));
    addChild(makeTitle(comic, colorTable.White, localization->skillName(skillForSpell(spell))), 0, 0, 2, 1);
    addChild(cost, 0, 0, 2, 1);
    setAlignment(cost, CELL_FILL, CELL_END);
}

SpellPopup::~SpellPopup() = default;

PopupSubject spellSubject(SpellId spell, Mastery mastery) {
    return {pSpellStats->pInfos[spell].name, [=] { return std::make_unique<SpellPopup>(spell, mastery); }};
}
