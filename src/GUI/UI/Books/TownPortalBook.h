#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Engine/Pid.h"
#include "Engine/Spells/CastSpellInfo.h"

#include "GUI/UI/UIBooks.h"

class GUIWindow_TownPortalBook : public GUIWindow_Book {
 public:
    explicit GUIWindow_TownPortalBook(Pid casterPid, SpellCastFlags castFlags);
    virtual ~GUIWindow_TownPortalBook() {}

    virtual void updateWidgets() override;

 private:
    /**
     * Moves the party to a town if the town is open, pays for the spell and closes the book.
     *
     * @param townId                    Index of the town.
     */
    void portalTo(int townId);

    /**
     * @param townId                    Index of the town.
     * @return                          Status bar text for the town's marker, or empty for a town that isn't open.
     */
    [[nodiscard]] std::string townHint(int townId) const;

 private:
    const Pid _casterPid;
    const SpellCastFlags _castFlags;
    std::vector<std::unique_ptr<Button>> _markers;
};

/**
 * Opens the Town Portal book for the spell's caster.
 *
 * @param casterPid                     Character or hireling that cast the spell.
 * @param castFlags                     How the spell was cast, `ON_CAST_CastViaScroll` or nothing.
 */
void openTownPortalBook(Pid casterPid, SpellCastFlags castFlags);
