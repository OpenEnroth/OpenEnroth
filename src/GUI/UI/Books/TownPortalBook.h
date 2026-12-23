#pragma once

#include <string>
#include <utility>
#include <vector>

#include "Engine/Pid.h"
#include "Engine/Spells/CastSpellInfo.h"

#include "GUI/UI/UIBooks.h"

class GUIWindow_TownPortalBook : public GUIWindow_Book {
 public:
    explicit GUIWindow_TownPortalBook(Pid casterPid, SpellCastFlags castFlags);
    virtual ~GUIWindow_TownPortalBook() {}

    virtual void Update() override;

    void clickTown(int townId);
    void hintTown(int townId);

    /**
     * @return                          The towns the party can portal to, as (`clickTown` argument, map name).
     */
    std::vector<std::pair<int, std::string>> listTowns() const;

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
};
