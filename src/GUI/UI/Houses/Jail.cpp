#include "GUI/UI/Houses/Jail.h"

#include "GUI/GUIFont.h"

#include "Engine/AssetsManager.h"
#include "Engine/Localization.h"

void GUIWindow_Jail::houseSpecificDialogue() {
    showColumnMessage(localization->str(LSTR_FOR_YOUR_NUMEROUS_CRIMES_AND_EVIL_DEEDS), colorTable.PaleCanary, COLUMN_MESSAGE_WHOLE_COLUMN);
}

void GUIWindow_Jail::houseDialogueOptionSelected(DialogueId option) {
    _currentDialogue = option;
}
