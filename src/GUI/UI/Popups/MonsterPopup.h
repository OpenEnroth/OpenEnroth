#pragma once

#include "GUI/UI/Popups/PopupBox.h"
#include "GUI/UI/Popups/PopupSource.h"

class Actor;

/**
 * Popup of a monster, with as much about it as the active character's Monster ID skill tells.
 */
class MonsterPopup : public PopupBox {
 public:
    /**
     * @param actorId                   Index of the monster in `pActors`.
     */
    explicit MonsterPopup(int actorId);
    virtual ~MonsterPopup() override;

 private:
    /**
     * @param actor                     The monster.
     * @param showsEffects              Whether the spells on the monster are known.
     * @return                          The left side: the picture and the spells on the monster.
     */
    GridPanel *makeEffects(const Actor &actor, bool showsEffects);
};

/**
 * @param actorId                       Index of a monster in `pActors`.
 * @return                              Subject with a `MonsterPopup`. The active character says something about the
 *                                      monster as the popup opens.
 */
[[nodiscard]] PopupSubject monsterSubject(int actorId);
