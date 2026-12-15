#include <array>
#include <memory>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Engine.h"
#include "Engine/Timer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Renderer/UiTransform.h"

#include "GUI/GUIFont.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/UI/UIRest.h"

#include "Media/Audio/AudioPlayer.h"

std::shared_ptr<GraphicsImage> rest_ui_btn_4;
std::shared_ptr<GraphicsImage> rest_ui_btn_exit;
std::shared_ptr<GraphicsImage> rest_ui_btn_3;
std::shared_ptr<GraphicsImage> rest_ui_btn_1;
std::shared_ptr<GraphicsImage> rest_ui_btn_2;
std::shared_ptr<GraphicsImage> rest_ui_restmain;

std::shared_ptr<GraphicsImage> rest_ui_sky_frame_current;

int foodRequiredToRest;
Duration remainingRestTime;
RestType currentRestType;

static void prepareToLoadRestUI() {
    if (current_screen_type != SCREEN_GAME) {
        pGUIWindow_CurrentMenu = nullptr;
        current_screen_type = SCREEN_GAME;
    }
    gameTimer->setPaused(true);
    if (currentRestType != REST_HEAL) {
        gameScreen()->restButton().showPressed();
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    }
    remainingRestTime = Duration();
    currentRestType = REST_NONE;
}

static void calculateRequiredFood() {
    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        foodRequiredToRest = pOutdoor->getNumFoodRequiredToRestInCurrentPos(pParty->pos);
    } else {
        foodRequiredToRest = 2;
    }

    if (PartyHasDragon())
        ++foodRequiredToRest;

    if (CheckHiredNPCSpeciality(NPC_PROFESSION_PORTER))
        --foodRequiredToRest;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_QUARTER_MASTER))
        foodRequiredToRest -= 2;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_GYPSY))
        --foodRequiredToRest;
    if (foodRequiredToRest < 1)
        foodRequiredToRest = 1;
    if (engine->_currentLoadedMapId == MAP_CASTLE_HARMONDALE && pParty->_questBits[QBIT_HARMONDALE_REBUILT])
        foodRequiredToRest = 0;
}

GUIWindow_Rest::GUIWindow_Rest() : GameScreenOverlay(WINDOW_REST, CHARACTERS_INACTIVE) {
    prepareToLoadRestUI();
    calculateRequiredFood();
    current_screen_type = SCREEN_REST;

    hourglassLoopTimer = 0_ticks;

    rest_ui_restmain = assets->getIcon("restmain");
    rest_ui_btn_1 = assets->getIcon("restb1");
    rest_ui_btn_2 = assets->getIcon("restb2");
    rest_ui_btn_3 = assets->getIcon("restb3");
    rest_ui_btn_4 = assets->getIcon("restb4");
    rest_ui_btn_exit = assets->getIcon("restexit");

    OutdoorLocation::LoadActualSkyFrame();

    view().setBackground(rest_ui_restmain);
    view().addChild(&_sky, {8, 18});
    view().addChild(&_hourglass, {259, 151});

    struct Spec {
        Button *button;
        std::string_view id;
        Pointi position;
        Sizei size;
        UIMessageType message;
        InputAction action;
        std::shared_ptr<GraphicsImage> pressed;
    };
    for (const Spec &spec : {Spec{&_exit, "Rest_Exit", {272, 289}, {154, 37}, UIMSG_ExitRest, INPUT_ACTION_INVALID, rest_ui_btn_exit},
                             Spec{&_restAndHeal, "Rest_RestAndHeal", {16, 146}, {225, 37}, UIMSG_Rest8Hour, INPUT_ACTION_REST_HEAL, nullptr},
                             Spec{&_waitUntilDawn, "Rest_WaitTillDawn", {53, 224}, {154, 33}, UIMSG_WaitTillDawn, INPUT_ACTION_REST_WAIT_TILL_DAWN, rest_ui_btn_1},
                             Spec{&_wait1Hour, "Rest_Wait1Hour", {53, 256}, {154, 33}, UIMSG_Wait1Hour, INPUT_ACTION_REST_WAIT_1_HOUR, rest_ui_btn_2},
                             Spec{&_wait5Minutes, "Rest_Wait5Minutes", {53, 288}, {154, 33}, UIMSG_Wait5Minutes, INPUT_ACTION_REST_WAIT_5_MINUTES, rest_ui_btn_3}}) {
        spec.button->setId(std::string(spec.id));
        spec.button->setMessage(spec.message);
        spec.button->setAction(spec.action);
        spec.button->setSize(spec.size);
        spec.button->setPressedImage(spec.pressed);
        view().addChild(spec.button, spec.position);
        addWidgetButton(spec.button);
    }
}

GUIWindow_Rest::~GUIWindow_Rest() = default;

GUIWindow_Rest *restMenu() {
    assert(current_screen_type == SCREEN_REST);
    return static_cast<GUIWindow_Rest *>(pGUIWindow_CurrentMenu.get());
}

void GUIWindow_Rest::waitButtonPressed(UIMessageType message) {
    for (Button *button : {&_waitUntilDawn, &_wait1Hour, &_wait5Minutes})
        if (button->message() == message)
            button->showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
}

void GUIWindow_Rest::exitButtonPressed() {
    _exit.showPressed();
    _pendingMessage = UIMSG_Escape;
}

void GUIWindow_Rest::drawLabel(const Recti &rect, std::string_view text, bool pressed) {
    Recti screen(view().rect().topLeft() - LEGACY_VIEWPORT.topLeft(), LEGACY_UI_SIZE); // The labels are in vanilla coordinates.
    GUIFont *font = assets->pFontCreate.get();
    Pointi position(rect.x + (rect.w - font->GetLineWidth(text)) / 2, rect.y + (rect.h - font->GetHeight()) / 2);
    if (pressed) {
        GUIWindow::DrawText(font, position, colorTable.White, text, screen);
    } else {
        GUIWindow::DrawText(font, position, colorTable.Diesel, text, screen, 0, colorTable.StarkWhite);
    }
}

void GUIWindow_Rest::Update() {
    int liveCharacters = 0;
    for (Character &player : pParty->pCharacters)
        if (!player.IsDead() && !player.IsEradicated() && player.health > 0)
            ++liveCharacters;

    if (!liveCharacters) {
        render->DrawQuad2D(rest_ui_btn_exit, _exit.rect().topLeft());
        drawLabel(Recti(280, 297, 155, 38), localization->str(LSTR_EXIT_REST), true);
        engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 0, 0);
        return;
    }

    hourglassLoopTimer += gameTimer->dt();
    if (hourglassLoopTimer >= Duration::fromRealtimeSeconds(4))
        hourglassLoopTimer = 0_ticks;
    int hourglass_icon_idx = (int)floorf(((double)hourglassLoopTimer.ticks() / 512.0 * 120.0) + 0.5f) % 256 + 1;
    if (hourglass_icon_idx >= 120)
        hourglass_icon_idx = 1;
    _hourglass.setImage(assets->getIcon(fmt::format("hglas{:03}", hourglass_icon_idx)));
    _sky.setImage(rest_ui_sky_frame_current);

    std::array<bool, 4> pressed;
    std::array<Button *, 4> labeled = {&_waitUntilDawn, &_wait1Hour, &_wait5Minutes, &_exit};
    for (int i = 0; i < labeled.size(); i++)
        pressed[i] = labeled[i]->isShowingPressed();

    GameScreenOverlay::Update();

    drawLabel(Recti(24, 154, 171, 37), localization->str(LSTR_REST_HEAL_8_HOURS), false); // Left of the food it costs.
    Recti screen(view().rect().topLeft() - LEGACY_VIEWPORT.topLeft(), LEGACY_UI_SIZE);
    GUIWindow::DrawText(assets->pFontCreate.get(), {0, 164}, colorTable.Diesel, fmt::format("\r408{}", foodRequiredToRest), screen, 0,
                        colorTable.StarkWhite);
    drawLabel(Recti(61, 232, 155, 34), localization->str(LSTR_WAIT_UNTIL_DAWN), pressed[0]);
    drawLabel(Recti(61, 264, 155, 34), localization->str(LSTR_WAIT_1_HOUR), pressed[1]);
    drawLabel(Recti(61, 296, 155, 34), localization->str(LSTR_WAIT_5_MINUTES), pressed[2]);
    drawLabel(Recti(280, 297, 155, 38), localization->str(LSTR_EXIT_REST), pressed[3]);
    drawLabel(Recti(45, 199, 185, 30), localization->str(LSTR_WAIT_WITHOUT_HEALING), false);

    CivilTime time = pParty->GetPlayingTime().toCivilTime();
    std::string str2 = fmt::format("{}:{:02} {}", time.hourAmPm, time.minute, localization->amPm(time.isPm));
    DrawText(assets->pFontCreate.get(), {368, 168}, colorTable.Diesel, str2, screen, 0, colorTable.StarkWhite);
    std::string str3 = fmt::format("{}\r190{}", localization->str(LSTR_DAY_CAPITALIZED), time.day);
    DrawText(assets->pFontCreate.get(), {350, 190}, colorTable.Diesel, str3, screen, 0, colorTable.StarkWhite);
    std::string str4 = fmt::format("{}\r190{}", localization->str(LSTR_MONTH), time.month);
    DrawText(assets->pFontCreate.get(), {350, 222}, colorTable.Diesel, str4, screen, 0, colorTable.StarkWhite);
    std::string str5 = fmt::format("{}\r190{}", localization->str(LSTR_YEAR), time.year);
    DrawText(assets->pFontCreate.get(), {350, 254}, colorTable.Diesel, str5, screen, 0, colorTable.StarkWhite);

    if (currentRestType != REST_NONE)
        Party::restOneFrame();

    if (_pendingMessage != UIMSG_0)
        engine->_messageQueue->addMessageCurrentFrame(std::exchange(_pendingMessage, UIMSG_0), 0, 0);
}
