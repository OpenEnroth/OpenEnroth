#pragma once

// Read-only window the `arcomage-play` verb has onto Arcomage.cpp's file-scope state. Only the private
// scenario harness (ScenarioReplayVerbs.cpp) includes it. Nothing here writes game state. All input goes
// through real key events.

#include <array>

#include "Arcomage/Arcomage.h"

extern std::array<ArcomagePlayer, 2> am_Players;
extern int current_player_num, current_card_slot_index;
extern char need_to_discard_card, playdiscard_anim_start, drawn_card_anim_start;
int CalculateCardPower(ArcomagePlayer *player, ArcomagePlayer *enemy, ArcomageCard *pCard, int mastery);
bool CanCardBePlayed(int player_num, int hand_card_indx);
int GetPlayerHandCardCount(int player_num);

// What the human side may do right now: its own turn, no play/draw animation running, a card in hand.
inline bool arcomageHarnessCanAct() {
    return pArcomageGame->_gameInProgress && current_player_num == 0 && !playdiscard_anim_start && !drawn_card_anim_start &&
           GetPlayerHandCardCount(0) > 0;
}

inline bool arcomageHarnessMustDiscard() {
    return need_to_discard_card != 0;
}

inline int arcomageHarnessHandCount() {
    return GetPlayerHandCardCount(0);
}

inline int arcomageHarnessSelectedSlot() {
    return current_card_slot_index;
}

inline int arcomageHarnessCardAt(int slot) {
    return am_Players[0].cards_at_hand[slot];
}

// The engine's own opponent-AI scorer applied to the human side (mastery 1 = the strongest scorer).
inline int arcomageHarnessCardPower(int slot) {
    return CalculateCardPower(&am_Players[0], &am_Players[1], &pCards[am_Players[0].cards_at_hand[slot]], 1);
}

inline bool arcomageHarnessCanPlay(int slot) {
    return CanCardBePlayed(0, slot);
}

inline bool arcomageHarnessCanDiscard(int slot) {
    return pCards[am_Players[0].cards_at_hand[slot]].can_be_discarded;
}
