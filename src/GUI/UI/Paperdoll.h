#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string_view>

#include "Engine/HitMap.h"
#include "Engine/Objects/Inventory.h"
#include "Engine/Objects/ItemEnums.h"

#include "GUI/UI/Popups/PopupSource.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"

#include "Library/Signals/Signal.h"

class Character;
class GraphicsImage;

/**
 * A character's paperdoll: the doll in its equipment, or the ring view, the close-up of its hands with the rings, the
 * amulet and the gauntlets. The widget is the doll's background picture, and it tells what's at a point the way it was
 * last drawn. Clicks go to a button over it, `clickArea()`, and come out of `leftClicked()`. A right press there uses the
 * potion or the reagent that the party holds on the item at the point, see `useHeldItemOn()`, or opens the item's popup.
 */
class Paperdoll : public Widget {
 public:
    Paperdoll();
    virtual ~Paperdoll() override;

    /**
     * Puts the paperdoll under the frame of a window's right column, and its click area over the frame. Call after
     * `CharacterUI_LoadPaperdollTextures()`.
     *
     * @param columnWindow              The window's panel under the column's frame.
     * @param columnTop                 The window's panel at the top of the column.
     * @param clickId                   Id of the click area, for tests.
     */
    void addTo(CanvasPanel *columnWindow, CanvasPanel *columnTop, std::string_view clickId);

    [[nodiscard]] Button *clickArea() {
        return &_clickArea;
    }

    /**
     * @return                          Signal of a left click on the click area, with the mouse position in art pixels
     *                                  from the widget's top left corner, the slot at it, see `slotAt()`, and whether
     *                                  the ring view shows.
     */
    [[nodiscard]] SignalView<Pointi, ItemSlot, bool> leftClicked() {
        return _leftClicked.view();
    }

    /**
     * @param character                 Character whose paperdoll to draw.
     */
    void setCharacter(Character *character) {
        _character = character;
    }

    /**
     * @param shown                     Whether to show the ring view, the close-up of the hands.
     */
    void setRingViewShown(bool shown) {
        _ringViewShown = shown;
    }
    [[nodiscard]] bool isRingViewShown() const {
        return _ringViewShown;
    }

    /**
     * @return                          Mouse position in art pixels from the widget's top left corner.
     */
    [[nodiscard]] Pointi mousePoint() const;

    /**
     * @param point                     Point in art pixels from the widget's top left corner.
     * @return                          Slot of the equipped item drawn at the point. On the close-up of the hands it's
     *                                  the slot of the ring, amulet or gauntlets cell at the point, empty or not.
     *                                  `ITEM_SLOT_INVALID` when there's none.
     */
    [[nodiscard]] ItemSlot slotAt(Pointi point) const;

    /**
     * @param point                     Point in art pixels from the widget's top left corner.
     * @return                          Whether the point is over the doll's left hand, where a dagger or a sword
     *                                  dropped on the doll goes into the off hand.
     */
    [[nodiscard]] static bool isOverOffHand(Pointi point);

    virtual void paint(Renderer *renderer) override;

 private:
    class ClickArea : public Button, public PopupSource {
     public:
        explicit ClickArea(Paperdoll *paperdoll) : _paperdoll(paperdoll) {}

        [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;
        virtual bool mousePressEvent(const PlatformMouseEvent *event) override;

     private:
        Paperdoll *_paperdoll;
    };

    /**
     * @param point                     Point in window pixels.
     * @return                          The equipped item at the point, if any.
     */
    [[nodiscard]] InventoryEntry entryAt(Pointi point) const;

 private:
    Character *_character = nullptr;
    bool _ringViewShown = false;
    HitMap<int> _hitMap; // Inventory indices of the items on the doll, in art pixels from the widget's top left corner.
    ClickArea _clickArea{this};
    Signal<Pointi, ItemSlot, bool> _leftClicked{this};
};

void CharacterUI_LoadPaperdollTextures();

/**
 * Prepare textures of character doll with wetsuit on.
 *
 * @param characterIndex                0-based index of the character.
 * @offset 0x43EF2B
 */
void WetsuitOn(int characterIndex);

/**
 * Prepare textures of character doll with wetsuit off.
 *
 * @param characterIndex                0-based index of the character.
 * @offset 0x43F0BD
 */
void WetsuitOff(int characterIndex);
