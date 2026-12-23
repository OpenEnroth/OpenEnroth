#pragma once

#include <array>
#include <memory>

#include "Engine/Spells/SpellEnums.h"

#include "Utility/Segment.h"

#include "GUI/GUIWindow.h"

class Character;

class GUIWindow_Spellbook : public GUIWindow {
 public:
    GUIWindow_Spellbook();
    virtual ~GUIWindow_Spellbook();

    virtual void Update() override;

    void openSpellbookPage(MagicSchool page);

    /** @return                          Picture drawn as the background of the page, null if it did not load. */
    const GraphicsImage *pageBackground(MagicSchool page) const { return ui_spellbook_school_backgrounds[page].get(); }

 protected:
    void loadSpellbook();
    void openSpellbook();
    void initializeTextures();
    void drawCurrentSchoolBackground();
    void onCloseSpellBook();
    void onCloseSpellBookPage();

    std::shared_ptr<GraphicsImage> ui_spellbook_btn_quckspell;
    std::shared_ptr<GraphicsImage> ui_spellbook_btn_quckspell_click;
    std::shared_ptr<GraphicsImage> ui_spellbook_btn_close;
    std::shared_ptr<GraphicsImage> ui_spellbook_btn_close_click;
    // Real MM8 art ("stssu", icons.lod) for the 3rd left-edge icon slot between Quick
    // Spell and Close - drawn decoratively only, its function is unconfirmed (see initializeTextures()).
    std::shared_ptr<GraphicsImage> ui_spellbook_unconfirmed_icon;

    IndexedArray<std::shared_ptr<GraphicsImage>, MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST_RACIAL> ui_spellbook_school_backgrounds;
    IndexedArray<std::array<std::shared_ptr<GraphicsImage>, 2>, MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST_RACIAL> ui_spellbook_school_tabs;

    std::array<std::shared_ptr<GraphicsImage>, 12> SBPageCSpellsTextureList;
    std::array<std::shared_ptr<GraphicsImage>, 12> SBPageSSpellsTextureList;
};

extern SpellId spellbookSelectedSpell;

/**
 * @return                              Pages a spell book of the running game can hold. MM8 adds the three racial
 *                                      pages to the nine schools.
 */
Segment<MagicSchool> spellbookPages();

/**
 * @param character                     Owner of a spell book.
 * @param page                          A page from `spellbookPages`.
 * @return                              Whether the character's book has the page.
 */
bool characterHasSpellbookPage(const Character &character, MagicSchool page);
