#pragma once

#include <Library/Fsm/FsmState.h>

/**
 * A running game, from the load of its first level until the player quits to the main menu or starts a new game. It
 * loads `Engine::_pendingLoadFileName` if there's one, and goes to `Engine::_pendingTransition` if not.
 *
 * The game's code asks for what happens after a frame with `uGameState`, like another level, a loaded game, the end of
 * the party or the end of the game. That waits while a movie plays, see `pMovieWindow`.
 */
class PlayingState : public FsmState {
 public:
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;
};
