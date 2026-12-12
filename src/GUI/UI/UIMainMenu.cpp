#include "GUI/UI/UIMainMenu.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

#include "Engine/EngineGlobals.h"
#include "Engine/Localization.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"

#include "GUI/GUIButton.h"
#include "GUI/GUIFont.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/Widgets/FrameArt.h"
#include "GUI/Widgets/Widget.h"

#include "Io/Mouse.h"

/**
 * Sets every pixel of a mask that touches a pixel with the given value, in the four directions, to that value. Pixels
 * outside the image don't count.
 *
 * @param mask                          Mask to change, `width` pixels per row.
 * @param width                         Width of the mask.
 * @param value                         Value that spreads.
 */
static void spreadMask(std::vector<bool> *mask, int width, bool value) {
    int height = mask->size() / width;
    std::vector<bool> source = *mask;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            auto at = [&](int nx, int ny) {
                return source[ny * width + nx] == value;
            };
            bool touches = (x > 0 && at(x - 1, y)) || (x + 1 < width && at(x + 1, y)) ||
                           (y > 0 && at(x, y - 1)) || (y + 1 < height && at(x, y + 1));
            if (touches)
                (*mask)[y * width + x] = value;
        }
    }
}

static void dilateMask(std::vector<bool> *mask, int width) {
    spreadMask(mask, width, true);
}

static void erodeMask(std::vector<bool> *mask, int width) {
    spreadMask(mask, width, false);
}

/**
 * Cuts the sword with its buttons out of the title picture as its difference from the clean painting. A pixel that
 * the title only darkens is the sword's soft shadow and becomes translucent black.
 *
 * @param title                         The title picture with the sword.
 * @param painting                      The same painting without it, of the same size.
 * @return                              The sword over transparency, at the size of the title.
 */
static RgbaImage cutOutSword(RgbaImageView title, RgbaImageView painting) {
    int width = title.width();
    int height = title.height();
    std::vector<bool> differs(width * height);
    std::vector<bool> core(width * height);
    std::vector<float> darkening(width * height);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            Color t = title[y][x];
            Color c = painting[y][x];
            size_t i = y * width + x;
            differs[i] = t.r != c.r || t.g != c.g || t.b != c.b;
            float factor = std::clamp((t.r + t.g + t.b) / (c.r + c.g + c.b + 1e-3f), 0.0f, 1.0f);
            float error = std::max({std::abs(c.r * factor - t.r), std::abs(c.g * factor - t.g), std::abs(c.b * factor - t.b)});
            core[i] = error > 28; // Not explained by darkening alone.
            darkening[i] = factor;
        }
    }

    // Closes the gaps in the opaque part, so that its thin lines don't come out as shadow.
    for (int i = 0; i < 3; i++)
        dilateMask(&core, width);
    for (int i = 0; i < 3; i++)
        erodeMask(&core, width);

    RgbaImage result = RgbaImage::solid(Color(0, 0, 0, 0), width, height);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            size_t i = y * width + x;
            if (!differs[i])
                continue;
            if (core[i]) {
                result[y][x] = title[y][x];
                result[y][x].a = 255;
            } else {
                result[y][x] = Color(0, 0, 0, static_cast<uint8_t>((1.0f - darkening[i]) * 255));
            }
        }
    }
    return result;
}

static Recti opaqueBounds(RgbaImageView image) {
    int x0 = image.width(), y0 = image.height(), x1 = 0, y1 = 0;
    for (int y = 0; y < image.height(); y++) {
        for (int x = 0; x < image.width(); x++) {
            if (image[y][x].a == 0)
                continue;
            x0 = std::min(x0, x);
            y0 = std::min(y0, y);
            x1 = std::max(x1, x + 1);
            y1 = std::max(y1, y + 1);
        }
    }
    return x0 < x1 ? Recti(x0, y0, x1 - x0, y1 - y0) : Recti();
}

MainMenuGui::MainMenuGui(std::array<GUIButton *, 4> buttons, std::array<std::shared_ptr<GraphicsImage>, 4> hoverImages) {
    _title = assets->getIcon("title.pcx");
    _painting = assets->getIcon("mm6title.pcx");

    RgbaImage sword = cutOutSword(_title->rgba(), _painting->rgba());
    _swordRect = opaqueBounds(sword);
    _sword = GraphicsImage::Create(cropImage(sword, _swordRect));

    _swordBox.setMinSize(_swordRect.size());
    _swordBox.setMaxSize(_swordRect.size());

    // The buttons keep their vanilla places on the sword. The rows and columns around them are fixed spacers.
    _swordGrid.addChild(&_swordBox, 0, 0, 2 * buttons.size() + 1, 3);
    int left = buttons[0]->rect.x - _swordRect.x;
    _swordGrid.setColumn(0, {.minSize = left, .maxSize = left});
    _swordGrid.setColumn(2, {.minSize = 0, .maxSize = 0, .stretch = 1});
    int y = _swordRect.y;
    for (size_t i = 0; i < buttons.size(); i++) {
        int gap = buttons[i]->rect.y - y;
        _swordGrid.setRow(2 * i, {.minSize = gap, .maxSize = gap});
        y = buttons[i]->rect.y + buttons[i]->rect.h;

        _buttons[i].setButton(buttons[i]);
        _buttons[i].setHoverImage(hoverImages[i]);
        _swordGrid.addChild(&_buttons[i].box(), 2 * i + 1, 1);
        addWidget(&_buttons[i]);
    }
    _swordGrid.setRow(2 * buttons.size(), {.stretch = 1});

    root().addChild(&_swordGrid, 1, 1);
    root().setColumn(2, {.stretch = 1});
    root().setRow(2, {.stretch = 1});
}

MainMenuGui::~MainMenuGui() = default;

std::pair<Recti, float> MainMenuGui::paintingRect() const {
    const UiTransform &transform = render->uiTransform();
    Sizei window = render->GetPresentDimensions();
    Sizei title = _title->size();
    float factor = std::min(static_cast<float>(window.w) / title.w, static_cast<float>(window.h) / title.h);

    if (factor == 1.0f && transform.scale == 1.0f) {
        Pointi position((transform.size.w - title.w) / 2, (transform.size.h - title.h) / 2);
        return {transform.toPixels(Recti(position, title)), factor};
    }

    int w = static_cast<int>(std::lround(title.w * factor));
    int h = static_cast<int>(std::lround(title.h * factor));
    return {Recti((window.w - w) / 2, (window.h - h) / 2, w, h), factor};
}

void MainMenuGui::prepareLayout(Sizei size) {
    const UiTransform &transform = render->uiTransform();
    auto [rect, factor] = paintingRect();
    float centerX = rect.x + (_swordRect.x + _swordRect.w / 2.0f) * factor;
    float centerY = rect.y + (_swordRect.y + _swordRect.h / 2.0f) * factor;
    int left = std::max(0, static_cast<int>(std::lround((centerX - transform.origin.x) / transform.scale - _swordRect.w / 2.0f)));
    int top = std::max(0, static_cast<int>(std::lround((centerY - transform.origin.y) / transform.scale - _swordRect.h / 2.0f)));
    root().setColumn(0, {.minSize = left, .maxSize = left});
    root().setRow(0, {.minSize = top, .maxSize = top});
}

void MainMenuGui::draw() {
    const UiTransform &transform = render->uiTransform();
    auto [rect, factor] = paintingRect();
    if (factor == 1.0f && transform.scale == 1.0f) {
        Pointi position((transform.size.w - _title->width()) / 2, (transform.size.h - _title->height()) / 2);
        render->DrawQuad2D(_title, position);
    } else {
        render->DrawPainting(_painting, rect);
        render->DrawQuad2D(_sword, rootGeometry(&_swordBox).topLeft());
    }
    paint();
}

GUIWindow_MainMenu::GUIWindow_MainMenu() :
    GUIWindow(WINDOW_MAIN_MENU, {0, 0}, render->GetRenderDimensions()) {
    main_menu_background = assets->getIcon("title.pcx");

    ui_mainmenu_new = assets->getIcon("title_new");
    ui_mainmenu_load = assets->getIcon("title_load");
    ui_mainmenu_credits = assets->getIcon("title_cred");
    ui_mainmenu_exit = assets->getIcon("title_exit");

    pBtnNew = CreateButton("MainMenu_NewGame", {495, 172}, ui_mainmenu_new->size(), BUTTON_TYPE_NORMAL, 0,
                           UIMSG_MainMenu_ShowPartyCreationWnd, 0, INPUT_ACTION_NEW_GAME, "", {ui_mainmenu_new});
    pBtnLoad = CreateButton("MainMenu_LoadGame", {495, 227}, ui_mainmenu_load->size(), BUTTON_TYPE_NORMAL, 0,
                            UIMSG_MainMenu_ShowLoadWindow, 1, INPUT_ACTION_LOAD_GAME, "", {ui_mainmenu_load});
    pBtnCredits = CreateButton("MainMenu_Credits", {495, 282}, ui_mainmenu_credits->size(), BUTTON_TYPE_NORMAL, 0,
                               UIMSG_ShowCredits, 2, INPUT_ACTION_SHOW_CREDITS, "", {ui_mainmenu_credits});
    pBtnExit = CreateButton("MainMenu_ExitGame", {495, 337}, ui_mainmenu_exit->size(), BUTTON_TYPE_NORMAL, 0,
                            UIMSG_ExitToWindows, 3, INPUT_ACTION_EXIT_GAME, "", {ui_mainmenu_exit});

    _gui = std::make_unique<MainMenuGui>(std::array{pBtnNew, pBtnLoad, pBtnCredits, pBtnExit},
                                         std::array{ui_mainmenu_new, ui_mainmenu_load, ui_mainmenu_credits, ui_mainmenu_exit});
}

GUIWindow_MainMenu::~GUIWindow_MainMenu() {
    assets->evict(std::move(main_menu_background));
}

Gui *GUIWindow_MainMenu::gui() {
    return _gui.get();
}

void GUIWindow_MainMenu::Update() {
    if (Gui::active() == _gui.get()) {
        _gui->draw();
        return;
    }

    render->DrawQuad2D(main_menu_background, {0, 0});

    Pointi pt = mouse->position();

    std::shared_ptr<GraphicsImage> pTexture;
    for (GUIButton *pButton : vButtons) {
        if (pButton->Contains(pt.x, pt.y)) {
            auto pControlParam = pButton->msg_param;
            int pY = 0;
            switch (pControlParam) {  // backlight for buttons
                case 0:
                    pTexture = assets->getIcon("title_new");
                    pY = 172;
                    break;
                case 1:
                    pTexture = assets->getIcon("title_load");
                    pY = 227;
                    break;
                case 2:
                    pTexture = assets->getIcon("title_cred");
                    pY = 282;
                    break;
                case 3:
                    pTexture = assets->getIcon("title_exit");
                    pY = 337;
                    break;
            }
            render->DrawQuad2D(pTexture, {495, pY});
        }
    }
}

void GUIWindow_MainMenu::processMessage(UIMessageType message) {
    // Play the sound and change visual connected to the related button
    switch (message) {
    case UIMSG_MainMenu_ShowPartyCreationWnd:
        new OnButtonClick(pBtnNew->rect.topLeft(), { 0, 0 }, pBtnNew);
        break;
    case UIMSG_MainMenu_ShowLoadWindow:
        new OnButtonClick(pBtnLoad->rect.topLeft(), { 0, 0 }, pBtnLoad);
        break;
    case UIMSG_ShowCredits:
        new OnButtonClick(pBtnCredits->rect.topLeft(), { 0, 0 }, pBtnCredits);
        break;
    case UIMSG_ExitToWindows:
        new OnButtonClick(pBtnExit->rect.topLeft(), { 0, 0 }, pBtnExit);
        break;
    default:
        break;
    }
}
