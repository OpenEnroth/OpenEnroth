#pragma once

#include "GUI/Toolkit/Widget.h"

/**
 * Icons in the corners of the 3D view, Fly at the top left, Water Walk at the top right and the turn-based mode hand at
 * the bottom right.
 */
class ViewportIconsWidget : public Widget {
 public:
    ViewportIconsWidget();

    /**
     * @param shows                     Whether the icons of Fly and Water Walk show while the party has the spells.
     */
    void setShowsMovementSpells(bool shows) {
        _showsMovementSpells = shows;
    }

    virtual void paint(Renderer *renderer) override;

 private:
    bool _showsMovementSpells = true;
};
