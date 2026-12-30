#pragma once

#include <memory>
#include <string>

#include "Engine/Objects/ItemEnums.h"
#include "Engine/Pid.h"

#include "Library/Geometry/Point.h"
#include "Library/Platform/Interface/PlatformEnums.h"

class GraphicsImage;

namespace Io {
class Mouse {
 public:
    inline Mouse() : cursor_img(nullptr) {
        pCursorBitmap_sysmem = nullptr;
        pCursorBitmap2_sysmem = nullptr;
    }

    Pointi position() const;
    Pointi setPosition(Pointi position);
    /**
     * Moves the mouse pointer.
     * @param position                  Position in render coordinates to move mouse pointer to.
     */
    void warpMouse(Pointi position);

    void SetCursorBitmapFromItemID(ItemId uItemID);
    void SetCurrentCursorBitmap();
    void SetCursorImage(std::string_view name);
    void ClearCursor();
    void AllocCursorSystemMem();
    void *DoAllocCursorMem();
    void Initialize();
    void DrawCursor();
    void DrawPickedItem();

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
    Pointi _position;

    enum class MouseLookState { Disabled, Enabled, Suspended };
    using enum MouseLookState;
    void SetMouseLook(MouseLookState look);
    void ToggleMouseLook();
    void DoMouseLook(Pointf relChange);
    void RestoreMouseLook();

    /**
     * @param key                       Key to check.
     * @return                          Whether the key belongs to the gamepad's right stick while that turns the camera
     *                                  in mouse look, and so does nothing else.
     */
    bool turnsCamera(PlatformKey key) const;

    MouseLookState _mouseLook = MouseLookState::Disabled;

 private:
    float _mouseLookRemainderX = 0.0f;
    float _mouseLookRemainderY = 0.0f;
};
} // namespace Io

extern std::shared_ptr<Io::Mouse> mouse;
