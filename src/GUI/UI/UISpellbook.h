#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Engine/Spells/SpellEnums.h"

#include "GUI/UI/GameScreen/SharedHotkeys.h"
#include "GUI/UI/GameScreen/GameScreenOverlay.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/ListItemButton.h"
#include "GUI/Widgets/ListPanel.h"

#include "Library/Signals/Signal.h"
#include "Library/Geometry/Point.h"

#include "Utility/IndexedArray.h"

/**
 * List of the spells on a page of the spellbook, whose current item is the selected spell. While it has the focus, the
 * key that makes the next character active on other screens is for turning the page.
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
    Signal<> _turned;
};

/**
 * The active character's spellbook over the 3D view, a page per magic school, with the buttons that set the quick
 * spell and close the book over the four buttons of the right column.
 *
 * The arrow keys go through the spells of the open page and select them. The select key casts the selected spell, and
 * so does a click on it. A click on another spell selects that one.
 */
class SpellbookScreen : public GameScreenOverlay {
 public:
    SpellbookScreen();
    virtual ~SpellbookScreen() override;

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
    [[nodiscard]] SpellId selectedSpell() const;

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
     * @param index                     Index of the clicked spell in `_spells`.
     */
    void clickSpell(int index);

    void installOrRemoveQuickSpell();

    /**
     * Shows which spell of the open page is the selected one.
     */
    void updateSpellImages();

    /**
     * @return                          Status bar text of the button that sets or removes the quick spell.
     */
    [[nodiscard]] std::string quickSpellHint() const;

 private:
    SpellbookPage _page; // With an item for each of `_spells`.
    CanvasPanel _lower;
    CanvasPanel _icons; // In `_page`, with the buttons at the places on the page's painting.
    std::vector<std::pair<SpellId, std::unique_ptr<ListItemButton>>> _spells; // Of the open page, on `_icons`.
    IndexedArray<std::unique_ptr<Button>, MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST> _schools; // Null for a school the character doesn't have.
    Button _quickSpell;
    Button _close;
    SharedHotkeys _sharedHotkeys{columnPage()};
};
