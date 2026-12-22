#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Timer.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Renderer/UiTransform.h"

#include "GUI/GUIFont.h"
#include "GUI/UI/UIQuickReference.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Signals/DeferredCalls.h"

std::shared_ptr<GraphicsImage> ui_game_quickref_background;

static void closeQuickReference() {
    back_to_game();
    deferredCalls().clearInput();
    PlayButtonClickSound();
    onEscape();
}

GUIWindow_QuickReference::GUIWindow_QuickReference() : GameScreenOverlay(WINDOW_QUICK_REFERENCE, CHARACTERS_INACTIVE) {
    // 004304E7 Game_EventLoop --- part
    gameTimer->setPaused(true);
    current_screen_type = SCREEN_QUICK_REFERENCE;

    if (!ui_game_quickref_background)
        ui_game_quickref_background = assets->getIcon("quikref");
    view().setBackground(ui_game_quickref_background);

    // The names are on the top line of the art, the other rows start under it and follow the font.
    int rowHeight = assets->pFontArrus->GetHeight() + 1;
    auto rowY = [rowHeight](int row) { return row == 0 ? 10 : 39 + (row - 1) * rowHeight; };

    std::array<LstrId, ROW_COUNT> headings = {
        LSTR_NAME, LSTR_LEVEL, LSTR_CLASS, LSTR_HP, LSTR_SP, LSTR_AC, LSTR_ATTACK, LSTR_DMG, LSTR_SHOOT, LSTR_DMG,
        LSTR_SKILLS, LSTR_POINTS, LSTR_COND, LSTR_QSPELL
    };
    for (int row = 0; row < ROW_COUNT; row++) {
        Label &heading = _headings[row];
        heading.setFont(assets->pFontArrus.get());
        heading.setFixedWidth(60);
        heading.setTruncated(true);
        heading.setText(localization->str(headings[row]));
        view().addChild(&heading, {14, rowY(row)});
    }

    for (int i = 0; i < _cells.size(); i++) {
        for (int row = 0; row < ROW_COUNT; row++) {
            Label &cell = _cells[i][row];
            cell.setFont(assets->pFontArrus.get());
            cell.setFixedWidth(84);
            cell.setTruncated(true);
            view().addChild(&cell, {81 + 94 * i, rowY(row)});
        }
    }

    // Reputation and fame sit 4 units inside the ends of the dark box, which runs from 11 to 371.
    _reputation.setFont(assets->pFontArrus.get());
    _reputation.setFixedWidth(200);
    view().addChild(&_reputation, {15, 315});
    _fame.setFont(assets->pFontArrus.get());
    _fame.setFixedWidth(150);
    _fame.setAlignment(LABEL_ALIGN_RIGHT);
    view().addChild(&_fame, {367 - 150, 315});

    _exit.setId("QuickReference_Exit");
    _exit.clicked().connect(this, [this] { escape(); });
    _exit.setHint(localization->str(LSTR_EXIT_DIALOGUE));
    _exit.setSize({75, 33});
    view().addChild(&_exit, {383, 308});
    addWidgetButton(&_exit);
}

GUIWindow_QuickReference::~GUIWindow_QuickReference() = default;

void GUIWindow_QuickReference::Update() {
    for (int i = 0; i < _cells.size(); i++) {
        Character &character = pParty->pCharacters[i];
        std::array<Label, ROW_COUNT> &cells = _cells[i];
        auto set = [&cells](int row, std::string text, Color color) {
            cells[row].setText(std::move(text));
            cells[row].setColor(color);
        };

        Color levelColor = character.GetActualLevel() <= character.GetBaseLevel() ? character.GetExperienceDisplayColor() : ui_character_bonus_text_color;
        std::string quickSpell = character.uQuickSpell != SPELL_NONE ? pSpellStats->pInfos[character.uQuickSpell].pShortName : localization->str(LSTR_NONE);

        set(0, character.name, ui_character_header_text_color);
        set(1, fmt::format("{}", character.GetActualLevel()), levelColor);
        set(2, localization->expand(localization->className(character.classType)), colorTable.White);
        set(3, fmt::format("{}", character.health), UI_GetHealthManaAndOtherQualitiesStringColor(character.health, character.GetMaxHealth()));
        set(4, fmt::format("{}", character.mana), UI_GetHealthManaAndOtherQualitiesStringColor(character.mana, character.GetMaxMana()));
        set(5, fmt::format("{}", character.GetActualAC()), UI_GetHealthManaAndOtherQualitiesStringColor(character.GetActualAC(), character.GetBaseAC()));
        set(6, fmt::format("{:+}", character.GetActualAttack(false)), colorTable.White);
        set(7, character.GetMeleeDamageString(), colorTable.White);
        set(8, fmt::format("{:+}", character.GetRangedAttack()), colorTable.White);
        set(9, character.GetRangedDamageString(), colorTable.White);
        set(10, fmt::format("{}", character.visibleSkillCount()), colorTable.White);
        set(11, fmt::format("{}", character.uSkillPoints), character.uSkillPoints ? ui_character_bonus_text_color : ui_character_default_text_color);
        set(12, localization->characterConditionName(character.GetMajorConditionIdx()), GetConditionDrawColor(character.GetMajorConditionIdx()));
        set(13, quickSpell, colorTable.White);
    }

    Color reputationColor = ui_character_bonus_text_color;
    if (pParty->GetPartyReputation() >= 0)
        reputationColor = pParty->GetPartyReputation() <= 5 ? ui_character_default_text_color : ui_character_bonus_text_color_neg;
    _reputation.setText(fmt::format("{}: {::}{}\f00000", localization->str(LSTR_REPUTATION), reputationColor.tag(),
                                    GetReputationString(pParty->GetPartyReputation())));

    _fame.setText(fmt::format("{}: {}", localization->str(LSTR_FAME), pParty->fame()));

    GameScreenOverlay::Update();
}

bool GUIWindow_QuickReference::escape() {
    closeQuickReference(); // Destroys this window.
    return true;
}
