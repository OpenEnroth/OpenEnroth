#pragma once

#include <array>
#include <string>

#include "Engine/Pid.h"
#include "Engine/Objects/CharacterEnums.h"
#include "Engine/Spells/CastSpellInfo.h"

#include "GUI/UI/UIBooks.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Picture.h"

class GUIWindow_LloydsBook : public GUIWindow_Book {
 public:
    GUIWindow_LloydsBook(Pid casterPid, SpellCastFlags castFlags);
    virtual ~GUIWindow_LloydsBook() {}

 private:
    /**
     * Shows the open page's title and the caster's beacons in the slots.
     */
    void showBeacons();

    void showSetPage();
    void showRecallPage();

    /**
     * Pays for the spell and sets a beacon in a slot, closing the book in the next frame, or recalls the party to the
     * slot's beacon and closes the book. Does nothing on the recall page for an empty slot.
     *
     * @param beaconId                  Slot of the beacon.
     */
    void installOrRecallBeacon(int beaconId);

    /**
     * @param beaconId                  Slot of the beacon.
     * @return                          Status bar text for the slot, or empty for none.
     */
    [[nodiscard]] std::string beaconSlotHint(int beaconId) const;

 private:
    const Pid _casterPid;
    const SpellCastFlags _castFlags;
    int _maxBeacons = 0;
    bool _recallingBeacon = false;
    int _spellLevel = 0;
    Mastery _waterMastery;
    Button _setBeacon;
    Button _recallBeacon;
    std::array<Button, 5> _slots;
    std::array<Picture, 5> _borders;
    std::array<Picture, 5> _previews;
    std::array<Label, 5> _names;
    std::array<Label, 5> _times;
    std::array<Label, 5> _available;
};

/**
 * Opens the Lloyd's Beacon book for the spell's caster.
 *
 * @param casterPid                     Character that cast the spell.
 * @param castFlags                     How the spell was cast, `ON_CAST_CastViaScroll` or nothing.
 */
void openLloydsBook(Pid casterPid, SpellCastFlags castFlags);
