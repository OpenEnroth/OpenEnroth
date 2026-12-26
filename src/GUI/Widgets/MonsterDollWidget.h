#pragma once

#include "Engine/Objects/ActorEnums.h"

#include "Core/Time/Duration.h"

#include "GUI/Toolkit/GuiTimer.h"
#include "GUI/Toolkit/Widget.h"

/**
 * Animated portrait of a monster, 128 art pixels square, on black and in a frame one pixel wide around that. The
 * monster stands, and now and then it attacks or looks bored.
 */
class MonsterDollWidget : public Widget {
 public:
    /**
     * @param actorId                   Index of the monster in `pActors`.
     */
    explicit MonsterDollWidget(int actorId);
    virtual ~MonsterDollWidget() override;

    virtual void placed() override;
    virtual void paint(Renderer *renderer) override;

 private:
    /**
     * @param action                    Animation to play from its start.
     * @param length                    Time until the next action.
     */
    void act(ActorAnimation action, Duration length);
    void nextAction();

 private:
    int _actorId = 0;
    ActorAnimation _action = ANIM_Bored;
    Duration _actionStart;
    GuiTimer _actionTimer{this};
};
