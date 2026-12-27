#include "Mouse.h"

#include <memory>

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Party.h"
#include "Engine/AssetsManager.h"

#include "GUI/ProgramGui.h"
#include "GUI/Screens/OpenScreens.h"
#include "GUI/Toolkit/Gui.h"
#include "GUI/Widgets/PopupFilter.h"

#include "Library/Color/ColorTable.h"
#include "Library/Layout/ArtScale.h"
#include "Library/Logger/Logger.h"
#include "Library/Platform/Application/PlatformApplication.h"

#include "GamepadKeyFilter.h"

std::shared_ptr<Io::Mouse> mouse = nullptr;

Pointi Io::Mouse::position() const {
    return _mouseLook == MouseLookState::Enabled ? pViewport.center() : _position;
}

/**
 * @param image                         Cursor image.
 * @param center                        Window pixel that the image goes over.
 */
static void drawCenteredCursor(const std::shared_ptr<GraphicsImage> &image, Pointi center) {
    ArtScale art = {center, gui()->scaleFactor()};
    render->DrawQuad2D(image, art.rect(Pointi(-image->width() / 2, -image->height() / 2), image->size()));
}

void Io::Mouse::SetCursorBitmapFromItemID(ItemId uItemID) {
    SetCursorImage(pItemTable->items[uItemID].iconName);
}

void Io::Mouse::SetCursorImage(std::string_view name) {
    if (!this->bInitialized)
        return;

    if (this->cursor_name != name)
        this->cursor_name = name;

    if (name == "MICON1" && !engine->config->graphics.AlwaysCustomCursor.value()) { // Arrow cursor.
        platform->setCursorShown(true);
        this->cursor_img = nullptr;
    } else { // Cursor is item or another bitmap.
        this->cursor_img = assets->getIcon(name);
    }
}

void Io::Mouse::Initialize() {
    this->bInitialized = true;

    SetCursorImage("MICON3");
    SetCursorImage("MICON2");
    SetCursorImage("MICON1");

    if (engine->config->settings.MouseLookEnabled.value())
        _mouseLook = MouseLookState::Suspended; // The first frame of the game turns it on.
}

void Io::Mouse::updateMouseLook() {
    bool isReadingScroll = popupFilter()->popup() && !popupFilter()->isHeld();
    if (activeScreen() == pPrimaryWindow.get() && !isReadingScroll && !engine->isOverlayOpen()) {
        RestoreMouseLook();
    } else {
        SetMouseLook(Suspended);
    }
}

void Io::Mouse::DrawCursor() {
    // for party held item
    if (pParty->pPickedItem.itemId != ITEM_NULL) {
        render->EndTextNew(); // The held item goes over the text drawn so far.
        DrawPickedItem();
        // TODO(pskelton): consider this in future - hide cursor when holding item
        platform->setCursorShown(!engine->config->graphics.AlwaysCustomCursor.value() && _mouseLook != MouseLookState::Enabled);
    } else {
        // for other cursor img ie target mouse
        if (this->cursor_img) {
            platform->setCursorShown(false);
            drawCenteredCursor(this->cursor_img, position());
        } else if (_mouseLook == MouseLookState::Enabled) {
            platform->setCursorShown(false);
            drawCenteredCursor(assets->getIcon("MICON2"), pViewport.center());
        } else {
            platform->setCursorShown(true);
        }
    }
}

void Io::Mouse::DrawPickedItem() {
    if (pParty->pPickedItem.itemId == ITEM_NULL)
        return;

    std::shared_ptr<GraphicsImage> pTexture = assets->getIcon(pParty->pPickedItem.GetIconName());
    if (!pTexture) return;

    ArtScale art = {position(), gui()->scaleFactor()};
    Recti drawRect = art.rect(pickedItemOffset, pTexture->size());

    if (pParty->pPickedItem.IsBroken()) {
        render->DrawQuad2D(pTexture, drawRect, colorTable.Red);
    } else if (!pParty->pPickedItem.IsIdentified()) {
        render->DrawQuad2D(pTexture, drawRect, colorTable.Green);
    } else {
        render->DrawQuad2D(pTexture, drawRect);
    }
}

void Io::Mouse::SetMouseLook(MouseLookState look) {
    if (look == MouseLookState::Suspended && _mouseLook == MouseLookState::Disabled) return;

    if (_mouseLook != look) {
        _position = pViewport.center();
        window->warpMouse(_position);
        window->setMouseRelative(look == MouseLookState::Enabled);
        _mouseLookRemainderX = 0.0f;
        _mouseLookRemainderY = 0.0f;
        _mouseLook = look;
        auto *gamepadFilter = application->component<GamepadKeyFilter>();
        if (look == MouseLookState::Suspended)
            gamepadFilter->ignorePushedRightStick(); // The player turned the camera with it, and as a key it would skip a movie.
        gamepadFilter->setRightStickTurnsCamera(look == MouseLookState::Enabled);
    }
}

void Io::Mouse::ToggleMouseLook() {
    // Toggle between enabled and disabled - suspended is treated as enabled
    if (_mouseLook == MouseLookState::Disabled) {
        SetMouseLook(MouseLookState::Enabled);
    } else {
        SetMouseLook(MouseLookState::Disabled);
    }
    engine->config->settings.MouseLookEnabled.setValue(_mouseLook == MouseLookState::Enabled);
}

void Io::Mouse::DoMouseLook(Pointf relChange) {
    if (_mouseLook != MouseLookState::Enabled)
        return;

    float modX = relChange.x * engine->config->settings.MouseLookSensitivity.value() + _mouseLookRemainderX;
    float modY = relChange.y * engine->config->settings.MouseLookSensitivity.value() + _mouseLookRemainderY;
    int deltaX = static_cast<int>(modX);
    int deltaY = static_cast<int>(modY);
    _mouseLookRemainderX = modX - deltaX;
    _mouseLookRemainderY = modY - deltaY;

    // TODO(captainurist): Make view pitch and yaw floats, the remainders won't be needed then.
    pParty->_viewPitch -= deltaY;
    pParty->_viewPitch = std::clamp(pParty->_viewPitch, -320, 320);
    pParty->_viewYaw -= deltaX;
    pParty->_viewYaw &= TrigLUT.uDoublePiMask;
}

void Io::Mouse::RestoreMouseLook() {
    if (_mouseLook == MouseLookState::Suspended)
        SetMouseLook(MouseLookState::Enabled);
}
