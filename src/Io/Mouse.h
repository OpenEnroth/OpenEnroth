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
    inline Mouse() : cursor_img(nullptr) {
        pCursorBitmap_sysmem = nullptr;
        pCursorBitmap2_sysmem = nullptr;
    }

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
    void SetCurrentCursorBitmap();
    void SetCursorImage(std::string_view name);
    void ClearCursor();
    void AllocCursorSystemMem();
    void *DoAllocCursorMem();
    void Initialize();
    void DrawCursor();
    void DrawPickedItem();


    int field_8 = 0;
    bool _arrowCursor = 0;
    int bInitialized = 0;
    std::shared_ptr<GraphicsImage> cursor_img;
    uint16_t *pCursorBitmap_sysmem = nullptr;
    uint8_t *pCursorBitmap2_sysmem = nullptr;
    Pointi pickedItemOffset = {}; // Offset of the item's bitmap relative to cursor position in art pixels, always non-positive.
    Pointi pCursorBitmapPos{};
    std::string cursor_name;
    Pointi _position; // Of the last mouse event.

    enum class MouseLookState { Disabled, Enabled, Suspended };
    using enum MouseLookState;
    void SetMouseLook(MouseLookState look);
    void ToggleMouseLook();
    void DoMouseLook(Pointi relChange);
    void RestoreMouseLook();
    MouseLookState _mouseLook = MouseLookState::Disabled;
};
}  // namespace Io

extern std::shared_ptr<Io::Mouse> mouse;
