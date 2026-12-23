#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Engine.h"
#include "Engine/Timer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Renderer/UiTransform.h"

#include "GUI/GUIWindow.h"
#include "GUI/GUIFont.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/UI/UIRest.h"
#include "GUI/UI/UIStatusBar.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Signals/DeferredCalls.h"

std::shared_ptr<GraphicsImage> rest_ui_btn_4;
std::shared_ptr<GraphicsImage> rest_ui_btn_exit;
std::shared_ptr<GraphicsImage> rest_ui_btn_3;
std::shared_ptr<GraphicsImage> rest_ui_btn_1;
std::shared_ptr<GraphicsImage> rest_ui_btn_2;
std::shared_ptr<GraphicsImage> rest_ui_restmain;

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

static void startRestAndHeal(GUIWindow_Rest *rest) {
    if (currentRestType != REST_NONE) {
        engine->_statusBar->setEvent(LSTR_YOU_ARE_ALREADY_RESTING);
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    if (pParty->GetFood() < foodRequiredToRest) {
        engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_FOOD_TO_REST);
        if (pParty->hasActiveCharacter() && pParty->activeCharacter().CanAct())
            pParty->activeCharacter().playReaction(SPEECH_NOT_ENOUGH_FOOD);
    } else {
        for (Character &character : pParty->pCharacters)
            character.conditions.set(CONDITION_SLEEP, pParty->GetPlayingTime());
        MapId mapIdx = engine->_currentLoadedMapId;
        assert(mapIdx != MAP_INVALID);
        const MapData &mapData = pMapTable->pInfos[mapIdx];

        // Encounters when resting
        if ((grng->random(100) + 1) <= mapData.encounterChance && !engine->config->debug.NoActors.value()) {
            int encRand = grng->random(100) + 1;
            int encounterIndex;
            if (encRand <= mapData.encounters[0].chance) {
                encounterIndex = 0;
            } else if (encRand <= mapData.encounters[0].chance + mapData.encounters[1].chance) {
                encounterIndex = 1;
            } else {
                encounterIndex = 2;
            }

            if (SpawnEncounterMonsters(mapData, encounterIndex)) {
                pParty->pCharacters[grng->random(pParty->pCharacters.size())].conditions.reset(CONDITION_SLEEP);
                Rest(Duration::fromHours(1) + Duration::fromMinutes(grng->random(6)));
                remainingRestTime = Duration();
                currentRestType = REST_NONE;

                rest->defer([rest] { rest->escape(); }, DEFERRED_CALL_INPUT);
                engine->_statusBar->setEvent(LSTR_ENCOUNTER);
                pAudioPlayer->playUISound(SOUND_encounter);
                return;
            }
        }

        pParty->TakeFood(foodRequiredToRest);
        remainingRestTime = Duration::fromHours(8);
        currentRestType = REST_HEAL;
        pParty->restAndHeal();
        pParty->days_played_without_rest = 0;
        for (Character &character : pParty->pCharacters)
            character.conditions.set(CONDITION_SLEEP, Time::fromTicks(1));
    }
}

static bool isAnyoneAlive() {
    return std::ranges::any_of(pParty->pCharacters, [](const Character &character) {
        return !character.IsDead() && !character.IsEradicated() && character.health > 0;
    });
}

static void closeRest() {
    back_to_game();
    deferredCalls().clearInput();
    if (currentRestType != REST_NONE) {
        Rest(remainingRestTime);
        for (Character &character : pParty->pCharacters)
            character.conditions.reset(CONDITION_SLEEP);
    }

    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        pOutdoor->UpdateSunlightVectors();
        pOutdoor->UpdateFog();
    }
    remainingRestTime = Duration();
    currentRestType = REST_NONE;
    onEscape();
}

GUIWindow_Rest::GUIWindow_Rest() : GameScreenOverlay(WINDOW_REST, CHARACTERS_INACTIVE) {
    prepareToLoadRestUI();
    calculateRequiredFood();
    current_screen_type = SCREEN_REST;

    _openTime = animTimer->time();

    rest_ui_restmain = assets->getIcon("restmain");
    rest_ui_btn_1 = assets->getIcon("restb1");
    rest_ui_btn_2 = assets->getIcon("restb2");
    rest_ui_btn_3 = assets->getIcon("restb3");
    rest_ui_btn_4 = assets->getIcon("restb4");
    rest_ui_btn_exit = assets->getIcon("restexit");

    view().setBackground(rest_ui_restmain);
    showSky();
    view().addChild(&_sky, {8, 18});
    view().addChild(&_hourglass, {259, 151});

    GUIFont *font = assets->pFontCreate.get();
    struct ButtonSpec {
        Button *button;
        std::string_view id;
        Pointi position;
        Sizei size;
        InputAction action;
        std::shared_ptr<GraphicsImage> pressed;
        std::string_view text;
    };
    for (const ButtonSpec &spec : { // The waits go bottom up, each wins the row it shares with the one under it.
             ButtonSpec{&_exit, "Rest_Exit", {272, 289}, {154, 37}, INPUT_ACTION_INVALID, rest_ui_btn_exit,
                        localization->str(LSTR_EXIT_REST)},
             ButtonSpec{&_restAndHeal, "Rest_RestAndHeal", {16, 146}, {225, 37}, INPUT_ACTION_REST_HEAL, nullptr, {}},
             ButtonSpec{&_wait5Minutes, "Rest_Wait5Minutes", {53, 288}, {154, 33}, INPUT_ACTION_REST_WAIT_5_MINUTES,
                        rest_ui_btn_3, localization->str(LSTR_WAIT_5_MINUTES)},
             ButtonSpec{&_wait1Hour, "Rest_Wait1Hour", {53, 256}, {154, 33}, INPUT_ACTION_REST_WAIT_1_HOUR, rest_ui_btn_2,
                        localization->str(LSTR_WAIT_1_HOUR)},
             ButtonSpec{&_waitUntilDawn, "Rest_WaitTillDawn", {53, 224}, {154, 33}, INPUT_ACTION_REST_WAIT_TILL_DAWN,
                        rest_ui_btn_1, localization->str(LSTR_WAIT_UNTIL_DAWN)}}) {
        spec.button->setId(std::string(spec.id));
        spec.button->setAction(spec.action);
        spec.button->setSize(spec.size);
        spec.button->setPressedImage(spec.pressed);
        spec.button->setText(std::string(spec.text), font);
        spec.button->setTextColors(colorTable.Diesel, colorTable.StarkWhite, colorTable.White, colorTable.Black);
        view().addChild(spec.button, spec.position);
    }
    _exit.clicked().connect(this, [this] { escape(); });
    _exit.setPressMode(BUTTON_PRESS_AFTER_SHOWN);
    _restAndHeal.clicked().connect(this, [this] { startRestAndHeal(this); });
    for (Button *wait : {&_waitUntilDawn, &_wait1Hour, &_wait5Minutes})
        wait->setPressMode(BUTTON_PRESS_IF_ACCEPTED); // Refused while the party rests and heals.
    _waitUntilDawn.clicked().connect(this, [this] { startWait(_waitUntilDawn, timeUntilDawn()); });
    _wait1Hour.clicked().connect(this, [this] { startWait(_wait1Hour, Duration::fromHours(1)); });
    _wait5Minutes.clicked().connect(this, [this] { startWait(_wait5Minutes, Duration::fromMinutes(5)); });

    struct LabelSpec {
        Label *label;
        Recti box; // Box of the art that the label is centered in, or starts or ends in.
        LabelAlignment alignment;
    };
    for (const LabelSpec &spec : {LabelSpec{&_restAndHealLabel, {16, 146, 171, 37}, LABEL_ALIGN_CENTER},
                                  LabelSpec{&_foodLabel, {188, 152, 44, 25}, LABEL_ALIGN_CENTER},
                                  LabelSpec{&_waitWithoutHealingLabel, {37, 191, 185, 30}, LABEL_ALIGN_CENTER},
                                  LabelSpec{&_timeLabel, {341, 160, 95, font->GetHeight()}, LABEL_ALIGN_CENTER},
                                  LabelSpec{&_dayLabel, {345, 182, 87, font->GetHeight()}, LABEL_ALIGN_LEFT},
                                  LabelSpec{&_monthLabel, {345, 214, 87, font->GetHeight()}, LABEL_ALIGN_LEFT},
                                  LabelSpec{&_yearLabel, {345, 246, 87, font->GetHeight()}, LABEL_ALIGN_LEFT},
                                  LabelSpec{&_dayValue, {345, 182, 87, font->GetHeight()}, LABEL_ALIGN_RIGHT},
                                  LabelSpec{&_monthValue, {345, 214, 87, font->GetHeight()}, LABEL_ALIGN_RIGHT},
                                  LabelSpec{&_yearValue, {345, 246, 87, font->GetHeight()}, LABEL_ALIGN_RIGHT}}) {
        spec.label->setFont(font);
        spec.label->setColor(colorTable.Diesel, colorTable.StarkWhite);
        spec.label->setAlignment(spec.alignment);
        spec.label->setFixedWidth(spec.box.w);
        spec.label->setFixedHeight(spec.box.h);
        view().addChild(spec.label, spec.box.topLeft());
    }
    _restAndHealLabel.setText(std::string(localization->str(LSTR_REST_HEAL_8_HOURS)));
    _waitWithoutHealingLabel.setText(std::string(localization->str(LSTR_WAIT_WITHOUT_HEALING)));
    _dayLabel.setText(std::string(localization->str(LSTR_DAY_CAPITALIZED)));
    _monthLabel.setText(std::string(localization->str(LSTR_MONTH)));
    _yearLabel.setText(std::string(localization->str(LSTR_YEAR)));

    _frameTimer.timeout().connect(this, [this] { passFrameAfterInput(); });
    _frameTimer.start(Duration(), Duration());
    passFrameAfterInput(); // The timer starts in the next frame, and a rented room starts resting in this one.
}

GUIWindow_Rest::~GUIWindow_Rest() {
    std::shared_ptr<GraphicsImage> sky = _sky.image();
    _sky.setImage(nullptr);
    assets->evict(std::move(sky));
}

void GUIWindow_Rest::setBackdrop(std::shared_ptr<GraphicsImage> backdrop) {
    setHidesWorld(true);
    _backdrop = std::move(backdrop);
}

void GUIWindow_Rest::updateWidgets() {
    Duration hourglassTime = (animTimer->time() - _openTime) % Duration::fromRealtimeSeconds(4);
    int hourglassFrame = static_cast<int>(std::lround(hourglassTime.ticks() / 512.0 * 120.0)) + 1;
    if (hourglassFrame >= 120)
        hourglassFrame = 1;
    _hourglass.setImage(assets->getIcon(fmt::format("hglas{:03}", hourglassFrame)));

    CivilTime time = pParty->GetPlayingTime().toCivilTime();
    _foodLabel.setText(std::to_string(foodRequiredToRest));
    _timeLabel.setText(fmt::format("{}:{:02} {}", time.hourAmPm, time.minute, localization->amPm(time.isPm)));
    _dayValue.setText(std::to_string(time.day));
    _monthValue.setText(std::to_string(time.month));
    _yearValue.setText(std::to_string(time.year));
}

void GUIWindow_Rest::escape() {
    closeRest(); // Destroys this window.
}

void GUIWindow_Rest::startWait(Button &button, Duration duration) {
    if (currentRestType == REST_HEAL) {
        engine->_statusBar->setEvent(LSTR_YOU_ARE_ALREADY_RESTING);
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    button.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    currentRestType = REST_WAIT;
    remainingRestTime = duration;
}

void GUIWindow_Rest::passFrameAfterInput() {
    defer([this] { passFrame(); });
}

void GUIWindow_Rest::passFrame() {
    if (!isAnyoneAlive()) {
        if (!_exit.isShowingPressed())
            _exit.press();
        return;
    }

    if (currentRestType != REST_NONE) {
        Party::restOneFrame();
        showSky();
    }
    if (currentRestType == REST_HEAL && !remainingRestTime) {
        defer([this] { escape(); }, DEFERRED_CALL_INPUT | DEFERRED_CALL_NEXT_FRAME);
    }
}

void GUIWindow_Rest::showSky() {
    std::shared_ptr<GraphicsImage> previous = _sky.image();
    _sky.setImage(assets->getIcon(fmt::format("TERRA{:03}", pParty->uCurrentMinute / 6 + 10 * pParty->uCurrentHour)));
    assets->evict(std::move(previous)); // The sky has 240 images, one for every 6 minutes.
}
