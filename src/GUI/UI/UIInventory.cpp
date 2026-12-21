#include "GUI/UI/UIInventory.h"

#include <initializer_list>
#include <string>

#include "Engine/Localization.h"
#include "Engine/Party.h"

#include "GUI/UI/UICharacter.h"

GUIWindow_Inventory_CastSpell::GUIWindow_Inventory_CastSpell(CastSpellInfo *spellInfo) :
    TargetedSpellUI(WINDOW_CAST_SPELL_IN_INVENTORY, spellInfo, CHARACTERS_ACTIVE), _inventory("CastSpell_InventoryGrid") {
    _inventory.grid().clicked().connect(this, [this] { pParty->activeCharacter().OnInventoryLeftClick(_inventory.mousePoint()); });
    setCharacterScreenPage(WINDOW_CHARACTER_INVENTORY); // The window counts as the character screen's inventory page.
    current_screen_type = SCREEN_CASTING;

    view().setSize({460, 344});
    view().addChild(&_inventory, {0, 0});
    _cancel.setId("CastSpell_Cancel");
    _cancel.setMessage(UIMSG_Escape);
    _cancel.setHint(std::string(localization->str(LSTR_CANCEL)));
    _cancel.setImage(dialogue_ui_x_x_u);
    view().addChild(&_cancel, {384, 310});

    CanvasPanel &dollWindow = columnWindow(); // Each call puts its panel on the screen, the window one goes first.
    _paperdoll.addTo(dollWindow, columnTop(), "CastSpell_Paperdoll");
    _paperdoll.clickArea().clicked().connect(this, [this] {
        Pointi point = _paperdoll.mousePoint();
        OnPaperdollLeftClick(point, _paperdoll.slotAt(point), _paperdoll.isRingViewShown());
    });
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
