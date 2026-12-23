#include "GUI/UI/UIPartyCreation.h"

#include <memory>
#include <string>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Party.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Timer.h"

#include "GUI/UI/PartyCreationGui.h"
#include "GUI/UiPresentation.h"

#include "Io/KeyboardInputHandler.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Logger/Logger.h"
#include "Library/Signals/DeferredCalls.h"

bool PartyCreationUI_LoopInternal();

bool PlayerCreation_Choose4Skills() {
    for (const auto& character : pParty->pCharacters) {
        int skills_count = 0;
        for (Skill i : allVisibleSkills())
            if (character.pActiveSkills[i])
                ++skills_count;

        if (skills_count != 4) return false;
    }

    return true;
}

void CreateParty_EventLoop() {
    processGuiEvents();
}

bool PartyCreationUI_Loop() {
    pAudioPlayer->MusicStop();
    gameTimer->setPaused(true);

    // This call is here b/c otherwise Character::timeToRecovery will be overwritten in the main loop from the
    // turn-based queue if we're currently in turn-based combat.
    pTurnEngine->End(false);

    pParty->Reset();
    pParty->createDefaultParty();

    pNPCStats->pNPCData = pNPCStats->pOriginalNPCData;
    pNPCStats->pGroups = pNPCStats->pOriginalGroups;
    pNPCStats->pNPCData[3].flags |= NPC_HIRED; // Lady Margaret.

    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_PartyCreation>();
    return !PartyCreationUI_LoopInternal();
}

//----- (0049695A) --------------------------------------------------------
GUIWindow_PartyCreation::GUIWindow_PartyCreation() :
    GUIWindow(WINDOW_PARTY_CREATION, {0, 0}, render->GetRenderDimensions()) {
    deferredCalls().clearInput();

    current_screen_type = SCREEN_PARTY_CREATION;

    _gui = std::make_unique<PartyCreationGui>(this);
}

GUIWindow_PartyCreation::~GUIWindow_PartyCreation() {
    keyboardInputHandler->EndTextInput(this); // The party can be accepted while a name is typed.
}

//----- (00495B39) --------------------------------------------------------
void GUIWindow_PartyCreation::updateWidgets() {
    _gui->updateScreen();
}

void GUIWindow_PartyCreation::escape() {
    if (!(engineFlags & ENGINE_ESCAPE_ENABLED))
        return;
    cancel();
}

void GUIWindow_PartyCreation::textInputEvent(TextInputResult result) {
    if (result == TEXT_INPUT_CONFIRMED)
        _gui->setTypedName(keyboardInputHandler->GetTextInput());
}

int GUIWindow_PartyCreation::selectedCharacter() const {
    return _gui->selectedCharacter();
}

std::pair<std::string, std::string> GUIWindow_PartyCreation::popupAt(Pointi point) const {
    return _gui->popupAt(point);
}

//----- (00497526) --------------------------------------------------------
bool PartyCreationUI_LoopInternal() {
    Item item;
    bool party_not_creation_flag;

    party_not_creation_flag = false;

    auto *window = static_cast<GUIWindow_PartyCreation *>(pGUIWindow_CurrentMenu.get());
    window->keyboard_input_status = WINDOW_INPUT_NONE;
    SetCurrentMenuID(MENU_CREATEPARTY);
    while (GetCurrentMenuID() == MENU_CREATEPARTY) {
        MessageLoopWithWait();

        animTimer->tick(); // This one is used for animations.

        // PlayerCreationUI_Draw();
        // MainMenu_EventLoop();
        CreateParty_EventLoop();
        presentUi();
        if (window->isCancelled()) {
            party_not_creation_flag = true;
            SetCurrentMenuID(MENU_MAIN);
            continue;
        }
        if (window->isAccepted()) {
            SetCurrentMenuID(MENU_NEWGAME);
            continue;
        }
    }

    pGUIWindow_CurrentMenu = nullptr;

    item.Reset();
    for (unsigned i = 0; i < 4; ++i) {
        if (pParty->pCharacters[i].classType == CLASS_KNIGHT)
            pParty->pCharacters[i].sResMagicBase = 10;
        // TODO(pskelton): why just CHARACTER_BUFF_RESIST_WATER?
        pParty->pCharacters[i].pCharacterBuffs[CHARACTER_BUFF_RESIST_WATER].Reset();
        for (MagicSchool page : allMagicSchools()) {
            if (pParty->pCharacters[i].pActiveSkills[skillForMagicSchool(page)]) {
                pParty->pCharacters[i].lastOpenedSpellbookPage = page;
                break;
            }
        }
        pItemTable->generateItem(ITEM_TREASURE_LEVEL_2, RANDOM_ITEM_RING, &item);
        pParty->pCharacters[i].inventory.add(item);

        pParty->pCharacters[i].health = pParty->pCharacters[i].GetMaxHealth();
        pParty->pCharacters[i].mana = pParty->pCharacters[i].GetMaxMana();
        for (Skill j : allSkills()) {
            if (!pParty->pCharacters[i].pActiveSkills[j]) continue;

            switch (j) {
            case SKILL_STAFF:
                pParty->pCharacters[i].inventory.add(Item(ITEM_STAFF));
                break;
            case SKILL_SWORD:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CRUDE_LONGSWORD));
                break;
            case SKILL_DAGGER:
                pParty->pCharacters[i].inventory.add(Item(ITEM_DAGGER));
                break;
            case SKILL_AXE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CRUDE_AXE));
                break;
            case SKILL_SPEAR:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CRUDE_SPEAR));
                break;
            case SKILL_BOW:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CROSSBOW));
                break;
            case SKILL_MACE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_MACE));
                break;
            case SKILL_BLASTER:
                MM_ERROR("No blasters at startup :p");
                break;
            case SKILL_SHIELD:
                pParty->pCharacters[i].inventory.add(Item(ITEM_WOODEN_BUCKLER));
                break;
            case SKILL_LEATHER:
                pParty->pCharacters[i].inventory.add(Item(ITEM_LEATHER_ARMOR));
                break;
            case SKILL_CHAIN:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CHAIN_MAIL));
                break;
            case SKILL_PLATE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_PLATE_ARMOR));
                break;
            case SKILL_FIRE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_FIRE_BOLT));
                pParty->pCharacters[i].bHaveSpell[SPELL_FIRE_TORCH_LIGHT] = true;
                break;
            case SKILL_AIR:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_FEATHER_FALL));
                pParty->pCharacters[i].bHaveSpell[SPELL_AIR_WIZARD_EYE] = true;
                break;
            case SKILL_WATER:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_POISON_SPRAY));
                pParty->pCharacters[i].bHaveSpell[SPELL_WATER_AWAKEN] = true;
                break;
            case SKILL_EARTH:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_SLOW));
                pParty->pCharacters[i].bHaveSpell[SPELL_EARTH_STUN] = true;
                break;
            case SKILL_SPIRIT:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_BLESS));
                pParty->pCharacters[i].bHaveSpell[SPELL_SPIRIT_DETECT_LIFE] = true;
                break;
            case SKILL_MIND:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_MIND_BLAST));
                pParty->pCharacters[i].bHaveSpell[SPELL_MIND_REMOVE_FEAR] = true;
                break;
            case SKILL_BODY:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_HEAL));
                pParty->pCharacters[i].bHaveSpell[SPELL_BODY_CURE_WEAKNESS] = true;
                break;
            case SKILL_LIGHT:
            case SKILL_DARK:
                MM_ERROR("No light/dark magic at startup");
                break;
            case SKILL_DIPLOMACY:
                MM_ERROR("No diplomacy in mm7 (yet)");
                break;
            case SKILL_ITEM_ID:
            case SKILL_REPAIR:
            case SKILL_MEDITATION:
            case SKILL_PERCEPTION:
            case SKILL_TRAP_DISARM:
            case SKILL_LEARNING:
                pParty->pCharacters[i].inventory.add(Item(ITEM_POTION_BOTTLE));
                pParty->pCharacters[i].inventory.add(Item(grng->randomSample(allLevel1Reagents())));
                break;
            case SKILL_DODGE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_LEATHER_BOOTS));
                break;
            case SKILL_UNARMED:
                pParty->pCharacters[i].inventory.add(Item(ITEM_GAUNTLETS));
                break;
            case SKILL_CLUB:
                // pParty->pCharacters[i].inventory.add(Item(ITEM_CLUB));
                break;
            default:
                break;
            }

            for (InventoryEntry entry : pParty->pCharacters[i].inventory.entries())
                entry->SetIdentified();
        }
    }

    pAudioPlayer->stopSounds();
    return party_not_creation_flag;
}
