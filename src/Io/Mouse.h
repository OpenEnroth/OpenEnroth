#pragma once

#include <memory>
#include <string>

#include "Engine/Objects/ItemEnums.h"
#include "Engine/Pid.h"

#include "Library/Geometry/Point.h"

class GraphicsImage;

namespace Io {
class Mouse {
 public:
    /**
     * @return                          Where the mouse is in window pixels, or the middle of the 3D view with mouse
     *                                  look, where the crosshair is.
     */
    [[nodiscard]] Pointi position() const;

    /**
     * @param position                  Where a mouse event says the mouse is, in window pixels.
     */
    void setPosition(Pointi position) {
        _position = position;
    }

    void SetCursorBitmapFromItemID(ItemId uItemID);
    void SetCursorImage(std::string_view name);
    void Initialize();

    /**
     * Suspends mouse look while a screen, a scroll or an overlay is open over the world, and turns it on again after.
     */
    void updateMouseLook();
    void DrawCursor();
    void DrawPickedItem();

    bool bInitialized = false;
    std::shared_ptr<GraphicsImage> cursor_img;
    Pointi pickedItemOffset = {}; // Offset of the item's bitmap relative to cursor position in art pixels, always non-positive.
    std::string cursor_name;
    Pointi _position; // Of the last mouse event.

    enum class MouseLookState { Disabled, Enabled, Suspended };
    using enum MouseLookState;
    void SetMouseLook(MouseLookState look);
    void ToggleMouseLook();
    void DoMouseLook(Pointf relChange);
    void RestoreMouseLook();
    MouseLookState _mouseLook = MouseLookState::Disabled;

 private:
    float _mouseLookRemainderX = 0.0f;
    float _mouseLookRemainderY = 0.0f;
};
} // namespace Io

extern std::shared_ptr<Io::Mouse> mouse;
