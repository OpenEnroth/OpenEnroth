#pragma once

#include <string>

#include "GUI/GUIWindow.h"

/**
 * Reputation line of the Quick Reference, read from the location reputation as mm8.exe does.
 *
 * @return                              Line with its colour tag, like "Reputation: 0 Neutral".
 */
std::string quickReferenceReputationLine();

class GUIWindow_QuickReference : public GUIWindow {
 public:
    GUIWindow_QuickReference();
    virtual ~GUIWindow_QuickReference() {}

    virtual void Update() override;
};
