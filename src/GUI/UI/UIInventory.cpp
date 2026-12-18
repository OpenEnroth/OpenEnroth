#include "GUI/UI/UIInventory.h"

#include <initializer_list>
#include <string>

#include "Engine/Localization.h"
#include "Engine/Party.h"

#include "GUI/GUIButton.h"
#include "GUI/UI/UICharacter.h"

GUIWindow_Inventory_CastSpell::GUIWindow_Inventory_CastSpell(CastSpellInfo *spellInfo) :
    TargetedSpellUI(WINDOW_CAST_SPELL_IN_INVENTORY, spellInfo, CHARACTERS_ACTIVE), _inventory("CastSpell_InventoryGrid", UIMSG_InventoryLeftClick) {
    current_character_screen_window = WINDOW_CHARACTER_INVENTORY;
    current_screen_type = SCREEN_CASTING;

    view().setSize({460, 344});
    view().addChild(&_inventory, {0, 0});
    _cancel.setId("CastSpell_Cancel");
    _cancel.setMessage(UIMSG_Escape);
    _cancel.setHint(std::string(localization->str(LSTR_CANCEL)));
    _cancel.setImage(dialogue_ui_x_x_u);
    view().addChild(&_cancel, {384, 310});

    _doll.setId("CastSpell_Paperdoll");
    _doll.setMessage(UIMSG_ClickPaperdoll);
    _doll.setSize({164, 345});
    columnTop().addChild(&_doll, {8, 0});
    columnBottom();

    for (Button *button : std::initializer_list<Button *>{&_inventory.grid(), &_cancel, &_doll})
        addWidgetButton(button);
}

GUIWindow_Inventory_CastSpell::~GUIWindow_Inventory_CastSpell() = default;

void GUIWindow_Inventory_CastSpell::Update() {
    _inventory.setInventory(&pParty->activeCharacter().inventory);
    CharacterUI_DrawPaperdoll(&pParty->activeCharacter(), columnTop().rect().topLeft() - Pointi(468, 0));
    gameScreen()->paintColumnFrame(); // The paperdoll shows through the window of the frame.
    GameScreenOverlay::Update();
}
