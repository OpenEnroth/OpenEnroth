#pragma once

#include <memory>
#include <string_view>

#include "Utility/Segment.h"

class GraphicsImage;

// Every MM8 button family wired onto the shared up/hover/down mechanism.
// MM8's main-menu and ESC-menu buttons ship up, hover and down frames in EnglishD.lod. The
// original shows the hover frame.
//
// Add a screen to this mechanism by adding a value here AND a matching row in
// kMM8ButtonFrameSpecs (GUIButtonFrames.cpp). A family without a row fails the build.
enum class MM8ButtonFamily {
    MainMenuNew,
    MainMenuLoad,
    MainMenuCredits,
    MainMenuExit,
    GameMenuNew,
    GameMenuSave,
    GameMenuLoad,
    GameMenuControls,
    GameMenuQuit,
    GameMenuResume,
    // The in-game Controls (options) screen. Turn-rate/toggle families ship only "_u"/
    // "_d" (no hover), no `bt_16xh`/`bt_wksdh`/etc entry exists in
    // EnglishD.lod. CONFIGURE KEYBOARD/VIDEO OPTIONS/RETURN ship the full "_u"/"_h"/"_d" triple.
    GameOptionsTurnRate16x,
    GameOptionsTurnRate32x,
    GameOptionsTurnRateSmooth,
    GameOptionsWalkSound,
    GameOptionsShowHits,
    GameOptionsAlwaysRun,
    GameOptionsFlipOnExit,
    GameOptionsConfigureKeyboard,
    GameOptionsVideoOptions,
    GameOptionsReturn,
    // Not a family. Keep it last: allMM8ButtonFamilies() and kMM8ButtonFrameSpecs end at the
    // enumerator above it.
    Count,
};

// Every family, in enum order - for tests/tools that need to walk the whole table.
inline constexpr Segment<MM8ButtonFamily> allMM8ButtonFamilies() {
    return {MM8ButtonFamily::MainMenuNew, static_cast<MM8ButtonFamily>(static_cast<int>(MM8ButtonFamily::Count) - 1)};
}

// One row per MM8ButtonFamily: the EnglishD.lod entry name for each of the "up"/"hover"/"down"
// frames, and whether this mechanism actually loads that frame. `hasUp` is false for the
// main-menu families even though e.g. "t_new_up" is a real EnglishD.lod entry. title.pcx
// already bakes the unpressed art into the background, so upName is left empty for those rows.
struct GUIButtonFrameSpec {
    std::string_view screen;   // diagnostic label, e.g. "main-menu"
    std::string_view button;   // diagnostic label, e.g. "new"
    std::string_view upName;
    std::string_view hoverName;
    std::string_view downName;
    bool hasUp = true;
    bool hasHover = true;
    bool hasDown = true;
};

// The registry lookup - one row per family in kMM8ButtonFrameSpecs (GUIButtonFrames.cpp).
const GUIButtonFrameSpec &mm8ButtonFrameSpec(MM8ButtonFamily family);

// The frame triple plus the draw-time state selection - the one place "which frame does an MM8
// button draw right now" is decided. A null slot means the family doesn't ship (or
// this mechanism doesn't load) that frame - see GUIButtonFrameSpec's hasUp/hasHover/hasDown.
struct GUIButtonFrameSet {
    std::shared_ptr<GraphicsImage> up;
    std::shared_ptr<GraphicsImage> hover;
    std::shared_ptr<GraphicsImage> down;

    GraphicsImage *select(bool isHovered, bool isPressed) const {
        if (isPressed && down)
            return down.get();
        if (isHovered && hover)
            return hover.get();
        return up.get();
    }

    // Any one non-null frame - for measuring a button's size at CreateButton() time, where every
    // family's 3 frames share one size regardless of which slots happen to be loaded.
    GraphicsImage *any() const {
        if (up)
            return up.get();
        if (hover)
            return hover.get();
        return down.get();
    }

    void release();
};

// Loads a family's up/hover/down triple from EnglishD.lod (via the global `assets`, same
// convention as every other MM8 asset loader in this codebase), honoring hasUp/hasHover/hasDown.
GUIButtonFrameSet loadMM8ButtonFrameSet(MM8ButtonFamily family);
