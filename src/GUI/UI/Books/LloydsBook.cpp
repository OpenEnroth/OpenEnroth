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

#include "GUI/GUIFont.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/Books/LloydsBook.h"

#include "Engine/Graphics/Viewport.h"
#include "GUI/UI/UIStatusBar.h"

#include "Media/Audio/AudioPlayer.h"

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

    _setBeacon.setMessage(UIMSG_LloydBookFlipButton, 0);
    _setBeacon.setHint(localization->str(LSTR_SET_BEACON));
    _setBeacon.setSize({39, 36});
    view().addChild(&_setBeacon, {407, 5});
    _recallBeacon.setMessage(UIMSG_LloydBookFlipButton, 1);
    _recallBeacon.setHint(localization->str(LSTR_RECALL_BEACON));
    _recallBeacon.setSize({39, 36});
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
        Button &slot = _slots[i];
        slot.setId(fmt::format("LloydsBook_Slot{}", i));
        slot.setMessage(UIMSG_InstallOrRecallBeacon, i);
        slot.setHintFunction([this, i] { return beaconSlotHint(i); });
        slot.setSize({92, 68});
        view().addChild(&slot, Pointi(lloydsBeaconsPreviewXs[i], lloydsBeaconsPreviewYs[i]) - LEGACY_VIEWPORT.topLeft());
        addWidgetButton(&slot);
    }

    // purges expired beacons
    pParty->pCharacters[casterId].cleanupBeacons();
}

void GUIWindow_LloydsBook::Update() {
    GUIWindow_Book::Update();
    Pointi origin = this->origin();
    Pointi offset = origin - LEGACY_VIEWPORT.topLeft(); // The slots' positions are in vanilla coordinates.

    Character *pPlayer = &pParty->pCharacters[_casterPid.id()];

    std::string pText = localization->str(LSTR_RECALL_BEACON);
    if (!_recallingBeacon)
        pText = localization->str(LSTR_SET_BEACON);
    Recti pWindow(origin, Sizei(428, LEGACY_VIEWPORT.h));
    DrawTitleText(assets->pFontBookTitle.get(), 0, 22, colorTable.White, pText, 3, pWindow);

    render->DrawQuad2D(_recallingBeacon ? ui_book_button1_on : ui_book_button1_off, _setBeacon.rect().topLeft());
    render->DrawQuad2D(_recallingBeacon ? ui_book_button1_off : ui_book_button1_on, _recallBeacon.rect().topLeft());

    for (size_t beaconId = 0; beaconId < _maxBeacons; beaconId++) {
        if (_recallingBeacon && !pPlayer->vBeacons[beaconId])
            continue;

        Pointi preview = offset + Pointi(lloydsBeaconsPreviewXs[beaconId], lloydsBeaconsPreviewYs[beaconId]);
        pWindow = Recti(preview, Sizei(92, 68));
        render->DrawQuad2D(ui_book_lloyds_border, offset + Pointi(lloydsBeacons_SomeXs[beaconId], lloydsBeacons_SomeYs[beaconId]));
        if (pPlayer->vBeacons[beaconId]) {
            LloydBeacon &beacon = pPlayer->vBeacons[beaconId].value();
            render->DrawQuad2D(beacon.image, preview);

            std::string Str = pMapTable->pInfos[beacon.mapId].name;
            int pTextHeight = assets->pFontBookLloyds->CalcTextHeight(Str, pWindow.w, 0);
            pWindow.y -= 6 + pTextHeight;
            DrawTitleText(assets->pFontBookLloyds.get(), 0, 0, colorTable.Black, Str, 3, pWindow);

            pWindow.y = preview.y;
            Duration remainingTime = beacon.uBeaconTime - pParty->GetPlayingTime();
            CivilDuration d = remainingTime.toCivilDuration();
            std::string str;
            if (d.days > 0) {
                str = fmt::format("{} {}", d.days, localization->str(d.days == 1 ? LSTR_DAY_CAPITALIZED : LSTR_DAYS));
            } else if (d.hours > 0) {
                str = fmt::format("{} {}", d.hours, localization->str(d.hours == 1 ? LSTR_HOUR : LSTR_HOURS));
            } else {
                str = fmt::format("{} {}", d.minutes, localization->str(d.minutes == 1 ? LSTR_MINUTE : LSTR_MINUTES));
            }
            pWindow.y = pWindow.y + pWindow.h + 4;
            DrawTitleText(assets->pFontBookLloyds.get(), 0, 0, colorTable.Black, str, 3, pWindow);
        } else {
            int pTextHeight = assets->pFontBookLloyds->CalcTextHeight(localization->str(LSTR_AVAILABLE), pWindow.w, 0);
            DrawTitleText(assets->pFontBookLloyds.get(), 0, (int)pWindow.h / 2 - pTextHeight / 2, colorTable.Black, localization->str(LSTR_AVAILABLE), 3, pWindow);
        }
    }
}

void GUIWindow_LloydsBook::flipButtonClicked(bool isRecalling) {
    _recallingBeacon = isRecalling;
    pAudioPlayer->playUISound(_recallingBeacon ? SOUND_TurnPage2 : SOUND_TurnPage1);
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
        LloydBeacon &beacon = *character.vBeacons[beaconId];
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
        engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 1, 0);
        pGUIWindow_CurrentMenu = nullptr;
    } else {
        character.setBeacon(beaconId, Duration::fromDays(7 * _spellLevel));
        engine->_messageQueue->addMessageNextFrame(UIMSG_CloseAfterInstallBeacon, 0, 0);
    }
}
