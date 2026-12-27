#include "ItemTargetScreen.h"

#include <string>

#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIEnums.h"
#include "GUI/Widgets/InterfaceArt.h"

#include "Io/Mouse.h"

#include "CharacterScreen.h"
#include "OpenScreens.h"

ItemTargetScreen::ItemTargetScreen(CastSpellInfo *spellInfo) :
    SpellTargetScreen(spellInfo), _inventory("CastSpell_InventoryGrid") {
    CharacterUI_LoadPaperdollTextures();
    _inventory.grid()->clicked().connect(this, [this] { pickItem(_inventory.grid()->entryAt(mouse->position())); });
    setCharacterScreenPage(CHARACTER_PAGE_INVENTORY);
    setScreenType(SCREEN_CASTING);

    view()->setFixedSize({460, 344});
    view()->addChild(&_inventory, {0, 0});
    _cancel.setId("CastSpell_Cancel");
    _cancel.clicked().connect(this, &ItemTargetScreen::escape);
    _cancel.setHint(std::string(localization->str(LSTR_CANCEL)));
    _cancel.setImage(dialogue_ui_x_x_u);
    view()->addChild(&_cancel, {384, 310});

    setColumn(&_column);
    _paperdoll.addTo(_column.opening(), _column.top(), "CastSpell_Paperdoll");
    _paperdoll.leftClicked().connect(this, [this](Pointi, ItemSlot slot, bool) {
        if (slot != ITEM_SLOT_INVALID)
            pickItem(pParty->activeCharacter().inventory.entry(slot));
    });

    _escapeTimer.timeout().connect(this, &ItemTargetScreen::escape);
    updateWidgets();
}

ItemTargetScreen::~ItemTargetScreen() = default;

void ItemTargetScreen::close() {
    SpellTargetScreen::close();
    enchantingActiveCharacter = -1;
}

void ItemTargetScreen::updateWidgets() {
    _inventory.setInventory(&pParty->activeCharacter().inventory);
    _paperdoll.setCharacter(&pParty->activeCharacter());
}

void ItemTargetScreen::escape() {
    if (_item && spellInfo()->uSpellID != SPELL_NONE) {
        escapeAfter(Duration()); // The spell is cast later in the frame, and the screen has to be there for it.
        return;
    }

    if (enchantingActiveCharacter != -1) {
        pParty->setActiveCharacterIndex(enchantingActiveCharacter);
        pParty->switchToNextActiveCharacter();
        enchantingActiveCharacter = -1;
        if (pParty->bTurnBasedModeOn)
            pTurnEngine->ApplyPlayerAction();
    }
    if (_item && _item->itemId != ITEM_NULL) {
        _item->flags &= ~ITEM_ENCHANT_ANIMATION_MASK;
        ItemEnchantmentTimer = 0_ticks;
    }
    onEscape();
}

void ItemTargetScreen::escapeAfter(Duration delay) {
    _escapeTimer.startOnce(delay);
}

void ItemTargetScreen::pickItem(InventoryEntry item) {
    if (!item || _item)
        return;

    _item = item.get();
    spellInfo()->flags &= ~ON_CAST_TargetedEnchantment;
    spellInfo()->targetCharacterIndex = pParty->activeCharacterIndex();
    spellInfo()->targetInventoryIndex = item.index();
    mouse->SetCursorImage("MICON1");
    escapeAfter(Duration::fromRealtimeSeconds(2));
}

ItemTargetScreen *enchantingScreen() {
    return dynamic_cast<ItemTargetScreen *>(pGUIWindow_CastTargetedSpell.get());
}
