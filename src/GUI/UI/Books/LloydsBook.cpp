#include <memory>
#include <string>

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/PartyPlacement.h"
#include "Engine/SaveLoad.h"
#include "Engine/AssetsManager.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Spells/Spells.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Tables/MapTable.h"

#include "GUI/GUIWindow.h"
#include "GUI/GUIFont.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/Books/LloydsBook.h"

#include "Engine/Graphics/Viewport.h"
#include "GUI/UI/UIStatusBar.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Signals/DeferredCalls.h"

#include "Utility/String/Ascii.h"

std::array<int, 5> lloydsBeaconsPreviewXs = {{61, 281, 61, 281, 171}};
std::array<int, 5> lloydsBeaconsPreviewYs = {{84, 84, 228, 228, 155}};
std::array<int, 5> lloydsBeacons_SomeXs = {{59, 279, 59, 279, 169}};
std::array<int, 5> lloydsBeacons_SomeYs = {{82, 82, 226, 226, 153}};

std::shared_ptr<GraphicsImage> ui_book_lloyds_border;

IndexedArray<int, MASTERY_NONE, MASTERY_LAST> masteryToMaxBeacons = {
        {MASTERY_NONE, 1},
        {MASTERY_NOVICE, 1},
        {MASTERY_EXPERT, 3},
        {MASTERY_MASTER, 5},
        {MASTERY_GRANDMASTER, 5}
};

GUIWindow_LloydsBook::GUIWindow_LloydsBook(Pid casterPid, SpellCastFlags castFlags) :
    GUIWindow_Book(WINDOW_LLOYDS_BEACON, assets->getIcon("sbmap")), _casterPid(casterPid), _castFlags(castFlags) {
    _recallingBeacon = false;

    if (!ui_book_lloyds_border)
        ui_book_lloyds_border = assets->getIcon("lb_bordr");

    ui_book_button1_on = assets->getIcon("tab-an-6b");
    ui_book_button1_off = assets->getIcon("tab-an-6a");

    _setBeacon.setId("LloydsBook_SetBeacon");
    _setBeacon.clicked().connect(this, [this] { showSetPage(); });
    _setBeacon.setHint(localization->str(LSTR_SET_BEACON));
    _setBeacon.setSize({39, 36});
    _setBeacon.setImage(ui_book_button1_on);
    _setBeacon.setCheckedImage(ui_book_button1_off);
    view().addChild(&_setBeacon, {407, 5});
    _recallBeacon.setId("LloydsBook_RecallBeacon");
    _recallBeacon.clicked().connect(this, [this] { showRecallPage(); });
    _recallBeacon.setHint(localization->str(LSTR_RECALL_BEACON));
    _recallBeacon.setSize({39, 36});
    _recallBeacon.setImage(ui_book_button1_on);
    _recallBeacon.setCheckedImage(ui_book_button1_off);
    view().addChild(&_recallBeacon, {407, 40});
    addWidgetButton(&_setBeacon);
    addWidgetButton(&_recallBeacon);

    int casterId = casterPid.id();
    assert(casterId < pParty->pCharacters.size());
    if (engine->config->debug.AllMagic.value()) {
        _maxBeacons = 5;
        _waterMastery = MASTERY_GRANDMASTER;
        _spellLevel = 10;
    } else {
        CombinedSkillValue skill = pParty->pCharacters[casterId].getActualSkillValue(SKILL_WATER);
        if (castFlags & ON_CAST_CastViaScroll) skill = SCROLL_OR_NPC_SPELL_SKILL_VALUE;
        _maxBeacons = masteryToMaxBeacons[skill.mastery()]; // Vanilla MM7 gives a scroll reader their own slot count.
        _waterMastery = skill.mastery();
        _spellLevel = skill.level();
    }

    for (int i = 0; i < _maxBeacons; ++i) {
        Pointi preview = Pointi(lloydsBeaconsPreviewXs[i], lloydsBeaconsPreviewYs[i]) - LEGACY_VIEWPORT.topLeft();
        _borders[i].setImage(ui_book_lloyds_border);
        view().addChild(&_borders[i], Pointi(lloydsBeacons_SomeXs[i], lloydsBeacons_SomeYs[i]) - LEGACY_VIEWPORT.topLeft());
        view().addChild(&_previews[i], preview);
        for (Label *label : {&_names[i], &_times[i], &_available[i]}) {
            label->setFont(assets->pFontBookLloyds.get());
            label->setColor(colorTable.Black);
            label->setAlignment(LABEL_ALIGN_CENTER);
            label->setWordWrap(true);
            label->setFixedWidth(92);
        }
        _available[i].setText(std::string(localization->str(LSTR_AVAILABLE)));
        view().addChild(&_names[i], preview);
        view().addChild(&_times[i], preview + Pointi(0, 68 + 4));
        _available[i].setFixedHeight(68);
        view().addChild(&_available[i], preview);

        Button &slot = _slots[i];
        slot.setId(fmt::format("LloydsBook_Slot{}", i));
        slot.clicked().connect(this, [this, i] { installOrRecallBeacon(i); });
        slot.setHintFunction([this, i] { return beaconSlotHint(i); });
        slot.setSize({92, 68});
        view().addChild(&slot, Pointi(lloydsBeaconsPreviewXs[i], lloydsBeaconsPreviewYs[i]) - LEGACY_VIEWPORT.topLeft());
        addWidgetButton(&slot);
    }

    // purges expired beacons
    pParty->pCharacters[casterId].cleanupBeacons();
}

void GUIWindow_LloydsBook::Update() {
    Character *pPlayer = &pParty->pCharacters[_casterPid.id()];

    setTitle(std::string(localization->str(_recallingBeacon ? LSTR_RECALL_BEACON : LSTR_SET_BEACON)), colorTable.White,
             Recti(BOOK_PARCHMENT.x, 22, BOOK_PARCHMENT.w, 0));
    _setBeacon.setChecked(!_recallingBeacon);
    _recallBeacon.setChecked(_recallingBeacon);

    for (size_t beaconId = 0; beaconId < _maxBeacons; beaconId++) {
        bool shown = !_recallingBeacon || pPlayer->vBeacons[beaconId];
        _borders[beaconId].setVisible(shown);
        _previews[beaconId].setVisible(shown);
        _names[beaconId].setVisible(shown);
        _times[beaconId].setVisible(shown);
        _available[beaconId].setVisible(shown && !pPlayer->vBeacons[beaconId]);
        if (!pPlayer->vBeacons[beaconId]) {
            _previews[beaconId].setImage(nullptr);
            _names[beaconId].setText({});
            _times[beaconId].setText({});
            continue;
        }

        // The map's name sits above the preview, the time left below it.
        LloydBeacon &beacon = pPlayer->vBeacons[beaconId].value();
        Pointi preview = Pointi(lloydsBeaconsPreviewXs[beaconId], lloydsBeaconsPreviewYs[beaconId]) - LEGACY_VIEWPORT.topLeft();
        _previews[beaconId].setImage(beacon.image);
        _names[beaconId].setText(pMapTable->pInfos[beacon.mapId].name);
        int nameHeight = assets->pFontBookLloyds->CalcTextHeight(pMapTable->pInfos[beacon.mapId].name, 92, 0); // Vanilla's measure.
        view().moveChild(&_names[beaconId], preview - Pointi(0, 6 + nameHeight));

        CivilDuration d = (beacon.uBeaconTime - pParty->GetPlayingTime()).toCivilDuration();
        if (d.days > 0) {
            _times[beaconId].setText(fmt::format("{} {}", d.days, localization->str(d.days == 1 ? LSTR_DAY_CAPITALIZED : LSTR_DAYS)));
        } else if (d.hours > 0) {
            _times[beaconId].setText(fmt::format("{} {}", d.hours, localization->str(d.hours == 1 ? LSTR_HOUR : LSTR_HOURS)));
        } else {
            _times[beaconId].setText(fmt::format("{} {}", d.minutes, localization->str(d.minutes == 1 ? LSTR_MINUTE : LSTR_MINUTES)));
        }
    }

    GUIWindow_Book::Update();
}

void GUIWindow_LloydsBook::showSetPage() {
    _recallingBeacon = false;
    pAudioPlayer->playUISound(SOUND_TurnPage1);
}

void GUIWindow_LloydsBook::showRecallPage() {
    _recallingBeacon = true;
    pAudioPlayer->playUISound(SOUND_TurnPage2);
}

/**
 * Moves the party to a beacon and closes the book.
 *
 * @param beacon                        Beacon to recall to.
 */
static void recallBeacon(LloydBeacon beacon) {
    if (engine->_currentLoadedMapId != beacon.mapId) {
        // TODO(Nik-RE-dev): need separate function for teleportation to other maps
        autoSave();
        onMapLeave();
        engine->_pendingTransition = MapDestination(beacon.mapId, PartyPlacement(beacon._partyPos, beacon._partyViewYaw, beacon._partyViewPitch, 0));
        engineFlags |= ENGINE_SKIP_NEXT_WORLD_UPDATE;
        uGameState = GAME_STATE_CHANGE_LOCATION;
    } else {
        pParty->pos = beacon._partyPos;
        pParty->uFallStartZ = pParty->pos.z;
        pParty->_viewYaw = beacon._partyViewYaw;
        pParty->_viewPitch = beacon._partyViewPitch;
    }
    engine->_messageQueue->addCommandCurrentFrame(escapeTopWindow);
    pGUIWindow_CurrentMenu = nullptr;
}

void GUIWindow_LloydsBook::installOrRecallBeacon(int beaconId) {
    Character &character = pParty->pCharacters[_casterPid.id()];
    if (_recallingBeacon && !character.vBeacons[beaconId])
        return;

    if (!(_castFlags & ON_CAST_CastViaScroll) && !engine->config->debug.AllMagic.value())
        character.SpendMana(pSpellDatas[SPELL_WATER_LLOYDS_BEACON].mana_per_skill[_waterMastery]);

    Duration sRecoveryTime = pSpellDatas[SPELL_WATER_LLOYDS_BEACON].recovery_per_skill[_waterMastery];
    if (pParty->bTurnBasedModeOn) {
        pParty->pTurnBasedCharacterRecoveryTimes[_casterPid.id()] = sRecoveryTime;
        character.SetRecoveryTime(sRecoveryTime);
        pTurnEngine->ApplyPlayerAction();
    } else {
        character.SetRecoveryTime(debug_non_combat_recovery_mul * flt_debugrecmod3 * sRecoveryTime);
    }
    pAudioPlayer->playSpellSound(SPELL_WATER_LLOYDS_BEACON, false, SOUND_MODE_UI);
    if (_recallingBeacon) {
        recallBeacon(*character.vBeacons[beaconId]); // Destroys this window.
    } else {
        character.setBeacon(beaconId, Duration::fromDays(7 * _spellLevel));
        defer([] { engine->_messageQueue->addCommandCurrentFrame(escapeTopWindow); }, DEFERRED_CALL_INPUT | DEFERRED_CALL_NEXT_FRAME);
    }
}

std::string GUIWindow_LloydsBook::beaconSlotHint(int beaconId) const {
    Character &character = pParty->pCharacters[_casterPid.id()];
    if (!character.vBeacons[beaconId])
        return {};

    LloydBeacon &beacon = *character.vBeacons[beaconId];
    if (_recallingBeacon) {
        if (beacon.uBeaconTime)
            return localization->format(LSTR_RECALL_TO_S, pMapTable->pInfos[beacon.mapId].name);
        return {};
    }

    std::string mapName = "Not in Map Stats";
    if (engine->_currentLoadedMapId != MAP_INVALID)
        mapName = pMapTable->pInfos[engine->_currentLoadedMapId].name;
    if (beacon.uBeaconTime)
        return localization->format(LSTR_SET_S_OVER_S, mapName, pMapTable->pInfos[beacon.mapId].name);
    return localization->format(LSTR_SET_TO_S, mapName);
}

void openLloydsBook(Pid casterPid, SpellCastFlags castFlags) {
    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_LloydsBook>(casterPid, castFlags);
}
