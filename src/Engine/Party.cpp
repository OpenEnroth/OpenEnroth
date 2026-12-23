#include "Engine/Party.h"

#include <cstdlib>
#include <climits>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/GameType.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Random/Random.h"
#include "Engine/SpellFxRenderer.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/IconFrameTable.h"
#include "Engine/Tables/PortraitFrameTable.h"
#include "Engine/Tables/RosterTable.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/AssetsManager.h"
#include "Engine/Tables/MapTable.h"

#include "GUI/GUIWindow.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/UIRest.h"

#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"

#include "Core/Time/Time.h"

#include "Library/Logger/Logger.h"

using Io::Mouse;

Party *pParty = nullptr;

ActionQueue *pPartyActionQueue = new ActionQueue;

//----- (0044A56A) --------------------------------------------------------
int Party::CountHirelings() {  // non hired followers
    cNonHireFollowers = 0;

    for (unsigned int i = 0; i < pNPCStats->uNumNewNPCs; ++i) {
        NPCData *npc = &pNPCStats->pNPCData[i];
        if (npc->Hired() && npc->name != pHirelings[0].name && npc->name != pHirelings[1].name)
            ++cNonHireFollowers;
    }

    return cNonHireFollowers;
}

// inlined
//----- (mm6c::004858D0) --------------------------------------------------
void Party::Zero() {
    if (engine) { // Unit tests build a `Party` without one.
        height = engine->config->gameplay.PartyHeight.value();
        eyeLevel = engine->config->gameplay.PartyEyeLevel.value();
        walkSpeed = engine->config->gameplay.PartyWalkSpeed.value();
    }
    radius = 37;
    _yawGranularity = 25;
    _yawRotationSpeed = 90;
    jump_strength = 5;
    playing_time = Time(0, 0, 0);
    last_regenerated = Time(0, 0, 0);
    PartyTimes.bountyHuntNextGenTime.fill(Time());
    PartyTimes.CounterEventValues.fill(Time());
    PartyTimes.HistoryEventTimes.fill(Time());
    PartyTimes.shopNextRefreshTime.fill(Time());
    PartyTimes.guildNextRefreshTime.fill(Time());
    PartyTimes.shopBanTimes.fill(Time());
    PartyTimes._s_times.fill(Time());
    pos = Vec3f();
    velocity = Vec3f();
    _viewYaw = 0;
    _viewPitch = 0;
    sPartySavedFlightZ = 0;
    floor_face_id = -1;
    currentWalkingSound = SOUND_Invalid;
    _6FC_water_lava_timer = Time();
    uFallStartZ = 0;
    bFlying = 0;
    hirelingScrollPosition = 0;
    cNonHireFollowers = 0;
    uCurrentYear = 0;
    uCurrentMonth = 0;
    uCurrentMonthWeek = 0;
    uCurrentDayOfMonth = 0;
    uCurrentHour = 0;
    uCurrentMinute = 0;
    uCurrentTimeSecond = 0;
    uNumFoodRations = 0;
    uNumGold = 0;
    uNumGoldInBank = 0;
    uNumDeaths = 0;
    uNumPrisonTerms = 0;
    uNumBountiesCollected = 0;
    monster_id_for_hunting.fill(MONSTER_INVALID);
    monster_for_hunting_killed.fill(false);
    days_played_without_rest = 1;
    _questBits.reset();
    pArcomageWins.fill(0);
    arenaState = ARENA_STATE_INITIAL;
    arenaLevel = ARENA_LEVEL_INVALID;
    uNumArenaWins.fill(0);
    isArtifactGenerated.fill(false);
    _autonoteBits.reset();
    uNumArcomageWins = 0;
    uNumArcomageLoses = 0;
    bTurnBasedModeOn = false;
    uFlags2 = 0;
    alignment = PartyAlignment_Neutral;
    for (SpellBuff &buff : pPartyBuffs)
        buff.Reset();
    takeHoldingItem();
    uFlags = 0;

    for (HouseId i : standartItemsInShops.indices())
        for (int j = 0; j < 12; ++j)
            standartItemsInShops[i][j].Reset();

    for (HouseId i : specialItemsInShops.indices())
        for (int j = 0; j < 12; ++j)
            specialItemsInShops[i][j].Reset();

    for (HouseId i : spellBooksInGuilds.indices())
        for (int j = 0; j < 12; ++j)
            spellBooksInGuilds[i][j].Reset();

    pHireling1Name[0] = 0;
    pHireling2Name[0] = 0;
    armageddon_timer = 0_ticks;
    armageddonDamage = 0;
    pTurnBasedCharacterRecoveryTimes.fill(0_ticks);
    InTheShopFlags.fill(0);
    uFine = 0;
    TorchLightLastIntensity = 0.0f;

    _roundingDt = 0_ticks;

    // Characters
    for (Character &player : this->pCharacters)
        player.Zero();

    // hirelings
    pHirelings.fill(NPCData());
    pHirelingsSacrifice.fill(NPCSacrificeStatus());

    // MM8's dynamic roster (no-op under MM7, which doesn't use it).
    mm8Roster = PartyMM8Roster();

    playerAlreadyPicked.fill(false);
}

// inlined
//----- (mm6c::0045BE90) --------------------------------------------------
void ActionQueue::Reset() { uNumActions = 0; }

//----- (004760C1) --------------------------------------------------------
void ActionQueue::Add(PartyAction action) {
    if (uNumActions < 30) pActions[uNumActions++] = action;
}

bool Party::checkPartyPerceptionAgainstCurrentMap() {
    int maxPerception = 0;
    for (Character &player : this->activeCharacters()) {
        if (player.CanAct()) {
            int playerPerception = player.GetPerception();
            if (playerPerception > maxPerception)
                maxPerception = playerPerception;
        }
    }
    return maxPerception >= 2 * pMapTable->pInfos[engine->_currentLoadedMapId].perceptionDifficulty;
}

int Party::canActCount() const {
    int result = 0;
    for (int i = 0; i < activeCharacterCount(); i++)
        result += pCharacters[i].CanAct();
    return result;
}

int Party::activeCharacterCount() const {
    if (gameType() == GAME_TYPE_MM8) {
        // Slot 0 (the champion) is always active. Slots 1-4 are active iff they hold a recruited
        // roster companion (`rosterId != 0`) - see `recruitRoster()`/`dismissRoster()`, which keep
        // recruited members packed contiguously from slot 1, so this always equals the real count.
        int count = 1;
        for (size_t i = 1; i < pCharacters.size(); i++) {
            if (pCharacters[i].rosterId != 0)
                count++;
        }
        return count;
    }
    return 4; // MM7's fixed party size, pCharacters has a fifth slot for MM8.
}

void Party::armSurvivable(Character &character) const {
    if (survivableHp > 0 && character._survivableHealthBonus == 0) {
        character._survivableHealthBonus = survivableHp - character.GetMaxHealth();
        character.health = character.GetMaxHealth();
    }
    if (survivableConditions)
        character._survivableConditions = true;  // counters are fresh on a new member, so they start at join time
}

// Devlin Arcanus (1) and Elsbeth Lamentia (7) wait at The Adventurer's Inn from the start. No game table says so,
// community walkthroughs do.
constexpr int kStartingInnRosterIds[] = {1, 7};

void Party::seatStartingInnRecruits() {
    assert(gameType() == GAME_TYPE_MM8);
    for (int rosterId : kStartingInnRosterIds)
        mm8Roster.addToInn(seatedCharacterFromRosterRow(rosterId));
}

void Party::seatRosterOfQuestBit(QuestBit bit) {
    if (gameType() != GAME_TYPE_MM8)
        return;
    for (size_t rosterId = 1; rosterId < rosterMm8.size(); rosterId++) {
        if (rosterMm8[rosterId].questBit <= 0 || rosterMm8[rosterId].questBit != static_cast<int>(bit))
            continue;
        if (!isRosterInParty(static_cast<int>(rosterId)) && !mm8Roster.isInInn(static_cast<int>(rosterId)))
            mm8Roster.addToInn(seatedCharacterFromRosterRow(static_cast<int>(rosterId)));
        return;
    }
}

bool Party::recruitRoster(int rosterId) {
    assert(rosterId > 0);
    if (isRosterInParty(rosterId))
        return true; // Already recruited - no-op.
    if (mm8Roster.isInInn(rosterId))
        return activateFromInn(rosterId); // Seated at the Inn by a quest bit - a join with room moves him to the party.

    Character character = characterFromRosterRow(rosterId);
    int count = activeCharacterCount();
    if (count < static_cast<int>(pCharacters.size())) {
        pCharacters[count] = std::move(character);
        armSurvivable(pCharacters[count]);
        enforcePlaceholderInertness();
        return true;
    }

    mm8Roster.addToInn(std::move(character));
    return false;
}

bool Party::dismissRoster(int rosterId) {
    if (rosterId <= 0)
        return false; // The champion (slot 0) isn't roster-backed and can't be dismissed this way.

    if (bTurnBasedModeOn) {
        // The original refuses a dismiss while turn-based mode is on (global.txt row 740).
        engine->_statusBar->setEvent(LSTR_YOU_CANNOT_DISMISS_A_CHARACTER_IN_TURN_BASED_MODE);
        return false;
    }

    for (size_t slot = 1; slot < pCharacters.size(); slot++) {
        if (pCharacters[slot].rosterId != rosterId)
            continue;

        mm8Roster.addToInn(pCharacters[slot]);

        // Compact: shift every later slot down by one so recruited members stay packed from slot
        // 1, which is what `activeCharacterCount()` and `recruitRoster()`'s "first free slot" both
        // rely on.
        for (size_t i = slot; i + 1 < pCharacters.size(); i++)
            pCharacters[i] = pCharacters[i + 1];
        pCharacters[pCharacters.size() - 1] = Character();
        enforcePlaceholderInertness(); // the freshly-default-constructed trailing slot starts alive.

        return true;
    }
    return false;
}

bool Party::activateFromInn(int rosterId) {
    if (rosterId <= 0 || !mm8Roster.isInInn(rosterId))
        return false;

    int count = activeCharacterCount();
    if (count >= static_cast<int>(pCharacters.size()))
        return false; // Active party already full - use swapWithInn() instead.

    pCharacters[count] = mm8Roster.takeFromInn(rosterId);
    armSurvivable(pCharacters[count]);
    enforcePlaceholderInertness();
    return true;
}

bool Party::swapWithInn(int benchRosterId, int activeRosterId) {
    // `activeRosterId <= 0` covers the champion (slot 0, rosterId == 0) - the original never lets the
    // champion be swapped out via the Inn.
    if (benchRosterId <= 0 || activeRosterId <= 0 || !mm8Roster.isInInn(benchRosterId))
        return false;

    for (size_t slot = 1; slot < pCharacters.size(); slot++) {
        if (pCharacters[slot].rosterId != activeRosterId)
            continue;

        Character activated = mm8Roster.takeFromInn(benchRosterId);
        mm8Roster.addToInn(pCharacters[slot]);
        pCharacters[slot] = std::move(activated);
        armSurvivable(pCharacters[slot]);
        enforcePlaceholderInertness(); // Active count is unchanged, but keep this call idiomatic.

        return true;
    }
    return false;
}

bool Party::isRosterInParty(int rosterId) const {
    if (rosterId == 0)
        return false;
    for (size_t i = 1; i < pCharacters.size(); i++) {
        if (pCharacters[i].rosterId == rosterId)
            return true;
    }
    return false;
}

void Party::enforcePlaceholderInertness() {
    if (gameType() != GAME_TYPE_MM8)
        return; // MM7 has no placeholder slots - activeCharacterCount() there is the fixed 4.

    for (size_t i = static_cast<size_t>(activeCharacterCount()); i < pCharacters.size(); i++) {
        Character &character = pCharacters[i];
        // Unconditional, not `if (!character.IsDead())`: something else may have already marked the
        // slot dead (e.g. a prior call to this same function) while leaving health/mana nonzero -
        // e.g. `createDefaultParty()`'s own trailing "heal everyone to full" loop runs between
        // `Reset()`'s call to this and its own, and never touches `conditions` at all. A guard here
        // would then skip re-zeroing exactly the case this function exists to catch.
        character.conditions.set(CONDITION_DEAD, GetPlayingTime());
        character.health = 0;
        character.mana = 0;
    }
}

void Party::setHoldingItem(const Item &item, Pointi offset) {
    assert(offset.x <= 9 && offset.y <= 9); // max item size grid offset is 9 see itemOffset in ItemGrid.cpp

    placeHeldItemInInventoryOrDrop();
    pPickedItem = item;
    mouse->SetCursorBitmapFromItemID(pPickedItem.itemId);
    mouse->pickedItemOffset = offset;
}

Item Party::takeHoldingItem() {
    Item result = pPickedItem;

    pPickedItem.Reset();
    if (mouse) { // Unit tests build a `Party` without one.
        mouse->SetCursorImage("MICON1");
        mouse->pickedItemOffset = {};
    }
    return result;
}

void Party::setActiveToFirstCanAct() {  // added to fix some nzi problems entering shops
    for (int i = 0; i < this->activeCharacterCount(); ++i) {
        if (this->pCharacters[i].CanAct()) {
            _activeCharacterIndex = i;
            return;
        }
    }

    assert(false);  // should not get here
}

//----- (0049370F) --------------------------------------------------------
void Party::switchToNextActiveCharacter() {
    // avoid switching away from char that can act
    if (hasActiveCharacter() && this->pCharacters[_activeCharacterIndex].CanAct() &&
        this->pCharacters[_activeCharacterIndex].timeToRecovery <= 0_ticks)
        return;

    if (pParty->bTurnBasedModeOn) {
        // The queue is not re-sorted until the turn ticks, so its head can be a character that just went down.
        if (pTurnEngine->turn_stage != TE_ATTACK || pTurnEngine->pQueue[0].uPackedID.type() != OBJECT_Character ||
            !pCharacters[pTurnEngine->pQueue[0].uPackedID.id()].CanAct()) {
            _activeCharacterIndex = -1;
        } else {
            _activeCharacterIndex = pTurnEngine->pQueue[0].uPackedID.id();
        }
        return;
    }

    if (std::all_of(playerAlreadyPicked.begin(), playerAlreadyPicked.begin() + activeCharacterCount(),
                     [](bool picked) { return picked; }))
        playerAlreadyPicked.fill(false);

    for (int i = 0; i < this->activeCharacterCount(); i++) {
        if (!this->pCharacters[i].CanAct() ||
            this->pCharacters[i].timeToRecovery > 0_ticks) {
            playerAlreadyPicked[i] = true;
        } else if (!playerAlreadyPicked[i]) {
            playerAlreadyPicked[i] = true;
            if (i > 0) { // TODO(_) check if this condition really should be here. it is
                // equal to the original source but still seems kind of weird
                _activeCharacterIndex = i;
                return;
            }
            break;
        }
    }

    int selectedChar = -1;
    int highestSpeed = 0;
    for (int i = 0; i < this->activeCharacterCount(); i++) {
        if (this->pCharacters[i].CanAct() && !this->pCharacters[i].timeToRecovery) {
            if (selectedChar == -1 || this->pCharacters[i]._statBonuses[ATTRIBUTE_SPEED] > highestSpeed) {
                highestSpeed = this->pCharacters[i]._statBonuses[ATTRIBUTE_SPEED];
                selectedChar = i;
            }
        }
    }
    // MM8 keeps the previous selection if nobody currently qualifies: its solo-champion start makes "the only active
    // member is recovering" a routine state, and blanking the selection crashes callers that assume hasActiveCharacter().
    if (selectedChar != -1 || gameType() != GAME_TYPE_MM8)
        _activeCharacterIndex = selectedChar;
    return;
}

bool Party::hasItem(ItemId uItemID) {
    for (Character &player : this->activeCharacters())
        if (player.inventory.find(uItemID))
            return true;
    return false;
}

//----- (00492AD5) --------------------------------------------------------
void Party::SetFood(int amount) {
    if (amount > 65535) {
        amount = 65535;
    } else if (amount < 0) {
        amount = 0;
    }

    uNumFoodRations = amount;

    // pAudioPlayer->PlaySound(SOUND_eat, 0, 0, -1, 0, 0);
}

//----- (00492B03) --------------------------------------------------------
void Party::TakeFood(int amount) {
    SetFood(GetFood() - amount);
}

//----- (00492B42) --------------------------------------------------------
void Party::GiveFood(int amount) {
    SetFood(GetFood() + amount);
}

int Party::GetFood() const {
    if (engine->config->debug.InfiniteFood.value())
        return 99999;

    return uNumFoodRations;
}

int Party::GetGold() const {
    if (engine->config->debug.InfiniteGold.value())
        return 99999;

    return uNumGold;
}

//----- (00492B70) --------------------------------------------------------
void Party::SetGold(int amount, bool silent) {
    if (amount < 0)
        amount = 0;

    uNumGold = amount;

    if (!silent)
        pAudioPlayer->playUISound(SOUND_gold01);
}

void Party::AddGold(int amount) {
    SetGold(GetGold() + amount);
}

//----- (00492BB6) --------------------------------------------------------
void Party::TakeGold(int amount, bool silent) {
    SetGold(GetGold() - amount, silent);
}

int Party::GetBankGold() const {
    return uNumGoldInBank;
}

void Party::SetBankGold(int amount) {
    if (amount < 0)
        amount = 0;

    uNumGoldInBank = amount;
}

void Party::AddBankGold(int amount) {
    SetBankGold(GetBankGold() + amount);
}

void Party::TakeBankGold(int amount) {
    SetBankGold(GetBankGold() - amount);
}

int Party::GetFine() const {
    return uFine;
}

void Party::SetFine(int amount) {
    if (amount < 0)
        amount = 0;

    uFine = amount;
}

void Party::AddFine(int amount) {
    SetFine(GetFine() + amount);
}

void Party::TakeFine(int amount) {
    SetFine(GetFine() - amount);
}

//----- (0049135E) --------------------------------------------------------
unsigned int Party::fame() {
    uint64_t total_exp = 0;
    for (Character &player : this->activeCharacters())
        total_exp += player.experience;
    return std::min(
        (unsigned int)(total_exp / 1000),
        UINT_MAX);  // min wasn't present, but could be incorrect without it
}

void Party::createDefaultParty() {
    pHireling1Name[0] = 0;
    pHireling2Name[0] = 0;
    this->hirelingScrollPosition = 0;
    pHirelings.fill(NPCData());
    pHirelingsSacrifice.fill(NPCSacrificeStatus());

    // This preset hardcodes MM7's Zoltan/Roderick/Serena/Alexis stats & skills, overwriting whatever
    // `Party::Reset()` (which runs right before this, see `PartyCreationUI_Loop`) just set up. Under MM8, skip
    // it and keep Reset()'s MM8 defaults - `ChangeClass()` there already activated the right starting
    // skills from MM8's skill-affinity table, and `SetInitialStats()` already used MM8's stat ranges.
    if (gameType() != GAME_TYPE_MM8) {
        this->pCharacters[0].name = localization->str(LSTR_NAME_ZOLTAN);
        this->pCharacters[0].uPrevFace = 17;
        this->pCharacters[0].uCurrentFace = 17;
        this->pCharacters[0].uPrevVoiceID = 17;
        this->pCharacters[0].uVoiceID = 17;
        this->pCharacters[0]._stats[ATTRIBUTE_MIGHT] = 30;
        this->pCharacters[0]._stats[ATTRIBUTE_INTELLIGENCE] = 5;
        this->pCharacters[0]._stats[ATTRIBUTE_PERSONALITY] = 5;
        this->pCharacters[0]._stats[ATTRIBUTE_ENDURANCE] = 13;
        this->pCharacters[0]._stats[ATTRIBUTE_ACCURACY] = 13;
        this->pCharacters[0]._stats[ATTRIBUTE_SPEED] = 14;
        this->pCharacters[0]._stats[ATTRIBUTE_LUCK] = 7;
        this->pCharacters[0].pActiveSkills[SKILL_LEATHER] = CombinedSkillValue::novice();
        this->pCharacters[0].pActiveSkills[SKILL_ARMSMASTER] = CombinedSkillValue::novice();
        this->pCharacters[0].pActiveSkills[SKILL_BOW] = CombinedSkillValue::novice();
        this->pCharacters[0].pActiveSkills[SKILL_SWORD] = CombinedSkillValue::novice();

        this->pCharacters[1].name = localization->str(LSTR_NAME_RODERICK);
        this->pCharacters[1].uPrevFace = 3;
        this->pCharacters[1].uCurrentFace = 3;
        this->pCharacters[1].uPrevVoiceID = 3;
        this->pCharacters[1].uVoiceID = 3;
        this->pCharacters[1]._stats[ATTRIBUTE_MIGHT] = 13;
        this->pCharacters[1]._stats[ATTRIBUTE_INTELLIGENCE] = 9;
        this->pCharacters[1]._stats[ATTRIBUTE_PERSONALITY] = 9;
        this->pCharacters[1]._stats[ATTRIBUTE_ENDURANCE] = 13;
        this->pCharacters[1]._stats[ATTRIBUTE_ACCURACY] = 13;
        this->pCharacters[1]._stats[ATTRIBUTE_SPEED] = 13;
        this->pCharacters[1]._stats[ATTRIBUTE_LUCK] = 13;
        this->pCharacters[1].pActiveSkills[SKILL_LEATHER] = CombinedSkillValue::novice();
        this->pCharacters[1].pActiveSkills[SKILL_STEALING] = CombinedSkillValue::novice();
        this->pCharacters[1].pActiveSkills[SKILL_DAGGER] = CombinedSkillValue::novice();
        this->pCharacters[1].pActiveSkills[SKILL_TRAP_DISARM] = CombinedSkillValue::novice();

        this->pCharacters[2].name = localization->str(LSTR_NAME_SERENA);
        this->pCharacters[2].uPrevFace = 14;
        this->pCharacters[2].uCurrentFace = 14;
        this->pCharacters[2].uPrevVoiceID = 14;
        this->pCharacters[2].uVoiceID = 14;
        this->pCharacters[2]._stats[ATTRIBUTE_MIGHT] = 12;
        this->pCharacters[2]._stats[ATTRIBUTE_INTELLIGENCE] = 9;
        this->pCharacters[2]._stats[ATTRIBUTE_PERSONALITY] = 20;
        this->pCharacters[2]._stats[ATTRIBUTE_ENDURANCE] = 22;
        this->pCharacters[2]._stats[ATTRIBUTE_ACCURACY] = 7;
        this->pCharacters[2]._stats[ATTRIBUTE_SPEED] = 13;
        this->pCharacters[2]._stats[ATTRIBUTE_LUCK] = 7;
        this->pCharacters[2].pActiveSkills[SKILL_ALCHEMY] = CombinedSkillValue::novice();
        this->pCharacters[2].pActiveSkills[SKILL_LEATHER] = CombinedSkillValue::novice();
        this->pCharacters[2].pActiveSkills[SKILL_BODY] = CombinedSkillValue::novice();
        this->pCharacters[2].pActiveSkills[SKILL_MACE] = CombinedSkillValue::novice();

        this->pCharacters[3].name = localization->str(LSTR_NAME_ALEXIS);
        this->pCharacters[3].uPrevFace = 10;
        this->pCharacters[3].uCurrentFace = 10;
        this->pCharacters[3].uPrevVoiceID = 10;
        this->pCharacters[3].uVoiceID = 10;
        this->pCharacters[3]._stats[ATTRIBUTE_MIGHT] = 5;
        this->pCharacters[3]._stats[ATTRIBUTE_INTELLIGENCE] = 30;
        this->pCharacters[3]._stats[ATTRIBUTE_PERSONALITY] = 9;
        this->pCharacters[3]._stats[ATTRIBUTE_ENDURANCE] = 13;
        this->pCharacters[3]._stats[ATTRIBUTE_ACCURACY] = 13;
        this->pCharacters[3]._stats[ATTRIBUTE_SPEED] = 13;
        this->pCharacters[3]._stats[ATTRIBUTE_LUCK] = 7;
        this->pCharacters[3].pActiveSkills[SKILL_LEATHER] = CombinedSkillValue::novice();
        this->pCharacters[3].pActiveSkills[SKILL_AIR] = CombinedSkillValue::novice();
        this->pCharacters[3].pActiveSkills[SKILL_FIRE] = CombinedSkillValue::novice();
        this->pCharacters[3].pActiveSkills[SKILL_STAFF] = CombinedSkillValue::novice();
    }

    for (Character &pCharacter : pCharacters) {
        if (pCharacter.classType == CLASS_KNIGHT)
            pCharacter.sResMagicBase = 10;

        pCharacter.lastOpenedSpellbookPage = MAGIC_SCHOOL_FIRE;
        for (MagicSchool page : Segment(MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST_RACIAL)) {
            if (pCharacter.pActiveSkills[skillForMagicSchool(page)]) {
                pCharacter.lastOpenedSpellbookPage = page;
                break;
            }
        }

        pCharacter.portraitTimePassed = 0_ticks;
        pCharacter.health = pCharacter.GetMaxHealth();
        pCharacter.mana = pCharacter.GetMaxMana();
    }

    // The loop above heals every raw slot to full, including MM8's unrecruited placeholders.
    enforcePlaceholderInertness();
}

//----- (004917CE) --------------------------------------------------------
void Party::Reset() {
    Zero();
    survivableHp = 0;
    survivableConditions = false;
    survivableDamage = 0;
    // Per-portrait buff animation (e.g. the level-up sparkle from PlayAwardSound_Anim) lives in the renderer, not on Character,
    // and only expires while frames are drawn.
    if (gameType() == GAME_TYPE_MM8 && engine->spell_fx_renedrer) {
        for (PlayerBuffAnim &anim : engine->spell_fx_renedrer->pCharacterBuffs)
            anim.bRender = false;
    }
    // Test-only per-character state, Party::Zero doesn't reset it.
    for (Character &character : pCharacters) {
        character._survivableHealthBonus = 0;
        character._survivableConditions = false;
        std::ranges::fill(character._blockedConditionCounts, 0);
        character._wouldHaveEnded = 0;
        character._lastWouldHaveEndedHealth = 0;
        character._hpLost = 0;
        character._burnTicks = 0;
    }

    eyeLevel = engine->config->gameplay.PartyEyeLevel.value();
    uNumGold = engine->config->gameplay.NewGameGold.value();
    uNumFoodRations = engine->config->gameplay.NewGameFood.value();

    alignment = PartyAlignment::PartyAlignment_Neutral;
    SetUserInterface(alignment);

    playing_time = gameStartingTime;
    last_regenerated = gameStartingTime;
    uCurrentHour = 9;

    bTurnBasedModeOn = false;

    _activeCharacterIndex = 0;

    if (gameType() == GAME_TYPE_MM8) {
        // Default the party to a spread of 4 of the 7 startable MM8 race-classes, so that every read
        // the char-create screen performs each frame - StatTable/skill-availability/HP-SP/class-name lookups -
        // goes through the MM8 tables. Portraits reuse MM7 face assets as placeholders.
        static constexpr std::array<Race, 4> defaultRaces = {RACE_MM8_KNIGHT, RACE_MM8_NECROMANCER, RACE_MM8_CLERIC, RACE_MM8_TROLL};
        static constexpr std::array<LstrId, 4> defaultNames = {LSTR_NAME_ZOLTAN, LSTR_NAME_RODERICK, LSTR_NAME_SERENA, LSTR_NAME_ALEXIS};
        // The original's default Knight is female, only the name is randomized each time the screen opens.
        // Character 0 is the only one shown on the single-champion char-create screen (see `UpdateMm8()`).
        // The other slots are invisible, unrecruited placeholders (see `activeCharacterCount()`).
        // Face 1 is a placeholder from the MM7 set. `GetSexByVoice(1)` reads male, so `uSex` is set directly below.
        static constexpr std::array<int, 4> defaultFaces = {1, 3, 14, 10};
        for (int i = 0; i < 4; i++) {
            pCharacters[i].ChangeClass(mm8BaseClassForRace(defaultRaces[i]));
            // `ChangeClass()` is MM7's decompiled "guild Change Class" promotion function - it
            // unconditionally grants a random 251-350 catch-up XP so a freshly-promoted character isn't below
            // the new class' promotion threshold. Here it only picks MM8's starting race-class, and a level-1
            // starting character begins at 0 experience, matching the original's default.
            pCharacters[i].experience = 0;
            pCharacters[i].uCurrentFace = defaultFaces[i];
            pCharacters[i].uPrevVoiceID = defaultFaces[i];
            pCharacters[i].uVoiceID = defaultFaces[i];
            pCharacters[i].SetInitialStats();
            pCharacters[i].uSex = (i == 0) ? SEX_FEMALE : pCharacters[i].GetSexByVoice();
            // The original randomizes character 0's name every time the screen opens.
            if (i == 0)
                pCharacters[i].RandomizeName();
            else
                pCharacters[i].name = localization->str(defaultNames[i]);

            // `ChangeClass` only auto-activates the race's SKILL_AFFINITY_PRIMARY skills (1 for Troll, 2 for the
            // others), but the char-create screen requires exactly 4 active skills before it lets a party
            // through (`PlayerCreation_Choose4Skills`), so top up with SKILL_AFFINITY_AVAILABLE ones too -
            // mirroring what the MM7 preset below does by hand.
            int activeSkillCount = 0;
            for (Skill skill : allVisibleSkills()) {
                if (pCharacters[i].pActiveSkills[skill])
                    ++activeSkillCount;
            }
            int extraSkillsToActivate = 4 - activeSkillCount;
            // The original's default Knight starts with Bow and Repair Item active. The generic scan below
            // fills the rest, and all of the other 3 invisible characters' skills.
            if (i == 0) {
                for (Skill skill : {SKILL_BOW, SKILL_REPAIR}) {
                    if (extraSkillsToActivate == 0)
                        break;
                    if (!pCharacters[i].pActiveSkills[skill] && mm8StartingSkillAffinity(defaultRaces[i], skill) == SKILL_AFFINITY_AVAILABLE) {
                        pCharacters[i].pActiveSkills[skill] = CombinedSkillValue::novice();
                        --extraSkillsToActivate;
                    }
                }
            }
            for (Skill skill : allVisibleSkills()) {
                if (extraSkillsToActivate == 0)
                    break;
                if (mm8StartingSkillAffinity(defaultRaces[i], skill) == SKILL_AFFINITY_AVAILABLE) {
                    pCharacters[i].pActiveSkills[skill] = CombinedSkillValue::novice();
                    --extraSkillsToActivate;
                }
            }
        }

        // The original's default Knight: Might 18, Intellect 9, Personality 9, Endurance 15, Accuracy 15, Speed 15,
        // Luck 11. A Knight's base is 11 for every attribute, see `mm8StartingStats`.
        pCharacters[0]._stats[ATTRIBUTE_MIGHT] = 18;
        pCharacters[0]._stats[ATTRIBUTE_INTELLIGENCE] = 9;
        pCharacters[0]._stats[ATTRIBUTE_PERSONALITY] = 9;
        pCharacters[0]._stats[ATTRIBUTE_ENDURANCE] = 15;
        pCharacters[0]._stats[ATTRIBUTE_ACCURACY] = 15;
        pCharacters[0]._stats[ATTRIBUTE_SPEED] = 15;
        pCharacters[0]._stats[ATTRIBUTE_LUCK] = 11;

        // The char-create screen also requires all 50 starting attribute points (shared across all 4 party
        // slots, see `CharacterCreation_GetUnspentAttributePointCount`) to be spent before it lets a party
        // through. Character 0 already has its exact spread set above, so only spend the remainder via
        // characters 1-3 (same `IncreaseAttribute` a player would click) - the MM7 preset below achieves the
        // same end (0 unspent points) by hardcoding pre-spent stat values instead.
        for (int pass = 0; pass < 200 && CharacterCreation_GetUnspentAttributePointCount() > 0; pass++) {
            pCharacters[1 + pass % 3].IncreaseAttribute(allStatAttributes()[(pass / 3) % 7]);
        }
    } else {
        pCharacters[0].ChangeClass(CLASS_KNIGHT);
        pCharacters[0].uCurrentFace = 17;
        pCharacters[0].uPrevVoiceID = 17;
        pCharacters[0].uVoiceID = 17;
        pCharacters[0].SetInitialStats();
        pCharacters[0].uSex = pCharacters[0].GetSexByVoice();
        pCharacters[0].name = localization->str(LSTR_NAME_ZOLTAN);

        pCharacters[1].ChangeClass(CLASS_THIEF);
        pCharacters[1].uCurrentFace = 3;
        pCharacters[1].uPrevVoiceID = 3;
        pCharacters[1].uVoiceID = 3;
        pCharacters[1].SetInitialStats();
        pCharacters[1].uSex = pCharacters[1].GetSexByVoice();
        pCharacters[1].name = localization->str(LSTR_NAME_RODERICK);

        pCharacters[2].ChangeClass(CLASS_CLERIC);
        pCharacters[2].uCurrentFace = 14;
        pCharacters[2].uPrevVoiceID = 14;
        pCharacters[2].uVoiceID = 14;
        pCharacters[2].SetInitialStats();
        pCharacters[2].uSex = pCharacters[3].GetSexByVoice();
        pCharacters[2].name = localization->str(LSTR_NAME_SERENA);

        pCharacters[3].ChangeClass(CLASS_SORCERER);
        pCharacters[3].uCurrentFace = 10;
        pCharacters[3].uPrevVoiceID = 10;
        pCharacters[3].uVoiceID = 10;
        pCharacters[3].SetInitialStats();
        pCharacters[3].uSex = pCharacters[3].GetSexByVoice();
        pCharacters[3].name = localization->str(LSTR_NAME_ALEXIS);
    }

    for (Character &player : this->activeCharacters()) {
        player.timeToRecovery = 0_ticks;
        player.conditions.resetAll();

        for (SpellBuff &buff : player.pCharacterBuffs)
            buff.Reset();

        player.portrait = PORTRAIT_NORMAL;
        player.portraitTimePassed = 0_ticks;
        player.portraitTimeLength = Duration::randomRealtimeSeconds(vrng, 1, 3);
    }

    for (SpellBuff &buff : this->pPartyBuffs)
        buff.Reset();

    current_character_screen_window = WINDOW_CHARACTER_STATS;  // default character ui - stats
    uFlags = 0;
    _autonoteBits.reset();

    _questBits.reset();
    if (gameType() != GAME_TYPE_MM8) {
        // MM8 has no Emerald Isle - these are MM6/7-only starting-item-active flags. Their bit
        // numbers (1-6) collide with MM8's own quest-bit numbering (e.g. bit 6 gates out01.evt's
        // Dagger Wound pirate raid recurrence), so they are not set for MM8.
        _questBits.set(QBIT_EMERALD_ISLAND_RED_POTION_ACTIVE);
        _questBits.set(QBIT_EMERALD_ISLAND_SEASHELL_ACTIVE);
        _questBits.set(QBIT_EMERALD_ISLAND_LONGBOW_ACTIVE);
        _questBits.set(QBIT_EMERALD_ISLAND_FLOOR_TILE_ACTIVE);
        _questBits.set(QBIT_EMERALD_ISLAND_LUTE_ACTIVE);
        _questBits.set(QBIT_EMERALD_ISLAND_HAT_ACTIVE);
    }

    isArtifactGenerated.fill(false);

    PartyTimes.shopBanTimes.fill(Time());

    pPickedItem.itemId = ITEM_NULL;

    // The MM8 branch above (like MM7's) populates every pCharacters slot with
    // race/class/stat data (only slot 0 is ever shown at char-create) - mark the ones that aren't
    // the champion inert now, so they can't be mistaken for real party members until recruited.
    enforcePlaceholderInertness();
}

void Party::yell() {
    if (pParty->pPartyBuffs[PARTY_BUFF_INVISIBILITY].Active())
        pParty->pPartyBuffs[PARTY_BUFF_INVISIBILITY].Reset();

    if (!pParty->bTurnBasedModeOn) {
        for (int i = 0; i < pActors.size(); i++) {
            Actor &actor = pActors[i];
            if (actor.CanAct() &&
                actor.monsterInfo.hostilityType != HOSTILITY_LONG &&
                actor.monsterInfo.movementType != MONSTER_MOVEMENT_TYPE_STATIONARY) {
                if ((actor.pos - pParty->pos).length() < 512)
                    Actor::AI_Flee(i, Pid::character(0), 0_ticks, 0);
            }
        }
    }
}

//----- (00491BF9) --------------------------------------------------------
void Party::ResetPosMiscAndSpellBuffs() {
    this->pos = Vec3f();
    this->velocity = Vec3f();
    this->uFallStartZ = 0;
    this->_viewYaw = 0;
    this->_viewPitch = 0;
    this->radius = 37;
    this->_yawGranularity = 25;
    this->walkSpeed = engine->config->gameplay.PartyWalkSpeed.value();
    this->_yawRotationSpeed = 90;
    this->jump_strength = 5;
    this->_6FC_water_lava_timer = Time();

    for (Character &player : this->activeCharacters())
        for (SpellBuff &buff : player.pCharacterBuffs)
            buff.Reset();
    for (SpellBuff &buff : this->pPartyBuffs)
        buff.Reset();
}

void Party::resetCharacterEmotions() {
    for (Character &player : this->activeCharacters()) {
        Condition condition = player.GetMajorConditionIdx();
        if (condition == CONDITION_GOOD || condition == CONDITION_ZOMBIE) {
            player.portraitTimeLength = 32_ticks;
            player.portrait = PORTRAIT_NORMAL;
        } else {
            player.portraitTimeLength = 0_ticks;
            player.portraitTimePassed = 0_ticks;
            player.portrait = portraitForCondition(condition);
        }
    }
}

void Party::updateCharactersAndHirelingsEmotions() {
    if (pParty->cNonHireFollowers < 0)
        pParty->CountHirelings();

    for (Character &player : this->activeCharacters()) {
        player.portraitTimePassed += animTimer->dt();

        Condition condition = player.GetMajorConditionIdx();
        if (condition == CONDITION_GOOD || condition == CONDITION_ZOMBIE) {
            if (player.portrait == PORTRAIT_TALK)
                player.talkAnimation.update(animTimer->dt());

            if (player.portraitTimePassed < player.portraitTimeLength)
                continue;

            player.portraitTimePassed = 0_ticks;
            if (player.portrait != PORTRAIT_NORMAL || vrng->random(5)) {
                player.portrait = PORTRAIT_NORMAL;
                player.portraitTimeLength = Duration::randomRealtimeMilliseconds(vrng, 250, 2250);
            } else {
                int randomVal = vrng->random(100);
                if (randomVal < 25) {
                    player.portrait = PORTRAIT_BLINK;
                } else if (randomVal < 31) {
                    player.portrait = PORTRAIT_WINK;
                } else if (randomVal < 37) {
                    player.portrait = PORTRAIT_MOUTH_OPEN_RANDOM;
                } else if (randomVal < 43) {
                    player.portrait = PORTRAIT_PURSE_LIPS_RANDOM;
                } else if (randomVal < 46) {
                    player.portrait = PORTRAIT_LOOK_UP;
                } else if (randomVal < 52) {
                    player.portrait = PORTRAIT_LOOK_RIGHT;
                } else if (randomVal < 58) {
                    player.portrait = PORTRAIT_LOOK_LEFT;
                } else if (randomVal < 64) {
                    player.portrait = PORTRAIT_LOOK_DOWN;
                } else if (randomVal < 70) {
                    player.portrait = PORTRAIT_54;
                } else if (randomVal < 76) {
                    player.portrait = PORTRAIT_55;
                } else if (randomVal < 82) {
                    player.portrait = PORTRAIT_56;
                } else if (randomVal < 88) {
                    player.portrait = PORTRAIT_57;
                } else if (randomVal < 94) {
                    player.portrait = PORTRAIT_PURSE_LIPS_1;
                } else {
                    player.portrait = PORTRAIT_PURSE_LIPS_2;
                }
            }

            // TODO(captainurist): We overwrite the random timing from the PORTRAIT_NORMAL branch here.
            //                     Doesn't seem intentional!
            Duration timeLength = pPortraitFrameTable->animationDuration(player.portrait);
            if (timeLength)
                player.portraitTimeLength = timeLength;
        } else if (player.portrait != PORTRAIT_DMGRECVD_MINOR &&
                   player.portrait != PORTRAIT_DMGRECVD_MODERATE &&
                   player.portrait != PORTRAIT_DMGRECVD_MAJOR ||
                   player.portraitTimePassed >= player.portraitTimeLength) {
            player.portraitTimeLength = 0_ticks;
            player.portraitTimePassed = 0_ticks;
            player.portrait = portraitForCondition(condition);
        }
    }

    for (int i = 0; i < 2; ++i) {
        if (!pHirelingsSacrifice[i].inProgress)
            continue;

        pHirelingsSacrifice[i].elapsedTime += animTimer->dt();
        if (pHirelingsSacrifice[i].elapsedTime >= pHirelingsSacrifice[i].endTime) {
            pHirelings[i] = NPCData();
            pHirelingsSacrifice[i] = NPCSacrificeStatus();
            pParty->hirelingScrollPosition = 0;
            pParty->CountHirelings();
        }
    }
}

void Party::restAndHeal() {
    Character *pPlayer;
    bool have_vessels_soul;

    for (SpellBuff &buff : pParty->pPartyBuffs)
        buff.Reset();

    for (int pPlayerID = 0; pPlayerID < this->activeCharacterCount(); ++pPlayerID) {
        pPlayer = &pParty->pCharacters[pPlayerID];
        for (SpellBuff &buff : pPlayer->pCharacterBuffs)
            buff.Reset();

        pPlayer->resetTempBonuses();
        if (pPlayer->conditions.hasAny({CONDITION_DEAD, CONDITION_PETRIFIED, CONDITION_ERADICATED}))
            continue;

        pPlayer->conditions.reset(CONDITION_UNCONSCIOUS);
        pPlayer->conditions.reset(CONDITION_DRUNK);
        pPlayer->conditions.reset(CONDITION_FEAR);
        pPlayer->conditions.reset(CONDITION_SLEEP);
        pPlayer->conditions.reset(CONDITION_WEAK);

        pPlayer->timeToRecovery = 0_ticks;
        pPlayer->health = pPlayer->GetMaxHealth();
        pPlayer->mana = pPlayer->GetMaxMana();
        if (pPlayer->classType == CLASS_LICH) {
            have_vessels_soul = false;
            for (InventoryEntry jar : pPlayer->inventory.entries(ITEM_QUEST_LICH_JAR_FULL))
                if (jar->lichJarCharacterIndex == pPlayerID)
                    have_vessels_soul = true;
            if (!have_vessels_soul) {
                pPlayer->health = pPlayer->GetMaxHealth() / 2;
                pPlayer->mana = pPlayer->GetMaxMana() / 2;
            }
        }

        if (pPlayer->conditions.has(CONDITION_ZOMBIE)) {
            pPlayer->mana = 0;
            pPlayer->health /= 2;
        } else if (pPlayer->conditions.hasAny({CONDITION_POISON_SEVERE, CONDITION_DISEASE_SEVERE})) {
            pPlayer->health /= 4;
            pPlayer->mana /= 4;
        } else if (pPlayer->conditions.hasAny({CONDITION_POISON_MEDIUM, CONDITION_DISEASE_MEDIUM})) {
            pPlayer->health /= 3;
            pPlayer->mana /= 3;
        } else if (pPlayer->conditions.hasAny({CONDITION_POISON_WEAK, CONDITION_DISEASE_WEAK})) {
            pPlayer->health /= 2;
            pPlayer->mana /= 2;
        }
        if (pPlayer->conditions.has(CONDITION_INSANE))
            pPlayer->mana = 0;
        updateCharactersAndHirelingsEmotions();
    }
    pParty->days_played_without_rest = 0;
}

void Rest(Duration restTime) {
    if (restTime > Duration::fromHours(4))
        Actor::InitializeActors();

    _494035_timed_effects__water_walking_damage__etc(restTime);
}

void restAndHeal(Duration restTime) {
    pParty->GetPlayingTime() += restTime;

    pParty->pHirelings[0].hasUsedAbility = false;
    pParty->pHirelings[1].hasUsedAbility = false;

    CivilTime time = pParty->GetPlayingTime().toCivilTime();

    pParty->uCurrentTimeSecond = time.second;
    pParty->uCurrentMinute = time.minute;
    pParty->uCurrentHour = time.hour;
    pParty->uCurrentMonthWeek = time.week - 1;
    pParty->uCurrentDayOfMonth = time.day - 1;
    pParty->uCurrentMonth = time.month - 1;
    pParty->uCurrentYear = time.year;
    pParty->restAndHeal();

    for (Character &player : pParty->activeCharacters()) {
        player.timeToRecovery = 0_ticks;
        player.uNumDivineInterventionCastsThisDay = 0;
        player.uNumArmageddonCasts = 0;
        player.uNumFireSpikeCasts = 0;
    }

    pParty->updateCharactersAndHirelingsEmotions();
}
void Party::restOneFrame() {
    // Before each frame party rested for 6 minutes but that caused resting to be too fast on high FPS.
    // Game time is 30x real time, so given the calculation below we're resting ~6 game hours per realtime second.
    Duration restTick = gameTimer->dt() * 12 * 64;

    if (remainingRestTime < restTick)
        restTick = remainingRestTime;

    if (restTick) {
        Rest(restTick);
        remainingRestTime -= restTick;
        assert(remainingRestTime >= 0_ticks);
        OutdoorLocation::LoadActualSkyFrame();
    }

    if (!remainingRestTime) {
        if (currentRestType == REST_HEAL) {
            // Close rest screen when healing is done.
            // Resting type is reset on Escape processing
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 0, 0);
        } else if (currentRestType == REST_WAIT) {
            // Reset resting type after waiting is done.
            currentRestType = REST_NONE;
        }
    }
}

bool TestPartyQuestBit(QuestBit bit) {
    return pParty->_questBits[bit];
}

//----- (0047752B) --------------------------------------------------------
int Party::GetPartyReputation() {
    LocationInfo *ddm_dlv = &currentLocationInfo();

    int npcRep = 0;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_PIRATE)) npcRep += 5;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_BURGLAR)) npcRep += 5;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_GYPSY)) npcRep += 5;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_DUPER)) npcRep += 5;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_FALLEN_WIZARD)) npcRep += 5;
    return npcRep + ddm_dlv->reputation;
}

//----- (004269A2) --------------------------------------------------------
void Party::GivePartyExp(int pEXPNum) {
    if (pEXPNum > 0) {
        // Count active characters
        int pActivePlayerCount = 0;
        for (Character &player : this->activeCharacters())
            if (player.conditions.hasNone({CONDITION_UNCONSCIOUS, CONDITION_DEAD, CONDITION_PETRIFIED, CONDITION_ERADICATED}))
                pActivePlayerCount++;
        // Split gained xp between active characters
        if (pActivePlayerCount) {
            int perCharXP = pEXPNum / pActivePlayerCount;
            for (Character &player : this->activeCharacters()) {
                if (player.conditions.hasNone({CONDITION_UNCONSCIOUS, CONDITION_DEAD, CONDITION_PETRIFIED, CONDITION_ERADICATED})) {
                    int playermodexp = perCharXP + perCharXP * player.learningPercent() / 100;
                    player.setXP(player.experience + playermodexp);
                }
            }
        }
    }
}

void Party::partyFindsGold(int amount, GoldReceivePolicy policy) {
    int hirelingSalaries = 0;
    unsigned int goldToGain = amount;

    std::string status;
    if (policy == GOLD_RECEIVE_NOSHARE_SILENT) {
    } else if (policy == GOLD_RECEIVE_NOSHARE_MSG) {
        status = localization->format(LSTR_YOU_FOUND_LU_GOLD, amount);
    } else {
        FlatHirelings buf;
        buf.Prepare();

        for (int i = 0; i < buf.Size(); i++) {
            NpcProfession prof = buf.Get(i)->profession;
            if (prof != NPC_PROFESSION_NONE)
                hirelingSalaries += pNPCStats->pProfessions[prof].uHirePrice;
        }
        if (CheckHiredNPCSpeciality(NPC_PROFESSION_FACTOR))
            goldToGain += (signed int)(10 * goldToGain) / 100;
        if (CheckHiredNPCSpeciality(NPC_PROFESSION_BANKER))
            goldToGain += (signed int)(20 * goldToGain) / 100;
        if (CheckHiredNPCSpeciality(NPC_PROFESSION_PIRATE))
            goldToGain += (signed int)(10 * goldToGain) / 100;
        if (hirelingSalaries) {
            hirelingSalaries = (signed int)(goldToGain * hirelingSalaries / 100) / 100;
            if (hirelingSalaries < 1)
                hirelingSalaries = 1;
            status = localization->format(LSTR_YOU_FOUND_LU_GOLD_FOLLOWERS_TAKE_LU, goldToGain, hirelingSalaries);
        } else {
            status = localization->format(LSTR_YOU_FOUND_LU_GOLD, amount);
        }
    }
    AddGold(goldToGain - hirelingSalaries);
    if (status.length() > 0)
        engine->_statusBar->setEvent(status);
}

void Party::dropHeldItem() {
    if (pPickedItem.itemId == ITEM_NULL)
        return;

    SpriteObject sprite;
    sprite.spriteId = pItemTable->items[pPickedItem.itemId].spriteId;
    sprite.uObjectDescID = pObjectTable->ObjectIDByItemID(sprite.spriteId);
    sprite.spell_caster_pid = Pid(OBJECT_Character, 0);
    sprite.vPosition = pos + Vec3f(0, 0, eyeLevel);
    sprite.uFacing = 0;
    sprite.uAttributes = SPRITE_DROPPED_BY_PLAYER;
    sprite.uSectorID = pBLVRenderParams->uPartyEyeSectorID;
    sprite.timeSinceCreated = 0_ticks;
    sprite.containing_item = pPickedItem;
    sprite.Create(_viewYaw, 184, 200, 0);

    pParty->takeHoldingItem();
}

void Party::placeHeldItemInInventoryOrDrop() {
    // no picked item
    if (pPickedItem.itemId == ITEM_NULL)
        return;

    if (addItemToParty(&pPickedItem, true)) {
        pParty->takeHoldingItem();
    } else {
        dropHeldItem();
    }
}

bool Party::addItemToParty(Item *pItem, bool isSilent) {
    if (!pItemTable->items[pItem->itemId].identifyAndRepairDifficulty)
        pItem->SetIdentified();

    if (!pItemTable->items[pItem->itemId].iconName.empty()) {
        int playerId = hasActiveCharacter() ? pParty->_activeCharacterIndex : 0;
        for (int i = 0; i < activeCharacterCount(); i++, playerId++) {
            if (playerId >= activeCharacterCount())
                playerId = 0;
            if (pCharacters[playerId].inventory.tryAdd(*pItem)) {
                pItem->Reset();
                if (!isSilent) {
                    pAudioPlayer->playUISound(SOUND_gold01);
                    pCharacters[playerId].playReaction(SPEECH_FOUND_ITEM);
                }

                return true;
            }
        }
    } else {
        MM_WARNING("Invalid picture_name detected ::addItem()");
    }
    return false;
}

int Party::getRandomActiveCharacterId(RandomEngine *rng) const {
    std::vector<int> activeCharacters = {};
    for (int i = 0; i < activeCharacterCount(); i++)
        if (pCharacters[i].CanAct())
            activeCharacters.push_back(i);
    if (!activeCharacters.empty())
        return activeCharacters[rng->random(activeCharacters.size())];
    return -1;
}

bool Party::isPartyEvil() { return _questBits[QBIT_DARK_PATH]; }

bool Party::isPartyGood() { return _questBits[QBIT_LIGHT_PATH]; }

size_t Party::immolationAffectedActors(int *affected, size_t affectedArrSize, size_t effectRange) {
    int affectedCount = 0;

    for (size_t i = 0; i < pActors.size(); ++i) {
        int x = pActors[i].pos.x - this->pos.x;
        int y = pActors[i].pos.y - this->pos.y;
        int z = pActors[i].pos.z - this->pos.z;
        if (gameplayLength(Vec3i(x, y, z)) <= effectRange) {
            if (pActors[i].aiState != Dead && pActors[i].aiState != Dying &&
                pActors[i].aiState != Removed &&
                pActors[i].aiState != Disabled &&
                pActors[i].aiState != Materializing) {
                affected[affectedCount] = i;

                affectedCount++;
                if (affectedCount >= affectedArrSize)
                    break;
            }
        }
    }

    return affectedCount;
}

int getTravelTime() {
    signed int new_travel_time;

    new_travel_time = uDefaultTravelTime_ByFoot;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_GUIDE)) --new_travel_time;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_TRACKER)) new_travel_time -= 2;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_PATHFINDER)) new_travel_time -= 3;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_EXPLORER)) --new_travel_time;
    if (new_travel_time < 1) new_travel_time = 1;
    return new_travel_time;
}
// 6BD07C: using guessed type int uDefaultTravelTime_ByFoot;

//----- (004760D5) --------------------------------------------------------
PartyAction ActionQueue::Next() {
    if (!uNumActions) return PARTY_INVALID;

    PartyAction result = pActions[0];
    for (unsigned int i = 0; i < uNumActions - 1; ++i)
        pActions[i] = pActions[i + 1];
    --uNumActions;

    return result;
}

void Party::giveFallDamage(int distance) {
    for (Character &player : pParty->activeCharacters()) {  // receive falling damage
        if (!player.wearsEnchantedItem(ITEM_ENCHANTMENT_OF_FEATHER_FALLING) &&
            !player.wearsItem(ITEM_ARTIFACT_HERMES_SANDALS)) {
            player.receiveDamage((int)((distance) * (uint64_t)(player.GetMaxHealth() / 10)) / 256, DAMAGE_PHYSICAL);
            Duration bonus = Duration::fromTicks(20 - player.GetParameterBonus(player.GetActualEndurance()));
            player.SetRecoveryTime(bonus * debug_non_combat_recovery_mul * flt_debugrecmod3);
        }
    }
}
