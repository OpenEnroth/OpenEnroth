#include "GUI/GUIButtonFrames.h"

#include <algorithm>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Utility/IndexedArray.h"

// All names are distinct EnglishD.lod entries.
static constexpr IndexedArray<GUIButtonFrameSpec, MM8ButtonFamily::MainMenuNew, allMM8ButtonFamilies().back()> kMM8ButtonFrameSpecs = {{
    {MM8ButtonFamily::MainMenuNew, {"main-menu", "new", "", "t_new_ht", "t_new_dn", false, true, true}},
    {MM8ButtonFamily::MainMenuLoad, {"main-menu", "load", "", "t_load_ht", "t_load_dn", false, true, true}},
    {MM8ButtonFamily::MainMenuCredits, {"main-menu", "credits", "", "t_cred_ht", "t_cred_dn", false, true, true}},
    {MM8ButtonFamily::MainMenuExit, {"main-menu", "exit", "", "t_quit_ht", "t_quit_dn", false, true, true}},
    {MM8ButtonFamily::GameMenuNew, {"game-menu", "new", "bt_newu", "bt_newh", "bt_newd", true, true, true}},
    {MM8ButtonFamily::GameMenuSave, {"game-menu", "save", "bu_saveu", "bu_saveh", "bu_saved", true, true, true}},
    // "loag" is a typo for "load" in the game's own asset names.
    {MM8ButtonFamily::GameMenuLoad, {"game-menu", "load", "bt_loagu", "bt_loagh", "bt_loagd", true, true, true}},
    {MM8ButtonFamily::GameMenuControls, {"game-menu", "controls", "bt_contu", "bt_conth", "bt_contd", true, true, true}},
    {MM8ButtonFamily::GameMenuQuit, {"game-menu", "quit", "bt_quitu", "bt_quith", "bt_quitd", true, true, true}},
    {MM8ButtonFamily::GameMenuResume, {"game-menu", "resume", "bu_rtrnu", "bu_rtrnh", "bu_rtrnd", true, true, true}},
    // Turn-rate/toggle families - EnglishD.lod has only
    // "_u"/"_d" entries (e.g. "bt_16xu"/"bt_16xd") for these 7 families, no "_h" of any name.
    {MM8ButtonFamily::GameOptionsTurnRate16x, {"game-options", "turn-rate-16x", "bt_16xu", "", "bt_16xd", true, false, true}},
    {MM8ButtonFamily::GameOptionsTurnRate32x, {"game-options", "turn-rate-32x", "bt_32xu", "", "bt_32xd", true, false, true}},
    {MM8ButtonFamily::GameOptionsTurnRateSmooth, {"game-options", "turn-rate-smooth", "bt_smoou", "", "bt_smood", true, false, true}},
    {MM8ButtonFamily::GameOptionsWalkSound, {"game-options", "walk-sound", "bt_wksdu", "", "bt_wksdd", true, false, true}},
    {MM8ButtonFamily::GameOptionsShowHits, {"game-options", "show-hits", "bt_hitsu", "", "bt_hitsd", true, false, true}},
    {MM8ButtonFamily::GameOptionsAlwaysRun, {"game-options", "always-run", "bt_runu", "", "bt_rund", true, false, true}},
    {MM8ButtonFamily::GameOptionsFlipOnExit, {"game-options", "flip-on-exit", "bt_flipu", "", "bt_flipd", true, false, true}},
    // These 3 ship the full "_u"/"_h"/"_d" triple - real hover, same as the ESC-menu families.
    {MM8ButtonFamily::GameOptionsConfigureKeyboard, {"game-options", "configure-keyboard", "bt_cfkbu", "bt_cfkbh", "bt_cfkbd", true, true, true}},
    {MM8ButtonFamily::GameOptionsVideoOptions, {"game-options", "video-options", "bt_vdopu", "bt_vdoph", "bt_vdopd", true, true, true}},
    {MM8ButtonFamily::GameOptionsReturn, {"game-options", "return", "bt_rtrnu", "bt_rtrnh", "bt_rtrnd", true, true, true}},
}};

// IndexedArray's pair constructor only asserts the row count, and that assert is compiled out under NDEBUG.
// A family without a row keeps an empty button name, which this catches in every build type.
static_assert(std::ranges::none_of(kMM8ButtonFrameSpecs, [](const GUIButtonFrameSpec &spec) { return spec.button.empty(); }),
              "every MM8ButtonFamily needs a row in kMM8ButtonFrameSpecs");

const GUIButtonFrameSpec &mm8ButtonFrameSpec(MM8ButtonFamily family) {
    return kMM8ButtonFrameSpecs[family];
}

void GUIButtonFrameSet::release() {
    up.reset();
    hover.reset();
    down.reset();
}

GUIButtonFrameSet loadMM8ButtonFrameSet(MM8ButtonFamily family) {
    const GUIButtonFrameSpec &spec = mm8ButtonFrameSpec(family);
    GUIButtonFrameSet result;
    if (spec.hasUp)
        result.up = assets->getImage_ColorKeyFromEnglishDLOD(spec.upName);
    if (spec.hasHover)
        result.hover = assets->getImage_ColorKeyFromEnglishDLOD(spec.hoverName);
    if (spec.hasDown)
        result.down = assets->getImage_ColorKeyFromEnglishDLOD(spec.downName);
    return result;
}
