#pragma once

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>

#include "GUI/GUIEnums.h"
#include "GUI/UI/Popups/PopupSource.h"
#include "GUI/Widgets/GridWidget.h"
#include "GUI/Widgets/Shortcut.h"

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"
#include "Library/Signals/SignalEndpoint.h"

class Renderer;
class PlatformWheelEvent;

/**
 * Size of vanilla's screen in art pixels, the smallest window that a screen has to fit at a scale of 1.
 */
inline constexpr Sizei LEGACY_SCREEN_SIZE = {640, 480};

/**
 * The scales of the interface, see `Gui::setScale()`.
 */
inline constexpr std::array<float, 7> GUI_SCALES = {1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 3.0f, 4.0f};

/**
 * Those of them that show the art in whole pixels, for a screen that draws in vanilla's coordinates.
 */
inline constexpr std::array<float, 4> GUI_WHOLE_SCALES = {1.0f, 2.0f, 3.0f, 4.0f};

/**
 * Screen of the game. It isn't a widget, it owns widgets and the screen's logic.
 *
 * Resetting the `ScreenPtr` that owns a screen closes it, see `close()`. That is safe in the screen's own handlers.
 *
 * A screen puts its `page()` into the tree of `gui()`, and more pages when its widgets go to more than one place.
 */
class Screen : public SignalEndpoint {
 public:
    Screen();
    virtual ~Screen() override;

    /**
     * @param widget                    Any widget.
     * @return                          The screen that the widget is the `page()` of, or null when it isn't one.
     */
    [[nodiscard]] static Screen *forPage(Widget *widget);

    /**
     * @return                          Page that stands for the screen: it takes input and is drawn with it. The
     *                                  screen's shortcuts belong to it.
     */
    [[nodiscard]] GridWidget *page() {
        return &_page;
    }

    [[nodiscard]] const GridWidget *page() const {
        return &_page;
    }

    /**
     * @return                          What `currentScreenType()` says while the screen is on top, or none for a screen
     *                                  that counts as the screen under it.
     */
    [[nodiscard]] std::optional<ScreenType> screenType() const {
        return _screenType;
    }

    /**
     * @return                          Whether the mouse cursor shows while the screen fills the interface.
     */
    [[nodiscard]] bool showsCursor() const {
        return _showsCursor;
    }

    /**
     * Brings the screen's widgets up to date with the game, see `Gui::updating()`. What can't change while the
     * screen is open belongs in the constructor. A screen that's hidden, or under one that fills the interface, isn't
     * updated.
     */
    virtual void updateWidgets() {}

    /**
     * @return                          What the status bar tells the player to do while the screen is on top, in place
     *                                  of the status, or nothing.
     */
    [[nodiscard]] virtual std::optional<std::string> statusPrompt() const {
        return std::nullopt;
    }

    /**
     * Paints what's under the widgets of `page()`.
     *
     * @param renderer                  Renderer to draw with.
     */
    virtual void paint(Renderer *renderer) {}

    /**
     * @param event                     Turn of the mouse wheel over `page()` that no widget took.
     * @return                          Whether the screen takes it.
     */
    virtual bool wheelEvent(const PlatformWheelEvent *event) {
        return false;
    }

    /**
     * @param point                     Point in window pixels, over `page()`, where no widget of it has a popup.
     * @return                          What the popup for a right press there is about, see `PopupSource`.
     */
    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) {
        return std::nullopt;
    }

    /**
     * Does what Escape does in the screen, like closing it. The screen's exit button calls it too.
     */
    virtual void escape() {}

    /**
     * Takes the screen's pages out of the interface, and gives the screen to `Gui::deleteLater()`. Only its owner calls
     * it, see `ScreenPtr`. A screen that has more to do when it closes overrides it, and calls this one too.
     */
    virtual void close();

 protected:
    /**
     * Puts `page()` over everything else, for a screen that fills the interface. While the screen is shown, the scale
     * is chosen for it.
     *
     * @param scales                    Scales that the screen can have, see `Gui::setScale()`.
     */
    void showAsRootPage(std::span<const float> scales = GUI_SCALES);

    void setScreenType(ScreenType type) {
        _screenType = type;
    }

    void setShowsCursor(bool shows) {
        _showsCursor = shows;
    }

    /**
     * Calls `escape()` when Escape is pressed and no widget with the focus uses it, while `page()` is live.
     */
    void takeEscape();

    /**
     * Takes one of the screen's widgets out of the container it's in, if any, for `close()`.
     *
     * @param widget                    Widget to take out.
     */
    static void takeOut(Widget *widget);

 private:
    class Page : public GridWidget, public PopupSource {
     public:
        explicit Page(Screen *screen) : _screen(screen) {}

        [[nodiscard]] Screen *screen() const {
            return _screen;
        }

        [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override {
            return _screen->popupSubjectAt(point);
        }

     protected:
        virtual void paint(Renderer *renderer) override;
        virtual void paintBackground(Renderer *renderer) override {
            _screen->paint(renderer);
        }
        virtual bool wheelEvent(const PlatformWheelEvent *event) override {
            return _screen->wheelEvent(event);
        }

     private:
        Screen *_screen;
    };

    std::optional<ScreenType> _screenType;
    bool _showsCursor = true;
    Page _page{this};
    Shortcut _escape{&_page};
};

/**
 * Deleter of the screens' owners, which closes the screen, see `Screen::close()`.
 */
struct ScreenDeleter {
    ScreenDeleter() = default;

    template<class T>
    ScreenDeleter(std::default_delete<T>) {} // NOLINT: intentionally implicit, for `std::make_unique()`.

    void operator()(Screen *screen) const;
};

/**
 * Owner of a screen, see `ScreenDeleter`.
 */
template<class T>
using ScreenPtr = std::unique_ptr<T, ScreenDeleter>;

/**
 * @return                              The topmost screen whose page takes input, see `Gui::isLive()`, or null.
 */
[[nodiscard]] Screen *activeScreen();

/**
 * @return                              The screen that fills the interface now, see `Screen::showAsRootPage()`, or
 *                                      null.
 */
[[nodiscard]] Screen *baseScreen();

/**
 * @return                              Type of the topmost screen that shows and has one, see
 *                                      `Screen::screenType()`, or `SCREEN_VIDEO` when there is none, like at
 *                                      startup.
 */
[[nodiscard]] ScreenType currentScreenType();

/**
 * Calls `escape()` of the active screen, see `activeScreen()`, for game code that closes whatever is on top.
 */
void escapeTopScreen();
