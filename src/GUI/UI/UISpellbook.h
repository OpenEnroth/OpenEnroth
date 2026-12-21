#pragma once

#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Engine/Spells/SpellEnums.h"

#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"

/**
 * The active character's spellbook over the 3D view, a page per magic school, with the buttons that set the quick
 * spell and close the book over the four buttons of the right column.
 */
class GUIWindow_Spellbook : public GameScreenOverlay {
 public:
    GUIWindow_Spellbook();
    virtual ~GUIWindow_Spellbook() override;

    /**
     * @return                          The spell whose icon is under the mouse, or `SPELL_NONE`.
     */
    [[nodiscard]] SpellId hoveredSpell() const;

    /**
     * @return                          The spell selected on the open page, which a click on its icon casts, or
     *                                  `SPELL_NONE`.
     */
    [[nodiscard]] SpellId selectedSpell() const {
        return _selectedSpell;
    }

 protected:
    void loadSpellbook();
    void openSpellbook();
    void initializeTextures();
    void onCloseSpellBook();
    void onCloseSpellBookPage();

    std::shared_ptr<GraphicsImage> ui_spellbook_btn_quckspell;
    std::shared_ptr<GraphicsImage> ui_spellbook_btn_quckspell_click;
    std::shared_ptr<GraphicsImage> ui_spellbook_btn_close;
    std::shared_ptr<GraphicsImage> ui_spellbook_btn_close_click;

    IndexedArray<std::shared_ptr<GraphicsImage>, MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST> ui_spellbook_school_backgrounds;
    IndexedArray<std::array<std::shared_ptr<GraphicsImage>, 2>, MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST> ui_spellbook_school_tabs;

    std::array<std::shared_ptr<GraphicsImage>, 12> SBPageCSpellsTextureList;
    std::array<std::shared_ptr<GraphicsImage>, 12> SBPageSSpellsTextureList;

 private:
    void openSpellbookPage(MagicSchool page);

    /**
     * Opens the page of a school, unless it's open already or the party is moving in turn-based mode.
     *
     * @param school                    School of the clicked tab.
     */
    void openSchool(MagicSchool school);

    /**
     * Opens the page of the next school the active character can open, or of the previous one while the key that
     * cycles back is held.
     */
    void cyclePage();

    /**
     * Selects a spell of the open page, or closes the book and casts the spell in the next frame if it's selected
     * already.
     *
     * @param spell                     Spell of the clicked icon.
     */
    void selectSpell(SpellId spell);

    /**
     * Makes the selected spell the active character's quick spell, or removes the quick spell if it's selected or
     * nothing is.
     */
    void installOrRemoveQuickSpell();

    /**
     * @param spell                     Spell to select on the open page, or `SPELL_NONE`. Its icon shows selected.
     */
    void setSelectedSpell(SpellId spell);

    /**
     * @return                          Status bar text of the button that sets or removes the quick spell.
     */
    [[nodiscard]] std::string quickSpellHint() const;

 private:
    SpellId _selectedSpell = SPELL_NONE;
    std::vector<std::pair<SpellId, std::unique_ptr<Button>>> _spells; // Of the open page.
    Button _nextPage; // Only a hotkey.
    IndexedArray<std::unique_ptr<Button>, MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST> _schools; // Null for a school the character doesn't have.
    Button _quickSpell;
    Button _close;
};
