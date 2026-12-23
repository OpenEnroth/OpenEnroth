#include <fmt/format.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <queue>
#include <ranges>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <thread>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>
#include <cctype>
#include <magic_enum.hpp>

#include "Engine/Evt/EvtVariables.h"
#include "Engine/Graphics/Camera.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Interaction.h"
#include "GUI/UI/UIStatusBar.h"
#include "Engine/Timer.h"
#include "Engine/Graphics/Weather.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Tables/RosterTable.h"
#include "Utility/Exception.h"

#include "GUI/UI/Houses/Shops.h"
#include "GUI/UI/Houses/Tavern.h"
#include "GUI/UI/Houses/Temple.h"
#include "GUI/UI/Houses/Training.h"
#include "GUI/UI/UISpell.h"
#include "ScenarioReplayDev.h"
#include "ArcomageHarness.h"


// The dev harness verbs the MM8 player refuses: the fixture-making verbs and the harness-only ops.
// The shared verbs are in test/Bin/GameTest/ReplayCore/ScenarioReplayVerbs.cpp, the only copy of them.
namespace mm8replay {

bool execEncounterEnemy(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    auto it = step.fields.find("monster");
    std::string monsterName = it != step.fields.end() ? it->second : "";

    MonsterId monsterId = pMonsterTable->GetMonsterIDByName(monsterName);
    if (monsterId == MONSTER_INVALID) {
        *gapReason = fmt::format("encounter-enemy monster '{}' doesn't resolve to a known MonsterId.", monsterName);
        return false;
    }

    // Same recipe as GAME_TEST(MM8, Combat): face +X and spawn along that axis so KEY_A's
    // frustum-culled closest-actor pick reliably finds this monster and stays in melee range.
    neutralizeAmbientHostiles();
    pParty->_viewYaw = 0;
    Actor *monster = game.spawnMonster(pParty->pos + Vec3f(200, 0, 0), monsterId);
    monster->moveSpeed = 1;
    monster->monsterInfo.ac = 0;
    monster->monsterInfo.goldDiceRolls = 0;  // no loot or XP from a test spawn
    monster->monsterInfo.treasureType = RANDOM_ITEM_ANY;
    monster->monsterInfo.exp = 0;
    game.tick(2);

    ctx.combatEnemy = monster;
    return true;
}

bool execUseDoor(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("to");
    std::string destName = it != step.fields.end() ? it->second : "";
    return teleportThroughDoor(game, destName, gapReason);
}

// STEWARD 2026-09-09: optional x/y/z - a FIXTURE-making verb (already banned in play mode) that lands the
// party at a point inside the map, the same way `EngineController::teleportTo` lets a GAME_TEST do. Needed
// to make a save inside the temple's button room so the four-button puzzle can be measured on its own,
// without the winding-stair walk in front of it (which the walker cannot currently descend, run 28).
bool execTeleportMap(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("to");
    std::string destName = it != step.fields.end() ? it->second : "";
    Vec3f pos(0, 0, 0);
    auto xi = step.fields.find("x"), yi = step.fields.find("y"), zi = step.fields.find("z");
    if (xi != step.fields.end() && yi != step.fields.end())
        pos = Vec3f(parseDouble(xi->second.c_str()), parseDouble(yi->second.c_str()),
                    zi != step.fields.end() ? parseDouble(zi->second.c_str()) : 0.0f);
    return teleportToMapByNameAt(game, destName, pos, gapReason);
}

// (epic depth item 3, "no-raid-clear-mechanism" verb gap): a kill-quest's real
// turn-in dialogue branch is gated on a QBit that MM8's own data sets ONLY via a per-map recurring
// `OnTimer` chain re-checking `IsActorKilled(MONSTERID, id, 0)` against that map's own PRE-PLACED
// raid actors (e.g. out02.evt event132 for Ravenshore's dire wolves, out03.evt event131 for
// Alvar's ogres - see project notes for the full real event-script dump). This
// verb kills every LIVE actor on the CURRENT map whose real `pMonsterStats` name (the "<Species>
// A/B/C" tiered-variant convention every MM8 raid roster uses) starts with the given `species`,
// through the exact same `Actor::Die` death path a melee killing blow calls
// (`Actor::DamageMonsterFromParty`) - the SAME primitive `GAME_TEST(MM8,
// RecurringTimerSpawnFiresOnSchedule)` already proved reaches the identical
// `IsActorKilled` gate for real. Never erases an actor from `pActors` and never writes a QBit
// directly - a scenario's own (already fork-only, ) `advance-time` steps drive the
// OnTimer chain's own re-checks forward afterwards; this verb's only job is the kill itself.
bool execRaidClear(const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("species");
    std::string species = it != step.fields.end() ? it->second : "";
    if (species.empty()) {
        *gapReason = "raid-clear step has no 'species' field.";
        return false;
    }

    int totalMatched = 0;
    for (size_t i = 0; i < pActors.size(); i++) {
        Actor &actor = pActors[i];
        if (actor.monsterId == MONSTER_INVALID)
            continue;
        if (!ascii::noCaseStartsWith(pMonsterStats->infos[actor.monsterId].internalName, species))
            continue;
        totalMatched++;
        if (!actor.IsNotAlive())
            Actor::Die(static_cast<unsigned int>(i));
    }

    if (totalMatched == 0) {
        // Red control: a species genuinely absent from the current map's own roster is an honest
        // replay GAP, never a silent no-op success (the ticket's own AC) - this is "not present",
        // not "already cleared" (an actor that matched but was already dead still counts toward
        // totalMatched, so a re-run of this verb on an already-cleared map stays a real success).
        *gapReason = fmt::format("raid-clear: no actor of species '{}' found on the current map.", species);
        return false;
    }
    return true;
}

// substitutes a direct `Chest::open`/`Chest::GrabItem` call for the literal 3D click a
// player would make (same "fork substitutes a direct call for the literal 3D action" idiom
// `teleportThroughDoor` already uses) - `Chest::open`'s own trap-explosion radius check
// (`SpriteObject::explosionTraps`) is real distance from `pParty->pos` to the chest's own
// on-level position, not a fixed hitbox, so this repositions the party there first (the same
// "must be standing at the chest" precondition a real click implies) via the existing
// `EngineController::teleportTo` same-map path, rather than leaving the party wherever a prior
// `teleport-map` step left it.
bool execOpenChest(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    auto it = step.fields.find("chest_id");
    if (it == step.fields.end()) {
        *gapReason = "open-chest step has no chest_id.";
        return false;
    }
    int chestId = parseInt(it->second.c_str());
    if (chestId < 0 || static_cast<size_t>(chestId) >= vChests.size()) {
        *gapReason = fmt::format("open-chest chest_id {} is out of range (vChests has {} slots).", chestId, vChests.size());
        return false;
    }
    std::optional<Vec3f> chestPosition = placedChestPosition(chestId);
    if (!chestPosition) {
        *gapReason = fmt::format("open-chest: chest {} has no resolved on-level position (not a real placed chest on this map).", chestId);
        return false;
    }

    game.teleportTo(engine->_currentLoadedMapId, *chestPosition, 0);

    int invCountBefore = static_cast<int>(std::ranges::distance(pParty->activeCharacter().inventory.entries()));
    int goldBefore = pParty->GetGold();
    ctx.lastChestOpened = Chest::open(chestId, Pid());
    if (ctx.lastChestOpened) {
        Chest::GrabItem(true);  // same "take all" the real spacebar hotkey drives (Chest::GrabItem, Game.cpp).
        // `Chest::open` leaves `pGUIWindow_CurrentChest`/`current_screen_type == SCREEN_CHEST`
        // open (same as a real player would see the chest panel on screen) - close it the same
        // way a real Escape keypress does (Game.cpp's `UIMSG_Escape` handler's own `SCREEN_CHEST`
        // case) rather than leaving a dangling modal window for whatever step runs next.
        pGUIWindow_CurrentChest = nullptr;
        current_screen_type = SCREEN_GAME;
        gameTimer->setPaused(false);
    }

    int invCountAfter = static_cast<int>(std::ranges::distance(pParty->activeCharacter().inventory.entries()));
    int goldAfter = pParty->GetGold();
    ctx.lastChestLooted = invCountAfter > invCountBefore || goldAfter > goldBefore;

    game.tick(2);
    // 2026-09-04: this used to `return true` unconditionally, so a chest that refused to
    // open reported SUCCESS - a long scenario could run green having done nothing at all, and
    // only the `chest_opened: false` fact at a checkpoint told the truth. A step that did not
    // happen is a GAP.
    if (!ctx.lastChestOpened) {
        *gapReason = fmt::format("open-chest: Chest::open({}) refused - the chest did not open.", chestId);
        return false;
    }
    return true;
}

bool execTriggerDoor(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    auto it = step.fields.find("door_id");
    if (it == step.fields.end()) {
        *gapReason = "trigger-door step has no door_id.";
        return false;
    }
    int doorId = parseInt(it->second.c_str());

    BLVDoor *door = nullptr;
    for (BLVDoor &candidate : pIndoor->doors) {
        if (candidate.doorId == doorId && candidate.numVertices != 0) {
            door = &candidate;
            break;
        }
    }
    if (!door) {
        *gapReason = fmt::format("trigger-door: door {} doesn't resolve to a real door on the current map.", doorId);
        return false;
    }

    DoorState before = door->state;
    switchDoorAnimation(door->doorId, DOOR_ACTION_TRIGGER);
    ctx.lastDoorTriggered = door->state != before && (door->state == DOOR_OPENING || door->state == DOOR_CLOSING);

    game.tick(2);
    return true;
}

// (quest rung): sets a single `pParty->_questBits` entry directly, mid-scenario - same
// shortcut idiom as the `setup:` ops below (`grant_xp` etc.), but as a `steps:` verb rather than
// a `setup:` op, because it has to run BETWEEN two dialogue steps (see
// scenarios/quest/rohtnax-find-isthric.yaml's header comment): the quest's own accept branch is
// itself gated on this bit being unset (`If(QBits[138]) -> <reward branch>`), so setting it
// before the first step - the only time a `setup:` op ever runs - would skip the accept branch
// entirely instead of unlocking the later turn-in branch.
bool execSetQbit(const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("value");
    if (it == step.fields.end()) {
        *gapReason = "set-qbit step is missing a 'value' field.";
        return false;
    }
    // `clear: true` clears the bit instead - a lineage fiat (F4-B needs QBits[21] clear and [22] set, the
    // other side of the Hunters/Dragons fork from the only chain save that exists).
    bool clear = step.fields.contains("clear") && step.fields.at("clear") == "true";
    pParty->_questBits[static_cast<QuestBit>(parseInt(it->second.c_str()))] = !clear;
    return true;
}

// follow-up (founder's call, 2026-09-12): a `setup:`/`engine_precondition` shortcut for
// "this party belongs in this region".
//
// The corpus start-save recipe (`make_start_save.py`) always plays the shortest route to the quest
// GIVER'S door from a fresh game, so every card starts with a level-1 party. That is fine for a
// quest whose route stays in the starting region and impossible for one whose route does not:
// project data's own route is 33615 units across Shadowspire, a late region, and the
// vampire pack ~15500 units out kills a 154-hp party every time. No routing fix reaches
// that; the party is simply not one that belongs there.
//
// Deliberately NOT `debug.NoDamage`: an invulnerable party stops registering the very mechanics a
// replay exists to exercise - the health floor never trips, a fight never breaks off, a hazard
// never shows up in the facts. Founder's word: "я не хочу, чтобы они были неуязвимы, потому что
// тогда многие вещи не замечаются. Но если у них будет много здоровья, мы сможем и мониторить
// здоровье, и вся механика игры будет работать правильно."
//
// So this moves the engine's OWN dial: `Character::uLevel`, which is what `GetActualLevel()` reads
// and what `GetMaxHealth()` multiplies by the class's own hp-per-level. Everything downstream stays
// the real engine: damage lands, `GetHealth()` falls, the party-hp floor still trips at 25%, a
// character still drops at 0. `uFullHealthBonus` - the other additive term in `GetMaxHealth()` -
// is a `char` (+127 max) and is part of the save format, so it is not the lever.
//
// The step reports the max health it actually produced rather than promising a number: hp per level
// is per-class (`healthPerLevelForClass`), so the same level gives a Cleric and a Necromancer
// different totals, and a card that wants a floor should assert the reported value.
bool execSetPartyLevel(const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("value");
    if (it == step.fields.end()) {
        *gapReason = "set-party-level step is missing a 'value' field.";
        return false;
    }
    int level = parseInt(it->second.c_str());
    // `uLevel` is a `uint16_t`; a level of zero or below is not a party at all.
    if (level < 1 || level > 65535) {
        *gapReason = fmt::format("set-party-level value '{}' is out of range - give a level between 1 and 65535.", it->second);
        return false;
    }

    std::string report;
    int touched = 0;
    for (Character &c : pParty->pCharacters) {
        if (c.GetMaxHealth() <= 0)
            continue;  // an empty roster slot, same "does this character exist" test the walker uses
        c.uLevel = static_cast<uint16_t>(level);
        // Level up, then stand up: `health` is not recomputed by the engine on its own, so a party
        // left at its old health would read as gravely wounded at its new maximum and trip the very
        // floor this exists to keep clear.
        c.health = c.GetMaxHealth();
        c.mana = c.GetMaxMana();
        // the retail max (GetMaxHealth less the survivable bonus) is what lava and heals are measured against.
        report += fmt::format("{}{} lvl {} hp {} retail {}", touched ? ", " : "", c.name, level, c.health, c.GetRetailMaxHealth());
        touched++;
    }
    if (touched == 0) {
        *gapReason = "set-party-level: there is no character in the party to level.";
        return false;
    }
    MM_INFO("[ScenarioReplay] set-party-level {}: {}", level, report);
    *gapReason = fmt::format("set-party-level {}: {}", level, report);
    return true;
}

// (quest rung, item-fetch coverage): a `steps:` shortcut for "the party now holds the
// quest item", mirroring `set-qbit`'s own reasoning above - a real item-fetch quest's turn-in
// dialogue checks `VAR_PlayerItemInHands` against the ACTIVE character's own `inventory`
// (`Character::CompareVariable`, EvtInterpreter.cpp), so this adds directly to
// `pParty->activeCharacter().inventory` rather than `Party::setHoldingItem` (the mouse-cursor
// "holding" slot `Add(ItemInHand, ...)`'s reward path uses) - the two are different mechanisms,
// and a fetch quest's own gate is the former, not the latter. Placed mid-`steps:` (not a
// `setup:` op) so a scenario can assert `inventory_has_item_<id>` flipping false -> true at a
// specific point, same reasoning as `set-qbit`'s own placement.
bool execGiveItem(const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("item");
    std::string itemName = it != step.fields.end() ? it->second : "";
    ItemId itemId = resolveItemIdByName(itemName);
    if (itemId == ITEM_NULL) {
        *gapReason = fmt::format("give-item item '{}' doesn't resolve to a known ItemId.", itemName);
        return false;
    }

    Item item;
    item.Reset();
    item.itemId = itemId;
    // a potion's strength is set by the reagent it was mixed with, which a fiat grant does not play.
    // Without `potion-power` a granted Cure Wounds has power 0 and heals 10. `count` grants that many copies.
    if (auto power = step.fields.find("potion-power"); power != step.fields.end() && item.type() == ITEM_TYPE_POTION)
        item.potionPower = parseInt(power->second.c_str());
    int count = 1;
    if (auto c = step.fields.find("count"); c != step.fields.end())
        count = std::max(1, parseInt(c->second.c_str()));
    for (int i = 0; i < count; i++) {
        if (!pParty->activeCharacter().inventory.tryAdd(item)) {
            *gapReason = fmt::format("give-item '{}': active character's inventory has no free space.", itemName);
            return false;
        }
    }
    return true;
}

// (magic epic rung 1 - learn a spell through the real MagicGuild screen): a
// `steps:` shortcut (not `setup:` - it must run AFTER a checkpoint asserts the real non-member
// refusal, same "mid-scenario, not before the first step" placement as `set-qbit` above) for the
// NPC guild-join dialogue this rung's own AC puts out of scope. Calls the exact real award-grant
// API `DIALOGUE_MAGIC_GUILD_JOIN`'s own successful-purchase branch calls
// (`Character::SetVariable(VAR_Award, ...)`, NPCTopics.cpp) - only the gold-payment/dialogue
// leading up to it is skipped, not the award bit itself.
bool execGrantGuildMembership(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("guild");
    std::string guildName = it != step.fields.end() ? it->second : "";
    AwardId award;
    if (ascii::noCaseEquals(guildName, "elements")) {
        award = AWARD_MEMBERSHIP_ELEMENTAL_GUILD;
    } else {
        *gapReason = fmt::format("grant-guild-membership guild '{}' isn't a known guild name (extend execGrantGuildMembership when a future scenario needs another).", guildName);
        return false;
    }
    setEvtVariable(pParty->activeCharacter(), VAR_Award, std::to_underlying(award));
    // A tick lets the house window's own draw-time gate (`GUIWindow_MagicGuild::mainDialogue()`)
    // re-run and restore `pDialogueWindow->pNumPresenceButton` from `_savedButtonsNum` now that
    // the membership check passes - see `dialogue_option_count`'s own fact comment.
    game.tick(3);
    return true;
}

// (S27 V-S27, epic ): `arcomage-play` - win one Arcomage game legally in the tavern whose house window is open.
// Retail-faithful: enters through the real dialogue path (ARCOMAGE_MAIN -> ARCOMAGE_RESULT -> UIMSG_PlayArcomage next frame; a synchronous
// PrepareArcomage() is the SEGV hazard), plays only through key events (RIGHT select, SPACE play, CTRL discard), and picks cards with
// the engine's own opponent-AI scorer (strongest mastery) on the player side. No forced win, no deck fiat: the deck (item 651) is a precondition.
// Loops games until a win or `kArcomageLossCap` losses. Result line: games/wins/losses/outcome.
static constexpr int kArcomageLossCap = 20;

// Plays one game to its end. Returns false if the game never started or the policy stalled.
static bool playOneArcomageGame(EngineController &game, std::string *why) {
    selectProprietorDialogueOption(DIALOGUE_TAVERN_ARCOMAGE_MAIN);
    game.tick(3);
    selectProprietorDialogueOption(DIALOGUE_TAVERN_ARCOMAGE_RESULT);
    bool started = false;
    for (int i = 0; i < 20 && !started; i++) {
        game.tick(1);
        started = pArcomageGame->_gameInProgress;
    }
    if (!started) {
        *why = "the game never started after selecting Play.";
        return false;
    }
    game.tick(5);
    constexpr int kMaxInterruptedSelections = 200;
    int interruptedSelections = 0;
    for (int ticks = 0; ticks < 40000 && !pArcomageGame->_gameOver; ticks++) {
        if (!arcomageHarnessCanAct()) {
            game.tick(1);
            continue;
        }
        int best = -1, bestPower = 0, worst = -1, worstPower = std::numeric_limits<int>::max();
        // LEFT/RIGHT wrap at count-1, so after a play-again card leaves a hole in the hand only slots < count are reachable by keyboard.
        for (int slot = 0; slot < arcomageHarnessHandCount(); slot++) {
            if (arcomageHarnessCardAt(slot) < 0)
                continue;
            int power = arcomageHarnessCardPower(slot);
            if (!arcomageHarnessMustDiscard() && arcomageHarnessCanPlay(slot) && power > bestPower) {
                best = slot;
                bestPower = power;
            }
            if (arcomageHarnessCanDiscard(slot) && power < worstPower) {
                worst = slot;
                worstPower = power;
            }
        }
        bool play = best >= 0;
        int target = play ? best : worst;
        if (target < 0) {
            *why = "the policy found no legal card to play or discard.";
            return false;
        }
        // The hand and the turn can change under the selection (a play/draw animation lands mid-walk), so re-decide whenever the
        // selection is interrupted instead of pressing on with a stale target.
        for (int n = 0; n < 12 && arcomageHarnessSelectedSlot() != target && arcomageHarnessCanAct(); n++) {
            game.pressAndReleaseKey(PlatformKey::KEY_RIGHT);
            game.tick(2);
        }
        if (arcomageHarnessSelectedSlot() != target || !arcomageHarnessCanAct()) {
            if (++interruptedSelections > kMaxInterruptedSelections) {
                *why = fmt::format("could not select hand slot {} by keyboard (selected {}, hand count {}).", target, arcomageHarnessSelectedSlot(),
                                   arcomageHarnessHandCount());
                return false;
            }
            continue;
        }
        game.pressAndReleaseKey(play ? PlatformKey::KEY_SPACE : PlatformKey::KEY_CONTROL);
        game.tick(2);
    }
    if (!pArcomageGame->_gameOver) {
        *why = "the game did not finish within the tick budget.";
        return false;
    }
    game.tick(3);
    return true;
}

bool execArcomagePlay(EngineController &game, const ScenarioStep &, std::string *gapReason) {
    auto fail = [&](const char *outcome, int games, int wins, int losses, const std::string &why) {
        MM_INFO("[ScenarioReplay] arcomage-play games={} wins={} losses={} outcome={}", games, wins, losses, outcome);
        *gapReason = fmt::format("arcomage-play outcome={}: {}", outcome, why);
        return false;
    };
    if (!window_SpeakInHouse || !isArcomageTavern(window_SpeakInHouse->houseId()))
        return fail("not_in_tavern", 0, 0, 0, "the party is not standing in an Arcomage tavern's house window.");
    if (!partyCanPlayArcomage())
        return fail("no_deck", 0, 0, 0, "the party has no Arcomage deck (item 651, MM7); the tavern offers no Play without it.");

    const HouseId house = window_SpeakInHouse->houseId();
    // a tavern with a resident NPC (Pirate's Rest, house 115: Dread Pirate Stanley) opens on the portrait picker, not on the proprietor's
    // dialogue; selectProprietorDialogueOption() returns silently without a pDialogueWindow, so Play never started. Click the proprietor's portrait.
    auto openProprietor = [&] {
        if (currentHouseNpc != -1) {
            if (pDialogueWindow && !pDialogueWindow->pNumPresenceButton) {  // The result dialogue of a lost game has no topic buttons.
                game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
                game.tick(3);
            }
            return;
        }
        for (size_t i = 0; i < houseNpcs.size(); i++) {
            if (houseNpcs[i].type == HOUSE_PROPRIETOR) {
                game.runGameRoutine([&] { updateHouseNPCTopics(static_cast<int>(i)); });
                game.tick(3);
                break;
            }
        }
    };
    openProprietor();
    const int oldFps = pArcomageGame->_targetFPS;
    pArcomageGame->_targetFPS = 100000;  // Loop() paces itself on this; headless a whole game is ~20 ms once raised. Restored below.
    int games = 0, wins = 0, losses = 0;
    std::string why;
    bool ok = true;
    while (wins == 0 && losses < kArcomageLossCap) {
        games++;
        openProprietor();  // A finished game can leave a resident-NPC tavern on its portrait picker.
        if (!playOneArcomageGame(game, &why)) {
            ok = false;
            break;
        }
        if (pArcomageGame->_gameWinner == 1)
            wins++;
        else
            losses++;
        for (int i = 0; i < 50 && pArcomageGame->_gameInProgress; i++) {  // leave the result screen with a legal key
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
            game.tick(3);
        }
    }
    pArcomageGame->_targetFPS = oldFps;
    if (!ok)
        return fail("stalled", games, wins, losses, why);
    if (pArcomageGame->_gameInProgress)
        return fail("stalled", games, wins, losses, "the result screen would not close.");
    game.tick(3);
    if (!window_SpeakInHouse || window_SpeakInHouse->houseId() != house)
        return fail("stalled", games, wins, losses, "the dialogue did not return to the house window.");
    const char *outcome = wins > 0 ? "won" : "cap_reached";
    MM_INFO("[ScenarioReplay] arcomage-play games={} wins={} losses={} outcome={}", games, wins, losses, outcome);
    if (wins == 0) {
        *gapReason = fmt::format("arcomage-play outcome=cap_reached: {} games lost in a row.", losses);
        return false;
    }
    return true;
}

// Shared by `GoToMapNameGoesThroughTheTempleDoorAndBackOut` and
// `GoToIndoorNameNotOnThisMapHeadsOutFirst`: gets the party from a fresh spawn to standing inside
// the Abandoned Temple via the real `enter-door` primitive (never a teleport past it) - the exact
// fixture recipe `EnterDoorAbandonedTemple`/`WalkRouteIndoorCrossesFirstPortalTowardChestSector`
// already use, factored so both go-to tests below don't repeat it.
bool enterTheTempleForTest(EngineController &game, std::string *err) {
    pActors.clear();
    const std::vector<EntranceInfo> &table = entranceTableForCurrentMap(nullptr);
    const EntranceInfo *templeEntrance = nullptr;
    for (const EntranceInfo &e : table) {
        // The quest's own way in: the dock's back door (Backdoor of Abandoned Temple), which lands beside the
        // entrance stair chest 19 is reached from. The front door ("Abandoned Temple") opens onto
        // the sealed half - measured: chest 19 is 11369 units from it, behind buttons and an
        // illusory floor, and a go-to from there honestly reports "stuck".
        if (e.houseName == "Backdoor of Abandoned Temple" && eventIsMoveToMap(e.eventId, nullptr)) {
            templeEntrance = &e;
            break;
        }
    }
    if (!templeEntrance) {
        *err = "Backdoor of Abandoned Temple has no EVENT_MoveToMap entrance-table row on the start map.";
        return false;
    }
    pParty->pos = {templeEntrance->centroid.x + templeEntrance->normal.x * 150.0f,
                   templeEntrance->centroid.y + templeEntrance->normal.y * 150.0f,
                   templeEntrance->centroid.z};

    ScenarioStep enterStep{"enter-door", {{"do", "enter-door"}, {"target", "Backdoor of Abandoned Temple"}}};
    if (!execEnterDoor(game, enterStep, err))
        return false;
    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR) {
        *err = "enter-door must actually land the party indoors.";
        return false;
    }
    // own unconditional settle tick (see `WalkRouteIndoorCrossesFirstPortalTowardChestSector`'s
    // header comment) - the floor cache/BLV-sector state is not yet trustworthy the very tick a door
    // transition lands.
    game.tick(4);
    for (int i = 0; i < 5 && current_screen_type != SCREEN_GAME; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(4);
    }
    if (current_screen_type != SCREEN_GAME) {
        *err = "a screen (greeter dialogue) stayed open after entering the temple.";
        return false;
    }
    pActors.clear();  // combat interference is out of scope for the navigation primitive under test.
    return true;
}

}  // namespace mm8replay
