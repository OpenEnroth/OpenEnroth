#pragma once

#include <memory>

#include "GUI/GUIWindow.h"

class GraphicsImage;

/**
 * What the player has decided in party creation.
 */
enum class PartyCreationResult {
    PARTY_CREATION_IN_PROGRESS,
    PARTY_CREATION_ACCEPTED,
    PARTY_CREATION_CANCELLED
};
using enum PartyCreationResult;

bool PlayerCreation_Choose4Skills();

/**
 * Handles the queued messages of party creation, whose window must be `pGUIWindow_CurrentMenu`.
 *
 * @return                              What the player has decided.
 */
PartyCreationResult processPartyCreationMessages();

/**
 * Gives the characters of a new party their full health and mana, and the items and the spells of their skills.
 *
 * @offset 0x497526
 */
void equipNewParty();

class GUIWindow_PartyCreation : public GUIWindow {
 public:
    GUIWindow_PartyCreation();
    virtual ~GUIWindow_PartyCreation();

    virtual void Update() override;

 protected:
    std::shared_ptr<GraphicsImage> main_menu_background;
    std::unique_ptr<GUIFont> ui_partycreation_font;
};
