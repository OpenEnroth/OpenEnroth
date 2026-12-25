#include "GUI/UI/UIInventory.h"

#include <string>

#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/mm7_data.h"

#include "GUI/UI/UICharacter.h"

#include "Io/Mouse.h"

static void closeCastWindow() {
    if (enchantingActiveCharacter != -1) {
        pParty->setActiveCharacterIndex(enchantingActiveCharacter);
        pParty->switchToNextActiveCharacter();
        enchantingActiveCharacter = -1;
        if (pParty->bTurnBasedModeOn)
            pTurnEngine->ApplyPlayerAction();
    }
    if (ptr_50C9A4_ItemToEnchant &&
        ptr_50C9A4_ItemToEnchant->itemId != ITEM_NULL) {
        ptr_50C9A4_ItemToEnchant->flags &= ~ITEM_ENCHANT_ANIMATION_MASK;
        ItemEnchantmentTimer = 0_ticks;
        ptr_50C9A4_ItemToEnchant = nullptr;
    }
    onEscape();
}

InventoryTargetScreen::InventoryTargetScreen(CastSpellInfo *spellInfo) :
    TargetedSpellUI(spellInfo), _inventory("CastSpell_InventoryGrid") {
    _inventory.grid()->clicked().connect(this, [this] { pParty->activeCharacter().OnInventoryLeftClick(_inventory.mousePoint()); });
    setCharacterScreenPage(CHARACTER_PAGE_INVENTORY); // The screen counts as the character screen's inventory page.
    setScreenType(SCREEN_CASTING);

    view()->setFixedSize({460, 344});
    view()->addChild(&_inventory, {0, 0});
    _cancel.setId("CastSpell_Cancel");
    _cancel.clicked().connect(this, &InventoryTargetScreen::escape);
    _cancel.setHint(std::string(localization->str(LSTR_CANCEL)));
    _cancel.setImage(dialogue_ui_x_x_u);
    view()->addChild(&_cancel, {384, 310});

    setColumn(&_column);
    _paperdoll.addTo(_column.window(), _column.top(), "CastSpell_Paperdoll");
    _paperdoll.leftClicked().connect(this, OnPaperdollLeftClick);

    _escapeTimer.timeout().connect(this, &InventoryTargetScreen::escape);
    updateWidgets();
}

InventoryTargetScreen::~InventoryTargetScreen() = default;

void InventoryTargetScreen::close() {
    TargetedSpellUI::close();
    enchantingActiveCharacter = -1;
    ptr_50C9A4_ItemToEnchant = nullptr;
}

void InventoryTargetScreen::updateWidgets() {
    _inventory.setInventory(&pParty->activeCharacter().inventory);
    _paperdoll.setCharacter(&pParty->activeCharacter());
}

void InventoryTargetScreen::escape() {
    bool isPicked = !(spellInfo()->flags & ON_CAST_TargetedEnchantment);
    if (isPicked && spellInfo()->uSpellID != SPELL_NONE) {
        escapeAfter(Duration()); // The spell is cast later in the frame, and the screen has to be there for it.
        return;
    }
    closeCastWindow();
}

void InventoryTargetScreen::pickItem(InventoryEntry item) {
    spellInfo()->flags &= ~ON_CAST_TargetedEnchantment;
    spellInfo()->targetCharacterIndex = pParty->activeCharacterIndex();
    spellInfo()->targetInventoryIndex = item.index();
    ptr_50C9A4_ItemToEnchant = item.get();
    IsEnchantingInProgress = false;
    mouse->SetCursorImage("MICON1");
    escapeAfter(Duration::fromRealtimeSeconds(2));
}

void InventoryTargetScreen::escapeAfter(Duration delay) {
    _escapeTimer.startOnce(delay);
}

InventoryTargetScreen *enchantingWindow() {
    return dynamic_cast<InventoryTargetScreen *>(pGUIWindow_CastTargetedSpell.get());
}
