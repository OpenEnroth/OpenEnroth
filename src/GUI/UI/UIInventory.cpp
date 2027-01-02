#include "GUI/UI/UIInventory.h"

#include "Engine/Engine.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Party.h"
#include "Engine/Spells/CastSpellInfo.h"

#include "GUI/GUIButton.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/Widgets/PaperdollWidget.h"

#include "Io/KeyboardInputHandler.h"
#include "Io/Mouse.h"

GUIWindow_Inventory_CastSpell::GUIWindow_Inventory_CastSpell(Pointi position, Sizei dimensions, CastSpellInfo *spellInfo, std::string_view hint) :
    TargetedSpellUI(WINDOW_CAST_SPELL_IN_INVENTORY, position, dimensions, spellInfo, hint) {
    pBtn_ExitCancel = CreateButton({392, 318}, {75, 33}, BUTTON_TYPE_NORMAL, 0, UIMSG_Escape, 0, INPUT_ACTION_INVALID, localization->str(LSTR_CANCEL), {ui_buttdesc2});
    current_character_screen_window = WINDOW_CHARACTER_INVENTORY;
    current_screen_type = SCREEN_CASTING;
}

void GUIWindow_Inventory_CastSpell::Update() {
    draw_leather();
    CharacterUI_InventoryTab_Draw(&pParty->activeCharacter(), true);
    CharacterUI_DrawPaperdoll(&pParty->activeCharacter());
    render->DrawQuad2D(dialogue_ui_x_x_u, pBtn_ExitCancel->rect.topLeft());
}

void GUIWindow_Inventory_CastSpell::pickItem(InventoryEntry item) {
    CastSpellInfo *info = spellInfo();
    info->flags &= ~ON_CAST_TargetedEnchantment;
    info->targetCharacterIndex = pParty->activeCharacterIndex();
    info->targetInventoryIndex = item.index();
    ptr_50C9A4_ItemToEnchant = item.get();
    IsEnchantingInProgress = false;
    engine->_messageQueue->clear();
    mouse->SetCursorImage("MICON1");
    AfterEnchClickEventId = UIMSG_Escape;
    AfterEnchClickEventSecondParam = 0;
    AfterEnchClickEventTimeout = Duration::fromRealtimeSeconds(2);
}

GUIWindow_Inventory_CastSpell *enchantingWindow() {
    return dynamic_cast<GUIWindow_Inventory_CastSpell *>(pGUIWindow_CastTargetedSpell.get());
}
