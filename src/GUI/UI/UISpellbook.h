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

    virtual void Update() override;

    /**
     * @return                          The spell whose icon is under the mouse, or `SPELL_NONE`.
     */
    [[nodiscard]] SpellId hoveredSpell() const;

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
     * Opens the page of the next school the active character can open, or of the previous one while the key that
     * cycles back is held.
     */
    void openNextPage();

    /**
     * @return                          Status bar text of the button that sets or removes the quick spell.
     */
    [[nodiscard]] static std::string quickSpellHint();

 private:
    std::vector<std::pair<SpellId, std::unique_ptr<Button>>> _spells; // Of the open page.
    Button _nextPage; // Only a hotkey.
    std::vector<std::pair<MagicSchool, std::unique_ptr<Button>>> _schools;
    Button _quickSpell;
    Button _close;
};

extern SpellId spellbookSelectedSpell;
