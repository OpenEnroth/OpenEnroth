#pragma once

#include <string>
#include <utility>
#include <vector>

#include "Engine/Pid.h"
#include "Engine/Objects/CharacterEnums.h"
#include "Engine/Spells/CastSpellInfo.h"

#include "GUI/UI/UIBooks.h"

class GUIWindow_LloydsBook : public GUIWindow_Book {
 public:
    GUIWindow_LloydsBook(Pid casterPid, SpellCastFlags castFlags);
    virtual ~GUIWindow_LloydsBook() {}

    virtual void Update() override;

    void flipButtonClicked(bool isRecalling);
    void hintBeaconSlot(int beaconId);
    void installOrRecallBeacon(int beaconId);

    /**
     * @param isRecalling               Whether to list the slots the Recall tab shows, else the ones the Set tab shows.
     * @return                          The slots that tab offers, as (`installOrRecallBeacon` argument, name of the map the
     *                                  slot holds, empty for a free slot).
     */
    std::vector<std::pair<int, std::string>> listSlots(bool isRecalling) const;

    /**
     * @return                          Who cast the spell that opened the window.
     */
    Pid casterPid() const { return _casterPid; }

    /**
     * @return                          How the spell was cast, as the cast message carries it.
     */
    SpellCastFlags castFlags() const { return _castFlags; }

 private:
    const Pid _casterPid;
    const SpellCastFlags _castFlags;
    int _maxBeacons = 0;
    bool _recallingBeacon = false;
    int _spellLevel = 0;
    Mastery _waterMastery;
};
