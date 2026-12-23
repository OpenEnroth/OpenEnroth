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
     * @return                          Where the mouse is in interface units, see `inputUiTransform()`, or the middle of
     *                                  the 3D view with mouse look, where the crosshair is.
     */
    [[nodiscard]] Pointi position() const;

    /**
     * @param pixel                     Where a mouse event says the mouse is, in window pixels.
     */
    void setPixel(Pointi pixel) {
        _pixel = pixel;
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

    /**
     * Gives a left press at the mouse position to the active window's tree, see `activeGui()`, unless a movie plays
     * or the right button holds a popup or a message scroll.
     *
     * @param isDoubleClick             Whether the press is the second click of a double click.
     */
    void UI_OnMouseLeftClick(bool isDoubleClick);


    int field_8 = 0;
    bool _arrowCursor = 0;
    int bInitialized = 0;
    std::shared_ptr<GraphicsImage> cursor_img;
    uint16_t *pCursorBitmap_sysmem = nullptr;
    uint8_t *pCursorBitmap2_sysmem = nullptr;
    Pointi pickedItemOffset = {}; // Offset of the item's bitmap relative to cursor position, always non-positive.
    Pointi pCursorBitmapPos{};
    std::string cursor_name;
    Pointi _pixel; // Where the mouse is in the window.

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
