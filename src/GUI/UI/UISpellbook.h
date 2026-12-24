#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Engine/Spells/SpellEnums.h"

#include "GUI/UI/GameScreen/ScreenHotkeys.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/ListItemButton.h"
#include "GUI/Widgets/ListPanel.h"

#include "Library/Signals/Signal.h"

/**
 * List of the spells on a page of the spellbook. While it has the focus, the key that makes the next character active on
 * other screens is for turning the page.
 */
class SpellbookPage : public ListPanel {
 public:
    /**
     * @return                          Signal for a press of that key.
     */
    [[nodiscard]] SignalView<> turned() {
        return _turned.view();
    }

 protected:
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;

 private:
    Signal<> _turned{this};
};

/**
 * The active character's spellbook over the 3D view, a page per magic school, with the buttons that set the quick
 * spell and close the book over the four buttons of the right column.
 *
 * Up and down go through the spells of the open page and click each one they get to. Left and right go nowhere and
 * click the same spell again, which casts it if it's selected. The keys start from the page's first spell, and a click
 * with the mouse doesn't change which spell they go on from.
 */
class GUIWindow_Spellbook : public GameScreenOverlay {
 public:
    GUIWindow_Spellbook();
    virtual ~GUIWindow_Spellbook() override;

    virtual void close() override;

    /**
     * Closes the spellbook.
     */
    virtual void escape() override;

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

    /**
     * @return                          The spell selected on the open page, which a click on its icon casts, or
     *                                  `SPELL_NONE`.
     */
    [[nodiscard]] SpellId selectedSpell() const {
        return _selectedSpell;
    }

 protected:
    /**
     * @param point                     Point in window pixels.
     * @return                          The spell whose icon takes the mouse at the point, or `SPELL_NONE`.
     */
    [[nodiscard]] SpellId spellAt(Pointi point);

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
    void openSchool(MagicSchool school);

    /**
     * Opens the page of the next school the active character can open, or of the previous one while the key that
     * cycles back is held.
     */
    void cyclePage();

    /**
     * Selects a spell of the open page, or closes the book and casts the spell if it's selected already.
     *
     * @param spell                     Spell of the clicked icon.
     */
    void selectSpell(SpellId spell);

    void installOrRemoveQuickSpell();
    void setSelectedSpell(SpellId spell);

    /**
     * @return                          Status bar text of the button that sets or removes the quick spell.
     */
    [[nodiscard]] std::string quickSpellHint() const;

 private:
    SpellId _selectedSpell = SPELL_NONE;
    SpellbookPage _page; // With an item for each of `_spells`.
    CanvasPanel _icons; // In `_page`, with the buttons at the places on the page's painting.
    std::vector<std::pair<SpellId, std::unique_ptr<ListItemButton>>> _spells; // Of the open page, on `_icons`.
    IndexedArray<std::unique_ptr<Button>, MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST> _schools; // Null for a school the character doesn't have.
    Button _quickSpell;
    Button _close;
    ScreenHotkeys _screenHotkeys{columnPage()};
};
