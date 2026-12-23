#pragma once

#include "GUI/Widgets/CanvasPanel.h"

/**
 * The spells of the spellbook's open page, over the whole page. An arrow key moves the focus between them and then
 * clicks the spell that has it. Left and right don't move the focus, so they cast the spell the last arrow selected.
 */
class SpellPage : public CanvasPanel {
 public:
    virtual bool keyPressEvent(const WidgetKeyEvent &event) override;
    virtual bool shortcutOverrideEvent(const WidgetKeyEvent &event) override;
};
