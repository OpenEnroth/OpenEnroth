#include "GUI/UI/UIInventory.h"

#include <initializer_list>
#include <string>

#include "Engine/Engine.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/mm7_data.h"

#include "GUI/UI/UICharacter.h"

#include "Library/Signals/DeferredCalls.h"

static void closeCastWindow() {
    back_to_game();
    deferredCalls().clearInput();
    if (enchantingActiveCharacter != -1) {
        pParty->setActiveCharacterIndex(enchantingActiveCharacter);
        pParty->switchToNextActiveCharacter();
        enchantingActiveCharacter = -1;
        if (pParty->bTurnBasedModeOn)
            pTurnEngine->ApplyPlayerAction();
        AfterEnchClickEscapeTimeout = 0_ticks;
    }
    if (ptr_50C9A4_ItemToEnchant &&
        ptr_50C9A4_ItemToEnchant->itemId != ITEM_NULL) {
        ptr_50C9A4_ItemToEnchant->flags &= ~ITEM_ENCHANT_ANIMATION_MASK;
        ItemEnchantmentTimer = 0_ticks;
        ptr_50C9A4_ItemToEnchant = nullptr;
    }
    onEscape();
}

GUIWindow_Inventory_CastSpell::GUIWindow_Inventory_CastSpell(CastSpellInfo *spellInfo) :
    TargetedSpellUI(WINDOW_CAST_SPELL_IN_INVENTORY, spellInfo, CHARACTERS_ACTIVE), _inventory("CastSpell_InventoryGrid") {
    _inventory.grid().clicked().connect(this, [this] { pParty->activeCharacter().OnInventoryLeftClick(_inventory.mousePoint()); });
    setCharacterScreenPage(WINDOW_CHARACTER_INVENTORY); // The window counts as the character screen's inventory page.
    current_screen_type = SCREEN_CASTING;

    view().setSize({460, 344});
    view().addChild(&_inventory, {0, 0});
    _cancel.setId("CastSpell_Cancel");
    _cancel.clicked().connect(this, [this] { escape(); });
    _cancel.setHint(std::string(localization->str(LSTR_CANCEL)));
    _cancel.setImage(dialogue_ui_x_x_u);
    view().addChild(&_cancel, {384, 310});

    CanvasPanel &dollWindow = columnWindow(); // Each call puts its panel on the screen, the window one goes first.
    _paperdoll.addTo(dollWindow, columnTop(), "CastSpell_Paperdoll");
    _paperdoll.leftClicked().connect(this, OnPaperdollLeftClick);
    columnBottom();

    for (Button *button : std::initializer_list<Button *>{&_inventory.grid(), &_cancel, &_paperdoll.clickArea()})
        addWidgetButton(button);
}

GUIWindow_Inventory_CastSpell::~GUIWindow_Inventory_CastSpell() = default;

void GUIWindow_Inventory_CastSpell::Update() {
    _inventory.setInventory(&pParty->activeCharacter().inventory);
    _paperdoll.setCharacter(&pParty->activeCharacter());
    GameScreenOverlay::Update();
}

bool GUIWindow_Inventory_CastSpell::escape() {
    closeCastWindow(); // Destroys this window.
    return true;
}
