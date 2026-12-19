#pragma once

#include <string>
#include <memory>

#include "Engine/Spells/SpellEnums.h"
#include "Engine/Objects/MonsterEnums.h"
#include "Engine/Objects/ItemEnums.h"
#include "Engine/MapEnums.h"
#include "Engine/Pid.h"

#include "Library/Geometry/Point.h"
#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Platform/Interface/PlatformEvents.h"

#include "Utility/Exception.h"
#include "Utility/Flags.h"
#include "Utility/Memory/Blob.h"

#include "EngineControlStateHandle.h"

class GUIButton;
class PlatformEvent;
class Actor;

enum class SpawnFlag {
    SPAWN_STATIONARY = 0x1, // Set moveSpeed to 1 so that the monster stays in place.
    SPAWN_NO_RESISTANCES = 0x2, // Zero out all resistances. Note that you might also want to set `SPAWN_LEVEL_1`.
    SPAWN_LEVEL_1 = 0x4, // Set level to 1. Level is used in to-hit, resistance and special attack rolls.
    SPAWN_FRIENDLY = 0x8, // Make the monster friendly to the party, whatever the hostility table says about its type.

    // A predictable stationary target for damage-related tests.
    SPAWN_DUMMY = SPAWN_STATIONARY | SPAWN_NO_RESISTANCES | SPAWN_LEVEL_1,
};
using enum SpawnFlag;
MM_DECLARE_FLAGS(SpawnFlags, SpawnFlag)
MM_DECLARE_OPERATORS_FOR_FLAGS(SpawnFlags)

// The message names the widget, so callers that answer a player must not pass it on.
class GuiButtonNotFound : public Exception {
    using Exception::Exception;
};

/**
 * This is the interface to be used from a control routine to control the game thread.
 *
 * Most errors are reported as exceptions (derived from `std::runtime_error`) because the main way to use this class
 * is from unit tests.
 */
// Per-tick observer for tests. Null in the game. `EngineController::tick` calls it after each tick.
extern void (*g_engineTickObserver)();

class EngineController {
 public:
    using GameRoutine = std::function<void()>;

    explicit EngineController(EngineControlStateHandle state);
    ~EngineController();

    /**
     * Passes execution to the game thread for the provided number of frames. This function provides a coroutine-like
     * interface for control routines as calling `tick` basically suspends the control routine until the next frame.
     *
     * @param count                     Number of frames to suspend the control routine for.
     */
    void tick(int count = 1);

    void postEvent(std::unique_ptr<PlatformEvent> event);
    void pressKey(PlatformKey key);
    void pressAutoRepeatedKey(PlatformKey key);
    void releaseKey(PlatformKey key);
    void pressButton(PlatformMouseButton button, int x, int y, bool isDoubleClick = false);
    void pressButton(PlatformMouseButton button, Pointi point, bool isDoubleClick = false);
    void pressButton(PlatformMouseButton button, bool isDoubleClick = false);
    void releaseButton(PlatformMouseButton button, int x, int y);
    void releaseButton(PlatformMouseButton button, Pointi point);
    void releaseButton(PlatformMouseButton button);
    void moveMouse(int x, int y);
    void moveMouse(Pointi point);

    void pressAndReleaseKey(PlatformKey key);
    // TODO(captainurist): the two overloads that take a position should take mods too.
    void pressAndReleaseButton(PlatformMouseButton button, int x, int y);
    void pressAndReleaseButton(PlatformMouseButton button, Pointi point);
    void pressAndReleaseButton(PlatformMouseButton button, PlatformModifiers mods = {});

    /**
     * Presses a GUI button identified by the provided id by sending a mouse press and release event.
     *
     * @param buttonId                  Button id.
     * @param button                    Mouse button to press with.
     * @throws Exception                If the button with the provided id doesn't exist.
     */
    void pressGuiButton(std::string_view buttonId, PlatformMouseButton button = BUTTON_LEFT);

    /**
     * Clicks a GUI button twice, the second click carrying the double click flag the platform would set.
     *
     * @param buttonId                  Id of the button to click.
     * @throws Exception                If the button with the provided id doesn't exist.
     */
    void doubleClickGuiButton(std::string_view buttonId);

    /**
     * Moves the mouse over a GUI button identified by the provided id.
     *
     * @param buttonId                  Button id.
     * @throws Exception                If the button with the provided id doesn't exist.
     */
    void hoverGuiButton(std::string_view buttonId);

    /**
     * Closes all menus and goes to the game screen. Will fail if main menu is currently open.
     */
    void goToGame();

    void goToInventory(int characterIndex);

    /**
     * Opens main menu no matter the current game state.
     */
    void goToMainMenu();

    /**
     * Exits the game through the main menu no matter the current game state.
     */
    void exitGame();

    /**
     * Start new game no matter the current game state.
     */
    void startNewGame();

    /**
     * Waits for the loading screen to complete.
     *
     * @throws Exception                If there is no loading screen.
     */
    void skipLoadingScreen();

    /**
     * Saves the game.
     *
     * @returns                         `Blob` containing saved game data.
     */
    Blob saveGame();

    /**
     * Loads the game by opening up the load game menu and actually clicking all the buttons.
     *
     * @param savedGame                 `Blob` containing saved game data.
     * @param paused                    Whether the world comes up with the game timer paused, so that no game time
     *                                  passes until the caller resumes the timer.
     */
    void loadGame(const Blob &savedGame, bool paused = false);

    /**
     * Runs the provided routine in game thread and returns once it's finished. This is mainly for running OpenGL code
     * as the corresponding context is bound in the main thread.
     *
     * @param routine                   Routine to run.
     */
    void runGameRoutine(GameRoutine routine);

    void resizeWindow(int w, int h);

    /**
     * Opens up the rest menu, presses the "rest and heal for 8 hours" button, and waits out the rest period.
     */
    void restAndHeal();

    /**
     * Spawns a monster and ticks one frame, so the monster has been drawn and has run its AI once by the time
     * this returns.
     *
     * @param position                  Position to spawn a monster at.
     * @param id                        Id of the monster to spawn.
     * @param flags                     Post-spawn tweaks to apply.
     * @return                          Spawned monster, so you can tweak it after spawning.
     */
    Actor *spawnMonster(Vec3f position, MonsterId id, SpawnFlags flags = 0);

    /**
     * Teleports the party, loading `map` first if it's not the current one.
     *
     * @param map                       Map to teleport to.
     * @param position                  Party position on that map.
     * @param viewYaw                   View yaw, in degrees.
     * @param viewPitch                 View pitch, in degrees. Negative values look down.
     */
    void teleportTo(MapId map, Vec3f position, int viewYaw, int viewPitch = 0);

    /**
     * @param characterIndex             1-based index of the casting character.
     * @param spell                      Spell to cast.
     * @param target                     Actor to target, for a spell that needs one (`ON_CAST_TargetedActor`,
     *                                    e.g. a damage spell). A real cast would resolve this via a mouse-raycast
     *                                    click (`Engine::PickMouseTarget`) once the spellbook confirm click opens
     *                                    the targeting UI - not reproducible deterministically in a headless
     *                                    run, so this resolves the same targeting UI directly against the
     *                                    given actor instead. Ignored for spells that don't open a targeting UI.
     * @param itemTarget                 Item to target, for an `ON_CAST_TargetedEnchantment` spell (e.g. Enchant
     *                                    Item). Ignored for spells that don't open an item-targeting UI.
     * @param targetCharacter            0-based index of the character to target, for a spell that needs one
     *                                    (`ON_CAST_TargetedCharacter`/`ON_CAST_TargetedActorOrCharacter`, e.g. a
     *                                    heal/cure spell). A real cast would resolve this via a click on a
     *                                    character portrait (`UIMSG_CastSpell_TargetCharacter`, `Game.cpp`) - this
     *                                    resolves the same targeting UI directly against the given character
     *                                    index instead. -1 means "no character target". Ignored for spells that
     *                                    don't open a character-targeting UI.
     */
    void castSpell(int characterIndex, SpellId spell, Actor *target = nullptr, ItemId itemTarget = ITEM_NULL, int targetCharacter = -1);

    /**
     * Completes the pending targeted spell as if its target were picked. Pass an actor id or a 0-based character index,
     * the one the pending spell wants (`spellTargetPicked`).
     *
     * @param pid                        Actor target, or an empty pid for a character target.
     * @param charIndex                  0-based character index, or -1 for an actor target.
     */
    void resolveTargetedSpell(Pid pid, int charIndex);

    /**
     * Casts a spell through the quick spell key. Bolt spells go at the actor under the cursor or the closest one,
     * and single-actor spells such as Berserk open the targeting interface like `castSpell` does.
     *
     * @param characterIndex            0-based index of the casting character.
     * @param spell                     Spell to cast.
     */
    void castQuickSpell(int characterIndex, SpellId spell);

    /**
     * Casts a spell by shift-clicking the provided actor with the spell set as the quick spell. The cast goes at
     * that actor without a targeting interface.
     *
     * @param characterIndex            0-based index of the casting character.
     * @param spell                     Spell to cast, must be one that shift-click casts.
     * @param actorId                   Id of the actor to cast at.
     * @throws Exception                If the spell can't be cast by shift-click, or if pointing at the actor is
     *                                  not possible, e.g. it's not on the screen.
     */
    void castQuickSpellAtActor(int characterIndex, SpellId spell, int actorId);

    /**
     * Finds a screen position at which the mouse points at the provided actor & moves the mouse there.
     *
     * @param actorId                   Id of the actor to point at.
     * @throws Exception                If pointing at the actor is not possible, e.g. it's not on the screen.
     */
    void pointMouseAtActor(int actorId);

    /**
     * Finds a screen position at which the mouse points at the provided decoration & moves the mouse there.
     *
     * @param decorationId              Id of the decoration to point at.
     * @throws Exception                If pointing at the decoration is not possible, e.g. it's not on the screen.
     */
    void pointMouseAtDecoration(int decorationId);

    /**
     * Finds a screen position at which the mouse points at the provided sprite object & moves the mouse there.
     *
     * @param spriteId                  Index of the sprite object in `pSpriteObjects` to point at.
     * @throws Exception                If pointing at the sprite object is not possible, e.g. it's not on the screen.
     */
    void pointMouseAtSprite(int spriteId);

    /**
     * Finds a screen position at which the mouse points at the provided face of the current level & moves the mouse
     * there.
     *
     * @param faceId                    Id of the face to point at.
     * @throws Exception                If pointing at the face is not possible, e.g. it's not on the screen.
     */
    void pointMouseAtFace(int faceId);

 private:
    void goToGameOrMainMenu();
    void activateCharacter(int characterIndex);

    void pressOrReleaseButton(PlatformEventType type, PlatformMouseButton button, int x, int y, bool isDoubleClick);

    GUIButton *existingButton(std::string_view buttonId);
    Pointi clickPointOf(GUIButton *button);

    void pointMouseAt(Pid target);

 private:
    EngineControlStateHandle _state;
};
