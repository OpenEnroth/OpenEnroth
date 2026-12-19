#include <cassert>
#include <cmath>
#include <cstring>
#include <string>
#include <algorithm>
#include <memory>
#include <optional>
#include <span>
#include <unordered_set>
#include <vector>

#include "Engine/Engine.h"

#include "Engine/EngineGlobals.h"
#include "Engine/Interaction.h"
#include "Engine/AssetsManager.h"

#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/Camera.h"
#include "Engine/Graphics/DecalBuilder.h"
#include "Engine/Tables/DecorationTable.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Graphics/Lighting.h"
#include "Engine/Graphics/LightsStack.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/BspRenderer.h"
#include "Engine/Graphics/Overlays.h"
#include "Engine/Graphics/ParticleEngine.h"
#include "Engine/Graphics/Sprites.h"
#include "Engine/Tables/TextureFrameTable.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Graphics/Weather.h"
#include "Engine/Graphics/TurnBasedOverlay.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/CharacterMM8Abilities.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/Tables/MonsterTable.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Party.h"
#include "Engine/PartyPlacement.h"
#include "Engine/Random/Random.h"
#include "Engine/SaveLoad.h"
#include "Engine/Snapshots/CompositeSnapshots.h"
#include "Engine/Seasons.h"
#include "Engine/Snapshots/TableSerialization.h"
#include "Engine/SpellFxRenderer.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Tables/AwardTable.h"
#include "Engine/Tables/ChestTable.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/RosterTable.h"
#include "Engine/Tables/TransportTable.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/IconFrameTable.h"
#include "Engine/Tables/OverlayTable.h"
#include "Engine/Tables/PortraitFrameTable.h"
#include "Engine/Tables/TileTable.h"
#include "Engine/Tables/HostilityTable.h"
#include "Engine/Tables/HistoryTable.h"
#include "Engine/Tables/AutonoteTable.h"
#include "Engine/Tables/QuestTable.h"
#include "Engine/Tables/TransitionTable.h"
#include "Engine/Tables/MerchantTable.h"
#include "Engine/Tables/MessageScrollTable.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/AttackList.h"
#include "Engine/Resources/ResourceManager.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/Resources/LOD.h"

#include "GUI/GUIProgressBar.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UICharacter.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/UIPopup.h"
#include "GUI/UI/UIMessageScroll.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/Overlay/OverlaySystem.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/Audio/SoundList.h"
#include "Media/MediaPlayer.h"

#include "Io/Mouse.h"

#include "Library/Logger/Logger.h"
#include "Library/BuildInfo/BuildInfo.h"

#include "Utility/String/Ascii.h"
#include "Utility/String/Transformations.h"

/*

static bool b = false;
static UIAnimation torchA;
static UIAnimation torchB;
static UIAnimation torchC;
if (!b)
{
torchA.icon = pIconsFrameTable->GetIcon("torchA");
torchA.uAnimTime = 0;
torchA.uAnimLength = torchA.icon->GetAnimLength();

torchB.icon = pIconsFrameTable->GetIcon("torchB");
torchB.uAnimTime = 0;
torchB.uAnimLength = torchB.icon->GetAnimLength();

torchC.icon = pIconsFrameTable->GetIcon("torchC");
torchC.uAnimTime = 0;
torchC.uAnimLength = torchC.icon->GetAnimLength();

b = true;
}

auto icon = pIconsFrameTable->GetFrame(torchA.icon->id, GetTickCount()/2);
render->DrawTextureNew(64 / 640.0f, 48 / 480.0f, icon->texture);

icon = pIconsFrameTable->GetFrame(torchB.icon->id, GetTickCount() / 2);
render->DrawTextureNew((64 + torchA.icon->texture->GetWidth())/ 640.0f, 48
/ 480.0f, icon->texture);

icon = pIconsFrameTable->GetFrame(torchC.icon->id, GetTickCount() / 2);
render->DrawTextureNew((64 + torchA.icon->texture->GetWidth() +
torchB.icon->texture->GetWidth()) / 640.0f, 48 / 480.0f, icon->texture);

*/

Engine *engine;
GameState uGameState;

void Engine::drawWorld() {
    engine->SetSaturateFaces(pParty->checkPartyPerceptionAgainstCurrentMap());

    pCamera3D->_viewPitch = pParty->_viewPitch;
    pCamera3D->_viewYaw = pParty->_viewYaw;
    pCamera3D->vCameraPos.x = pParty->pos.x - pParty->_yawGranularity * cosf(2 * M_PI * pParty->_viewYaw / 2048.0);
    pCamera3D->vCameraPos.y = pParty->pos.y - pParty->_yawGranularity * sinf(2 * M_PI * pParty->_viewYaw / 2048.0);
    pCamera3D->vCameraPos.z = pParty->pos.z + pParty->eyeLevel;  // 193, but real 353

    pCamera3D->CalculateRotations(pParty->_viewYaw, pParty->_viewPitch);
    pCamera3D->CreateViewMatrixAndProjectionScale();
    pCamera3D->BuildViewFrustum();

    if (pMovie_Track && !_forceWorldDraw) { // see Engine::setWorldDrawForced.
        /*if ( !render->pRenderD3D )
        {
        render->BeginScene3D();
        pMouse->DrawCursorToTarget();
        render->DrawBillboards_And_MaybeRenderSpecialEffects_And_EndScene();
        }*/
    } else if (!_skipWorldDraw) {
        render->BeginScene3D();

        // if ( !render->pRenderD3D )
        // pMouse->DrawCursorToTarget();
        if (!PauseGameDrawing() || _forceWorldDraw) {
            if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
                pIndoor->Draw();
            } else {
                assert(uCurrentlyLoadedLevelType == LEVEL_OUTDOOR);
                pOutdoor->Draw();
            }

            decal_builder->DrawBloodsplats();
        }
        render->DrawBillboards_And_MaybeRenderSpecialEffects_And_EndScene();
    }
}

void Engine::drawOverlay() {
    _overlaySystem.drawOverlays();
}

void Engine::drawHUD() {
    // 2d from now on
    render->BeginScene2D();

    DrawGUI();
    GUI_UpdateWindows();

    // GameUI_DrawCompass() must run after GUI_UpdateWindows(): that draws the opaque 640x29 "topbar"
    // background (GameUI_DrawFoodAndGold(), gated on GetCurrentMenuID()==MENU_NONE) across the compass's
    // whole screen position, and a compass drawn first is painted over every tick.
    GameUI_DrawCompass();
    GameUI_DrawCommandIcons();
    // Runs after GUI_UpdateWindows() settles the GL blend state.
    GameUI_DrawZoomButtons();
    pParty->updateCharactersAndHirelingsEmotions();

    // mouse->DrawPickedItem();
    mouse->DrawCursor();
}

//----- (0044103C) --------------------------------------------------------
void Engine::Draw() {
    drawWorld();
    drawHUD();
    render->flushAndScale();
    drawOverlay();
    render->swapBuffers();
}


void Engine::DrawGUI() {
    render->ResetUIClipRect();

    GameUI_DrawRightPanelFrames();
    _statusBar->draw();

    // _44100D_should_alter_right_panel() is true whenever a dialogue/house/character/etc overlay owns the
    // right-panel area instead of the normal HUD. The minimap must not draw underneath those overlays,
    // since their panel art doesn't reliably occlude it.
    bool canDrawMinimap = !pMovie_Track && uGameState != GAME_STATE_CHANGE_LOCATION &&
                           !_44100D_should_alter_right_panel();  // ! pVideoPlayer->pSmackerMovie)

    // MM7 draws the minimap in its own top-right corner, clear of everything else, so it can go early.
    // MM8's minimap frame ("mapframe", icons.UI.lod) sits bottom-right, on top of the bottom-bar chrome
    // ("basebar") that GameUI_DrawPortraits paints, so MM8 draws it again below, after that chrome is down.
    if (canDrawMinimap && gameType() != GAME_TYPE_MM8)
        GameUI_DrawMinimap(Recti(488, 16, 137, 117), viewparams->uMinimapZoom);

    // The bottom party-bar family (basebar/portraits/HP-SP bars/selection ring/hireling slots/party-spell
    // icons) shares the food/gold strip's screen set, mm8ScoreStripVisible(): the portrait and HP/SP band
    // stays on the right-panel screens too, so it is not the narrower mm8HudVisible() set.
    if (gameType() != GAME_TYPE_MM8 || mm8ScoreStripVisible()) {
        GameUI_DrawPartySpells();
        GameUI_DrawHiredNPCs();

        GameUI_DrawPortraits();
        GameUI_DrawLifeManaBars();
        GameUI_DrawCharacterSelectionFrame();
    }
    if (_44100D_should_alter_right_panel()) GameUI_DrawRightPanel();

    // The MM8 minimap (content, "mapframe", arrow) is exploration-only: canDrawMinimap excludes right-panel
    // screens alone, so mm8HudVisible() gates the rest. Gated at the call site, not inside GameUI_DrawMinimap(),
    // since that function sets its own UI clip rect at entry and an early return would leave it stuck.
    if (canDrawMinimap && gameType() == GAME_TYPE_MM8 && mm8HudVisible()) {
        GameUI_DrawMinimap(Recti(497, 378, 124, 93), viewparams->uMinimapZoom);
    }

    if (!pMovie_Track) {
        spell_fx_renedrer->DrawPlayerBuffAnims();
        turnBasedOverlay.draw();
        GameUI_DrawTorchlightAndWizardEye();
    }

    // TODO(captainurist): function-local statics, move the FPS counter state into Engine.
    static bool render_framerate = false;
    static float framerate = 0.0f;
    static unsigned frames_this_second = 0;
    static unsigned last_frame_time = platform->tickCount();
    static unsigned framerate_time_elapsed = 0;

    if (current_screen_type == SCREEN_GAME &&
        uCurrentlyLoadedLevelType == LEVEL_OUTDOOR)
        pWeather->Draw();  // Ritor1: my include

    // while(GetTickCount() - last_frame_time < 33 );//FPS control
    unsigned frame_dt = platform->tickCount() - last_frame_time;
    last_frame_time = platform->tickCount();
    framerate_time_elapsed += frame_dt;
    if (framerate_time_elapsed >= 1000) {
        framerate = frames_this_second * (1000.0f / framerate_time_elapsed);

        framerate_time_elapsed = 0;
        frames_this_second = 0;
        render_framerate = true;
    }

    ++frames_this_second;

    if (engine->config->debug.ShowFPS.value()) {
        if (render_framerate)
            GUIWindow::DrawText(assets->pFontArrus.get(), {494, 0}, colorTable.White, fmt::format("FPS: {: .4f}", framerate), pPrimaryWindow->frameRect);

        GUIWindow::DrawText(assets->pFontArrus.get(), {300, 0}, colorTable.White, fmt::format("DrawCalls: {}", render->drawcalls), pPrimaryWindow->frameRect);
        render->drawcalls = 0;


        int debug_info_offset = 16;
        GUIWindow::DrawText(assets->pFontArrus.get(), {16, debug_info_offset}, colorTable.White,
                                 fmt::format("Party position:         {:.2f} {:.2f} {:.2f}", pParty->pos.x, pParty->pos.y, pParty->pos.z), pPrimaryWindow->frameRect);
        debug_info_offset += 16;

        GUIWindow::DrawText(assets->pFontArrus.get(), {16, debug_info_offset}, colorTable.White,
                                 fmt::format("Party yaw/pitch:     {} {}", pParty->_viewYaw, pParty->_viewPitch), pPrimaryWindow->frameRect);
        debug_info_offset += 16;

        if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
            int sector_id = pBLVRenderParams->uPartySectorID;
            GUIWindow::DrawText(assets->pFontArrus.get(), { 16, debug_info_offset }, colorTable.White,
                                     fmt::format("Party Sector ID:       {}/{} ({})\n", sector_id, pIndoor->sectors.size(), pBLVRenderParams->uPartyEyeSectorID), pPrimaryWindow->frameRect);
            debug_info_offset += 16;
        }

        std::string floor_level_str;

        if (uGameState == GAME_STATE_CHANGE_LOCATION) {
            floor_level_str = "Loading Level!";
        } else if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
            int uFaceID;
            int sector_id = pBLVRenderParams->uPartySectorID;
            float floor_level = BLV_GetFloorLevel(pParty->pos/* + Vec3f(0,0,40) */, sector_id, &uFaceID);
            floor_level_str = fmt::format("BLV_GetFloorLevel: {}   face_id {}\nNodes: {}, Faces: {} ({}), Sectors: {}\n",
                                          floor_level, uFaceID, pBspRenderer->num_nodes, pBspRenderer->num_faces,
                                          pBLVRenderParams->uNumFacesRenderedThisFrame, pBspRenderer->uNumVisibleNotEmptySectors);
        } else if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
            bool on_water = false;
            int floor_face_id;
            float floor_level = ODM_GetFloorLevel(pParty->pos, &on_water, &floor_face_id);
            floor_level_str = fmt::format(
                "ODM_GetFloorLevel: {}   on_water: {}  on: {}\n",
                floor_level, on_water ? "true" : "false",
                floor_face_id == -1
                    ? "---"
                    : fmt::format("Face={}", floor_face_id)
            );
        }

        GUIWindow::DrawText(assets->pFontArrus.get(), {16, debug_info_offset}, colorTable.White, floor_level_str, pPrimaryWindow->frameRect);
    }
}

//----- (0047A815) --------------------------------------------------------
void Engine::DrawParticles() {
    particle_engine->Draw();
}

void Engine::StackPartyTorchLight() {
    int TorchLightDistance = engine->config->graphics.TorchlightDistance.value();
    // TODO(pskelton): set this on level load
    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) TorchLightDistance = 1024;
    if (TorchLightDistance > 0) {  // lightspot around party
        if (pParty->TorchlightActive()) {
            // max is 800 * torchlight
            // min is 800
            int MinTorch = TorchLightDistance;
            int MaxTorch = TorchLightDistance * pParty->pPartyBuffs[PARTY_BUFF_TORCHLIGHT].power;

            int torchLightFlicker = engine->config->graphics.TorchlightFlicker.value();
            if (torchLightFlicker > 0) {
                // torchlight flickering effect
                // TorchLightPower *= pParty->pPartyBuffs[PARTY_BUFF_TORCHLIGHT].uPower;  // 2,3,4
                int ran = vrng->random(RAND_MAX);
                int mod = ((ran - (RAND_MAX * .4)) / torchLightFlicker); // TODO(captainurist): this math makes no sense
                TorchLightDistance = (pParty->TorchLightLastIntensity + mod);

                // clamp
                if (TorchLightDistance < MinTorch)
                    TorchLightDistance = MinTorch;
                if (TorchLightDistance > MaxTorch)
                    TorchLightDistance = MaxTorch;
            } else {
                TorchLightDistance = MaxTorch;
            }
        }

        // TODO(pskelton): move this
        // if outdoors and its day turn off
        if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR && !pWeather->bNight)
            TorchLightDistance = 0;

        pParty->TorchLightLastIntensity = TorchLightDistance;

        // TODO: either add conversion functions, or keep only glm / only Vec3_* classes.
        Vec3f pos(pCamera3D->vCameraPos.x, pCamera3D->vCameraPos.y, pCamera3D->vCameraPos.z);

        pMobileLightsStack->AddLight(
            pos, pBLVRenderParams->uPartySectorID, TorchLightDistance,
            colorTable.CarbonGray, _4E94D0_light_type);
    }
}

//----- (0044EE7C) --------------------------------------------------------
static void drawDebugCylinder(Vec3f center_lo, float radius, float height, Color color) {
    static constexpr int SEGMENTS = 12;
    RenderVertexSoft prev_lo, prev_hi, cur_lo, cur_hi;
    for (int i = 0; i <= SEGMENTS; ++i) {
        float angle = 2.0f * M_PI * i / SEGMENTS;
        float dx = radius * std::cos(angle);
        float dy = radius * std::sin(angle);
        cur_lo.vWorldPosition = Vec3f(center_lo.x + dx, center_lo.y + dy, center_lo.z);
        cur_hi.vWorldPosition = Vec3f(center_lo.x + dx, center_lo.y + dy, center_lo.z + height + radius);
        if (i > 0) {
            pCamera3D->do_draw_debug_line_sw(&prev_lo, color, &cur_lo, color, 0);
            pCamera3D->do_draw_debug_line_sw(&prev_hi, color, &cur_hi, color, 0);
        }
        if (i % (SEGMENTS / 4) == 0)
            pCamera3D->do_draw_debug_line_sw(&cur_lo, color, &cur_hi, color, 0);
        prev_lo = cur_lo;
        prev_hi = cur_hi;
    }
}

bool Engine::draw_debug_outlines() {
    if (/*uFlags & 0x04*/ engine->config->debug.LightmapDecals.value()) {
        DrawLightsDebugOutlines(-1);
        decal_builder->DrawDecalDebugOutlines();
    }

    if (engine->config->debug.CollisionOutlines.value()) {
        for (const Actor &actor : pActors) {
            if (actor.aiState == Removed || actor.aiState == Disabled || actor.aiState == Materializing || actor.aiState == Dead || actor.aiState == Dying)
                continue;
            Color col = actor.monsterInfo.flying ? colorTable.Yellow : colorTable.NeonGreen;
            drawDebugCylinder(actor.pos, actor.radius, actor.height, col);
        }
        drawDebugCylinder(pParty->pos, pParty->radius, pParty->height, colorTable.Azure);

        for (const LevelDecoration &decor : pLevelDecorations) {
            if (decor.uFlags & LEVEL_DECORATION_INVISIBLE)
                continue;
            const DecorationData *desc = pDecorationTable->decoration(decor.uDecorationDescID);
            if (desc->canMoveThrough())
                continue;
            drawDebugCylinder(decor.vPosition, desc->uRadius, desc->uDecorationHeight, colorTable.OrangeyRed);
        }
    }

    return true;
}

//----- (0044E4B7) --------------------------------------------------------
Engine::Engine(std::shared_ptr<GameConfig> config, OverlaySystem &overlaySystem) : _overlaySystem(overlaySystem) {
    this->config = config;
    this->bloodsplat_container = EngineIocContainer::ResolveBloodsplatContainer();
    this->decal_builder = EngineIocContainer::ResolveDecalBuilder();
    this->spell_fx_renedrer = EngineIocContainer::ResolveSpellFxRenderer();
    this->mouse = EngineIocContainer::ResolveMouse();
    this->particle_engine = EngineIocContainer::ResolveParticleEngine();
    this->vis = EngineIocContainer::ResolveVis();

    uNumStationaryLights_in_pStationaryLightsStack = 0;

    pCamera3D = std::make_unique<Camera3D>();

    keyboardInputHandler = ::keyboardInputHandler;
    keyboardActionMapping = ::keyboardActionMapping;

    _resourceManager = std::make_unique<ResourceManager>();
}

//----- (0044E7F3) --------------------------------------------------------
Engine::~Engine() {
    pPrimaryWindow.reset(); // Still alive if Game::run was never called.
    delete gameTimer;
    pCamera3D.reset();
    pAudioPlayer.reset();
}

void Engine::LogEngineBuildInfo() {
    MM_INFO("OpenEnroth, revision {} built on {}", gitRevision(), buildTime());
    MM_INFO("Extra build information: {}/{}/{} {}", OE_BUILD_PLATFORM, OE_BUILD_ARCHITECTURE, OE_BUILD_COMPILER, PROJECT_VERSION);
}

//----- (0044EA5E) --------------------------------------------------------
Vis_PIDAndDepth Engine::PickMouse(float fPickDepth, int uMouseX, int uMouseY,
                                  Vis_SelectionFilter *sprite_filter, Vis_SelectionFilter *face_filter) {
    if (pViewport.contains(Pointi(uMouseX, uMouseY))) {
        return vis->PickMouse(fPickDepth, uMouseX, uMouseY, sprite_filter, face_filter);
    } else {
        return Vis_PIDAndDepth();
    }
}

//----- (0044EB12) --------------------------------------------------------
Vis_PIDAndDepth Engine::PickKeyboard(float pick_depth, Vis_SelectionFilter *sprite_filter, Vis_SelectionFilter *face_filter) {
    if (current_screen_type == SCREEN_GAME) {
        return vis->PickKeyboard(pick_depth, sprite_filter, face_filter);
    } else {
        return Vis_PIDAndDepth();
    }
}

Vis_PIDAndDepth Engine::PickMouseForInfo() {
    Pointi pt = mouse->position();
    return PickMouse(pCamera3D->GetMouseInfoDepth(), pt.x, pt.y, &vis_anything_filter, &vis_face_filter);
}

Vis_PIDAndDepth Engine::PickMouseForTargeting() {
    Pointi pt = mouse->position();
    return PickMouse(config->gameplay.RangedAttackDepth.value(), pt.x, pt.y, &vis_anything_filter, &vis_face_filter);
}

Vis_PIDAndDepth Engine::PickMouseForInteraction() {
    Pointi pt = mouse->position();
    return PickMouse(config->gameplay.MouseInteractionDepth.value(), pt.x, pt.y, &vis_anything_filter, &vis_face_filter);
}

void Engine::onGameViewportClick() {
    int clickable_distance = engine->config->gameplay.MouseInteractionDepth.value();

    // bug fix - stops you entering shops while dialog still open.
    // was SCREEN_NPC_DIALOGUE
    if (current_screen_type != SCREEN_GAME)
        return;

    auto pidAndDepth = engine->PickMouseForTargeting();
    Pid pid = pidAndDepth.pid;
    int distance = pidAndDepth.depth;
    bool in_range = distance < clickable_distance;

    if (pid.type() == OBJECT_Sprite) {
        int item_id = pid.id();
        if (pSpriteObjects[item_id].IsUnpickable() || !pSpriteObjects[item_id].uObjectDescID || !in_range) {
            pParty->dropHeldItem();
        } else {
            ItemInteraction(item_id);
        }
    } else if (pid.type() == OBJECT_Actor) {
        int mon_id = pid.id();
        SpellId quickSpell = SPELL_NONE;
        if (pParty->hasActiveCharacter() && !engine->IsUnderwater())
            quickSpell = pParty->activeCharacter().castableQuickSpell();

        if (pActors[mon_id].aiState == Dead) {
            if (in_range) {
                pActors[mon_id].LootActor();
            } else {
                pParty->dropHeldItem();
            }
        } else if (!keyboardInputHandler->IsCastOnClickToggled()) {
            if (pActors[mon_id].GetActorsRelation(nullptr) == HOSTILITY_FRIENDLY && pActors[mon_id].ActorFriend()) {
                if (!in_range) {
                    pParty->dropHeldItem();
                } else if (pActors[mon_id].CanAct()) {
                    if (pParty->hasActiveCharacter()) {
                        InteractWithActor(mon_id);
                    } else {
                        // Do not interact with actors with no active character
                        engine->_statusBar->setEvent(LSTR_NOBODY_IS_IN_CONDITION);
                    }
                }
            } else {
                if (pParty->bTurnBasedModeOn && pTurnEngine->turn_stage == TE_MOVEMENT) {
                    pTurnEngine->flags |= TE_FLAG_8_finished;
                } else {
                    engine->_messageQueue->addMessageCurrentFrame(UIMSG_Attack, 0, 0);
                }
            }
        } else if (pParty->bTurnBasedModeOn && pTurnEngine->turn_stage == TE_MOVEMENT) {
            pParty->setAirborne(true);
        } else if (quickSpell != SPELL_NONE && IsSpellQuickCastableOnShiftClick(quickSpell)) {
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_CastQuickSpellAtActor, mon_id, 0);
        } else if (pParty->pPickedItem.itemId != ITEM_NULL) {
            pParty->dropHeldItem();
        } else if (!pParty->hasActiveCharacter()) {
            engine->_statusBar->setEvent(LSTR_NOBODY_IS_IN_CONDITION);
            pAudioPlayer->playUISound(SOUND_error);
        } else {
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_Attack, 0, 0);
        }
    } else if (pid.type() == OBJECT_Decoration) {
        int id = pid.id();
        if (distance - pDecorationTable->decoration(pLevelDecorations[id].uDecorationDescID)->uRadius < clickable_distance) {
            if (pParty->hasActiveCharacter()) {
                // Do not interact with decoration with no active character
                DecorationInteraction(id, pid);
            } else {
                engine->_statusBar->setEvent(LSTR_NOBODY_IS_IN_CONDITION);
            }
        } else {
            pParty->dropHeldItem();
        }
    } else if (pid.type() == OBJECT_Face && in_range) {
        int eventId = 0;

        if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
            if (!pIndoor->faces[pid.id()].Clickable()) {
                if (pParty->pPickedItem.itemId == ITEM_NULL) {
                    engine->_statusBar->nothingHere();
                } else {
                    pParty->dropHeldItem();
                }
                return;
            } else {
                eventId = pIndoor->faces[pid.id()].eventId;
            }
        } else if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
            const BLVFace &model = pOutdoor->face(pid);
            if (!model.Clickable()) {
                if (pParty->pPickedItem.itemId == ITEM_NULL) {
                    engine->_statusBar->nothingHere();
                } else {
                    pParty->dropHeldItem();
                }
                return;
            } else {
                eventId = model.eventId;
            }
        }

        if (pParty->hasActiveCharacter()) {
            runEvent(EvtContext(EVT_SOURCE_MAP, eventId, pid));
        } else {
            // Do not interact with faces with no active character
            engine->_statusBar->setEvent(LSTR_NOBODY_IS_IN_CONDITION);
        }
    } else {
        pParty->dropHeldItem();
    }
}

void Engine::toggleOverlays() {
    bool isEnabled = _overlaySystem.isEnabled();
    _overlaySystem.setEnabled(!isEnabled);
    if (!isEnabled) {
        // Opening overlay: suspend mouselook. No-op if it was already Disabled.
        mouse->SetMouseLook(Io::Mouse::MouseLookState::Suspended);
    } else {
        // Closing overlay: restore mouselook if it was suspended before we opened.
        mouse->RestoreMouseLook();
    }
}

bool Engine::isOverlayOpen() const {
    return _overlaySystem.isEnabled();
}

void Engine::disableOverlays() {
    _overlaySystem.setEnabled(false);
}

/*
Result::Code Game::PickKeyboard(bool bOutline, struct unnamed_F93E6C *a3, struct
unnamed_F93E6C *a4)
{
if (dword_4E28F8_PartyCantJumpIfTrue)
return Result::Generic;

pVis->PickKeyboard(a3, a4);
if (bOutline)
Game_outline_selection((int)this);
return Result::Success;
}
*/
// 4E28F8: using guessed type int current_screen_type;

void PlayButtonClickSound() {
    pAudioPlayer->playNonResetableSound(SOUND_StartMainChoice02);
}

//----- (0046BDC0) --------------------------------------------------------
void UpdateUserInput_and_MapSpecificStuff() {
    if (engineFlags & ENGINE_SKIP_NEXT_USER_INPUT) {
        engineFlags &= ~ENGINE_SKIP_NEXT_USER_INPUT;
        return;
    }

    UpdateObjects();

    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        BLV_UpdateUserInputAndOther();
    } else if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        ODM_UpdateUserInputAndOther();
    }

    checkDecorationEvents();
    evaluateAoeDamage();
}

//----- (004646F0) --------------------------------------------------------
void PrepareWorld(int _0_box_loading_1_fullscreen) {
    Vis *vis = EngineIocContainer::ResolveVis();

    CastSpellInfoHelpers::cancelSpellCastInProgress();
    gameTimer->setPaused(true);
    animTimer->setPaused(true);
    DoPrepareWorld(false, (_0_box_loading_1_fullscreen == 0) + 1);

    // Map load events and window teardown can un-pause the timers.
    gameTimer->setPaused(true);
    animTimer->setPaused(true);
    animTimer->setPaused(false);
    gameTimer->setPaused(false);
}

/**
 * Adds `FACE_CLICKABLE` to faces that the map data left unclickable although their event does something when run.
 * Pressure plates and faces triggered by objects or monsters are left alone. So are all faces of an event that such
 * a face triggers, unless another face of that event is already clickable.
 *
 * @param faces                         All faces of the location, with the map delta already applied.
 * @param events                        The location's events.
 */
static void repairClickableFaces(std::span<BLVFace> faces, const EvtProgram &events) {
    constexpr FaceAttributes triggers = FACE_PRESSURE_PLATE | FACE_TriggerByObject | FACE_TriggerByMonster;

    std::unordered_set<int> clickableEvents;
    std::unordered_set<int> triggeredEvents;
    for (const BLVFace &face : faces) {
        if (!face.eventId)
            continue;
        if (face.attributes & FACE_CLICKABLE)
            clickableEvents.insert(face.eventId);
        if (face.attributes & triggers)
            triggeredEvents.insert(face.eventId);
    }

    for (BLVFace &face : faces) {
        if (!face.eventId || (face.attributes & (FACE_CLICKABLE | triggers)))
            continue;
        if (triggeredEvents.contains(face.eventId) && !clickableEvents.contains(face.eventId))
            continue;
        if (events.isInteractive(face.eventId))
            face.attributes |= FACE_CLICKABLE;
    }
}

/**
 * @return                              Lowercased names of the bitmaps that the loaded level draws and that nothing
 *                                      holds when the load ends: the water animation, the frames of animated face
 *                                      textures, and the terrain tiles.
 */
static std::unordered_set<std::string> levelBitmapNames() {
    std::unordered_set<std::string> result;
    for (int i = 0; i < 7; i++)
        result.insert(fmt::format("hdwtr{:03}", i)); // The renderer starts every level's texture arrays with these.

    std::unordered_set<int> animationIds;
    for (const BLVFace &face : uCurrentlyLoadedLevelType == LEVEL_INDOOR ? pIndoor->faces : pOutdoor->faces)
        if (face.IsAnimated())
            animationIds.insert(face.animationId);
    for (int animationId : animationIds)
        for (const std::string &name : pTextureFrameTable->animationTextureNames(animationId))
            result.insert(ascii::toLower(name));

    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        std::unordered_set<int> tileIds;
        for (int y = 0; y < 127; y++)
            for (int x = 0; x < 127; x++)
                tileIds.insert(pOutdoor->pTerrain.tileIdByGrid({x, y}));
        for (int tileId : tileIds)
            result.insert(ascii::toLower(pTileTable->tile(tileId).textureName));
    }

    return result;
}

/**
 * @return                              Lowercased names in sprites.lod of the images that the actors, decorations
 *                                      and sprite objects of the loaded level show.
 */
static std::unordered_set<std::string> levelSpriteNames() {
    std::unordered_set<int> spriteIds;
    for (const Actor &actor : pActors)
        spriteIds.insert(actor.spriteIds.begin(), actor.spriteIds.end());

    bool seasonal = uCurrentlyLoadedLevelType == LEVEL_OUTDOOR && engine->config->graphics.SeasonsChange.value();
    for (const LevelDecoration &decoration : pLevelDecorations) {
        int spriteId = pDecorationTable->decoration(decoration.uDecorationDescID)->uSpriteID;
        spriteIds.insert(seasonal ? spriteIdForSeason(spriteId, pParty->uCurrentMonth) : spriteId);
    }

    for (const SpriteObject &object : pSpriteObjects)
        if (object.uObjectDescID)
            spriteIds.insert(pObjectTable->pObjects[object.uObjectDescID].uSpriteID);

    std::unordered_set<std::string> result;
    for (int spriteId : spriteIds)
        for (const std::string &name : pSpriteFrameTable->imageNames(spriteId))
            result.insert(ascii::toLower(name));
    return result;
}

//----- (00464866) --------------------------------------------------------
void DoPrepareWorld(bool bLoading, int _1_fullscreen_loading_2_box) {
    engine->ResetCursor_Palettes_LODs_Level_Audio_SFT_Windows();
    pGameLoadingUI_ProgressBar->Initialize(_1_fullscreen_loading_2_box == 1 ? GUIProgressBar::TYPE_Fullscreen : GUIProgressBar::TYPE_Box);

    engine->_OE_transientVariables.fill(0);
    assert(engine->_pendingTransition); // Nothing gets here without a map change in flight.
    assert(engine->_pendingTransition->map() != MAP_INVALID);
    MapId transitionMapId = engine->_pendingTransition->map();
    loadMapEventsAndStrings(transitionMapId);

    // TODO(captainurist): need to zero this one out when loading a save, but is this a proper place to do that?
    attackList.clear();
    // Clearing actors lists mean turn engine queue will have invalid actor ids
    std::erase_if(pTurnEngine->pQueue, [](const auto& item) { return item.uPackedID.type() == OBJECT_Actor; });
    int configLimit = engine->config->gameplay.MaxActors.value();
    ai_near_actors_targets_pid.resize(configLimit, Pid());
    ai_near_actors_ids.resize(configLimit);

    engine->SetUnderwater(isMapUnderwater(transitionMapId));

    // Need to reset this one. Pressure plates fire when the party's floor face changes, face ids are
    // per-map, and a leftover id could fire or suppress a plate right after the transition.
    pParty->floor_face_id = -1;

    engine->_currentLoadedMapId = transitionMapId;

    // `isMapIndoor`'s ranges are hardcoded to MM7's map ids (see MapEnumFunctions.h), so it is always false for MM8's
    // appended `MAP_MM8_*` ids. MM8 uses the `.blv`/`.odm` filename extension from mapstats.txt instead.
    bool isIndoorMap = gameType() == GAME_TYPE_MM8
        ? pMapTable->pInfos[transitionMapId].fileName.ends_with(".blv")
        : isMapIndoor(transitionMapId);
    if (isIndoorMap) {
        loadAndPrepareBLV(transitionMapId, bLoading);
    } else {
        loadAndPrepareODM(transitionMapId, bLoading);
    }

    // After the load, because the map delta overwrites face attributes. MM8's indoor faces keep the flags of the map data.
    if (!isIndoorMap)
        repairClickableFaces(pOutdoor->faces, engine->_localEventMap);
    else if (gameType() != GAME_TYPE_MM8)
        repairClickableFaces(pIndoor->faces, engine->_localEventMap);

    setNPCNamesOnLoad();
    engine->_461103_load_level_sub();
    if (engine->_currentLoadedMapId == MAP_BREEDING_ZONE || engine->_currentLoadedMapId == MAP_WALLS_OF_MIST) {
        // Monsters here give no exp and no gold, and their typed loot is replaced with untyped random
        // items. Item drops themselves stay. treasureDropChance and treasureLevel are untouched.
        for (Actor &actor : pActors) {
            actor.monsterInfo.treasureType = RANDOM_ITEM_ANY;
            actor.monsterInfo.goldDiceRolls = 0;
            actor.monsterInfo.exp = 0;
        }
    }

    // OE fix - reduce maximum allowed radius in the Lincoln to stop act actors getting stuck in tight corridors.
    if (engine->_currentLoadedMapId == MAP_LINCOLN)
        for (Actor& actor : pActors)
            actor.radius = std::min(actor.radius, static_cast<uint16_t>(140));

    // OE fix - replace spirit lash with bless for clerics of the moon in the temple of baa.
    if (engine->_currentLoadedMapId == MAP_TEMPLE_OF_BAA)
        for (Actor& actor : pActors)
            if (actor.monsterInfo.spell2Id == SPELL_SPIRIT_SPIRIT_LASH)
                actor.monsterInfo.spell2Id = SPELL_SPIRIT_BLESS;

    bDialogueUI_InitializeActor_NPC_ID = 0;
    engine->_pendingTransition.reset();

    // MM8 maps keep their puzzle state in map vars and doors, and their reload events reset both to the fresh-visit
    // values. A save load keeps the saved values.
    bool keepSavedPuzzleState = bLoading && gameType() == GAME_TYPE_MM8;
    auto savedMapVars = engine->_persistentVariables.mapVars;
    std::vector<std::pair<DoorState, Duration>> savedDoors;
    if (keepSavedPuzzleState && isIndoorMap)
        for (const BLVDoor &door : pIndoor->doors)
            savedDoors.emplace_back(door.state, door.timeSinceTriggered);

    onMapLoad();

    if (keepSavedPuzzleState) {
        engine->_persistentVariables.mapVars = savedMapVars;
        for (size_t i = 0; i < savedDoors.size(); i++) {
            pIndoor->doors[i].state = savedDoors[i].first;
            pIndoor->doors[i].timeSinceTriggered = savedDoors[i].second;
        }
    }

    // OE fix - onMapLoad() above runs the reload event of d11.evt, which zeroes the inserted key count in map var 18
    // on a save load too. The used pedestal flags in map vars 15 to 17 stay set, and a used pedestal exits its event
    // before the count check.
    // TODO(captainurist): move to a patched d11.evt.
    if (engine->_currentLoadedMapId == MAP_WALLS_OF_MIST) {
        auto &mapVars = engine->_persistentVariables.mapVars;
        mapVars[18] = (mapVars[15] != 0) + (mapVars[16] != 0) + (mapVars[17] != 0);
        if (mapVars[18] == 3) { // Doors 1 and 2 are the exit, the pedestal events open them at a count of three.
            switchDoorAnimation(1, DOOR_ACTION_OPEN);
            switchDoorAnimation(2, DOOR_ACTION_OPEN);
        }
    }

    pGameLoadingUI_ProgressBar->Progress();
    memset(&render->pBillboardRenderListD3D, 0, sizeof(render->pBillboardRenderListD3D));
    render->pSortedBillboardRenderListD3D.fill(nullptr);
    pGameLoadingUI_ProgressBar->Release();

    assets->releaseUnusedImagesExcept(levelBitmapNames(), levelSpriteNames());
}

//----- (004647AB) --------------------------------------------------------
void FinalInitialization() {
    InitializeTurnBasedAnimations(&stru_50C198);
}

void MM7_LoadLods() {
    // MM8's palettes are authored more saturated than MM6/MM7's, so the MM6/MM7-calibrated sliders would grey them out.
    if (gameType() == GAME_TYPE_MM8)
        engine->resources()->open();
    else
        engine->resources()->open(engine->config->graphics.Saturation.value(), engine->config->graphics.Lightness.value());

    // TODO(captainurist):
    // on error in `open` we had this:
    // Error(localization->str(LSTR_MIGHT_AND_MAGIC_VII_IS_HAVING_TROUBLE), localization->str(LSTR_REINSTALL_NECESSARY));
    // however, at this point localization isn't initialized yet, so this was a guaranteed crash.
    // Implement proper user-facing error reporting!
}

//----- (004651F4) --------------------------------------------------------
void Engine::MM7_Initialize() {
    grng->seed(platform->tickCount());
    vrng->seed(platform->tickCount());

    gameTimer = new Timer();

    pParty = new Party();

    pParty->pHirelings.fill(NPCData());
    pParty->eyeLevel = engine->config->gameplay.PartyEyeLevel.value();
    pParty->height = engine->config->gameplay.PartyHeight.value();
    pParty->walkSpeed = engine->config->gameplay.PartyWalkSpeed.value();

    _messageQueue = std::make_unique<GUIMessageQueue>();

    MM6_Initialize();

    _statusBar = std::make_unique<StatusBar>();

    MM7_LoadLods();

    localization = new Localization();
    localization->initialize();

    pSpriteFrameTable = new SpriteFrameTable;
    deserialize(engine->resources()->eventsData("dsft.bin"), pSpriteFrameTable);

    pTextureFrameTable = new TextureFrameTable;
    deserialize(engine->resources()->eventsData("dtft.bin"), pTextureFrameTable);

    pTileTable = new TileTable;
    deserialize(engine->resources()->eventsData("dtile.bin"), pTileTable);

    pPortraitFrameTable = new PortraitFrameTable;
    deserialize(engine->resources()->eventsData("dpft.bin"), pPortraitFrameTable);

    pIconsFrameTable = new IconFrameTable;
    deserialize(engine->resources()->eventsData("dift.bin"), pIconsFrameTable);

    pDecorationTable = new DecorationTable;
    deserialize(engine->resources()->eventsData("ddeclist.bin"), pDecorationTable);

    pObjectTable = new ObjectTable;
    deserialize(engine->resources()->eventsData("dobjlist.bin"), pObjectTable);
    // MM8's dobjlist.bin files the Mind Blast bolt and its impact under ids 6030/6031, MM7's under 6010/6011.
    // `SpriteId` is MM7's, so without this the lookup finds nothing and the spell launches no bolt.
    if (pObjectTable->ObjectIDByItemID(SPRITE_SPELL_MIND_MIND_BLAST) == 0) {
        for (ObjectData &object : pObjectTable->pObjects) {
            if (object.uObjectID == SPRITE_SPELL_MIND_TELEPATHY)
                object.uObjectID = SPRITE_SPELL_MIND_MIND_BLAST;
            else if (std::to_underlying(object.uObjectID) == std::to_underlying(SPRITE_SPELL_MIND_TELEPATHY) + 1)
                object.uObjectID = SPRITE_SPELL_MIND_MIND_BLAST_IMPACT;
        }
    }

    pMonsterTable = new MonsterTable;
    deserialize(engine->resources()->eventsData("dmonlist.bin"), pMonsterTable);

    pOverlayTable = std::make_unique<OverlayTable>();
    deserialize(engine->resources()->eventsData("doverlay.bin"), pOverlayTable.get());

    pSoundList = new SoundList;
    deserialize(engine->resources()->eventsData("dsounds.bin"), pSoundList);

    if (!config->debug.NoSound.value())
        pAudioPlayer->Initialize();

    pMediaPlayer = new MPlayer();
    pMediaPlayer->Initialize();

    if (engine->config->graphics.GenerateTiles.value())
        engine->resources()->addGeneratedTiles(pTileTable);

    engineFlags |= ENGINE_ESCAPE_ENABLED;
}

//----- (00465D0B) --------------------------------------------------------
void Engine::SecondaryInitialization() {
    mouse->Initialize();

    pMapTable = new MapTable();
    pMapTable->Initialize(engine->resources()->eventsText("MapStats.txt"), *pMonsterTable);

    pMonsterStats = new MonsterStats();
    pMonsterStats->Initialize(engine->resources()->eventsText("monsters.txt"));
    pMonsterStats->InitializePlacements(engine->resources()->eventsText("placemon.txt"));

    pSpellStats = new SpellStats();
    pSpellStats->Initialize(engine->resources()->eventsText("spells.txt"));

    pHostilityTable = new HostilityTable();
    pHostilityTable->Initialize(engine->resources()->eventsText("hostile.txt"));

    pHistoryTable = new HistoryTable();
    pHistoryTable->Initialize(engine->resources()->eventsText("history.txt"));

    pItemTable = new ItemTable();
    pItemTable->Initialize(engine->resources());

    initializeHouses(engine->resources()->eventsText("2dEvents.txt"));
    // MM8 ships its transport network as two loose tables under `Data/Tables` instead of compiling
    // it into the executable the way MM7 does. Nothing read them, so every MM8 boat and caravan fell
    // through to an MM7 row and offered no destinations at all. An MM7 install has no such files and
    // gets empty blobs here, which leaves its own compiled-in table in charge.
    initializeTransportMm8(dfs->exists("data/tables/transport index.txt")
                               ? dfs->read("data/tables/transport index.txt") : Blob(),
                           dfs->exists("data/tables/transport locations.txt")
                               ? dfs->read("data/tables/transport locations.txt") : Blob());

    // TODO(captainurist): try resurrecting the food / gold animations using resource files from MM6?
    //for (unsigned i = 0; i < 4; ++i) {
    //    static const char *pUIAnimNames[4] = {"glow03", "glow05", "torchA", "wizeyeA"};
    //    static unsigned short _4E98D0[4][4] = { {479, 0, 329, 0}, {585, 0, 332, 0}, {468, 0, 0, 0}, {606, 0, 0, 0} };
    //
    //    // pUIAnims[i]->uIconID = pIconsFrameTable->FindIcon(pUIAnimNames[i]);
    //    pUIAnims[i]->icon = pIconsFrameTable->GetIcon(pUIAnimNames[i]);
    //
    //    pUIAnims[i]->uAnimLength = 0_ticks;
    //    pUIAnims[i]->uAnimTime = 0_ticks;
    //    pUIAnims[i]->x = _4E98D0[i][0];
    //    pUIAnims[i]->y = _4E98D0[i][2];
    //}

    spell_fx_renedrer->loadEffectBitmaps();

    pNPCStats = new NPCStats();
    pNPCStats->Initialize(engine->resources());

    // MM8's own table of recruitable companions. Not shipped for MM7 (or any other game type) -
    // `eventsText` returns an empty blob then, which `initializeRosterMm8` leaves `rosterMm8` empty
    // for, same convention `initializeTransportMm8` above already uses.
    initializeRosterMm8(engine->resources()->eventsText("roster.txt"));
    // The packs the original's heroes join with: the new-game party record holds them, `roster.txt` names one item only.
    if (!rosterMm8.empty() && dfs->exists("data/new.lod"))
        loadRosterStartItems_MM8(dfs->read("data/new.lod"));

    initializeQuests(engine->resources()->eventsText("quests.txt"));
    initializeAutonotes(engine->resources()->eventsText("autonote.txt"));
    initializeAwards(engine->resources()->eventsText("awards.txt"));
    initializeTransitions(engine->resources()->eventsText("trans.txt"));
    initializeMerchants(engine->resources()->eventsText("merchant.txt"));
    initializeMessageScrolls(engine->resources()->eventsText("scroll.txt"));
    initializeChests();

    engine->_globalEventMap = EvtProgram::load(engine->resources()->eventsData("global.evt"));

    Initialize_GamesLOD_NewLOD();
}

void Engine::Initialize() {
    _indoor = std::make_unique<IndoorLocation>();
    _outdoor = std::make_unique<OutdoorLocation>();
    _stationaryLights = std::make_unique<LightsStack_StationaryLight_>();
    _mobileLights = std::make_unique<LightsStack_MobileLight_>();

    ::pIndoor = _indoor.get();
    ::pOutdoor = _outdoor.get();
    ::pStationaryLightsStack = _stationaryLights.get();
    ::pMobileLightsStack = _mobileLights.get();

    MM7_Initialize();

    gameTimer->setPaused(true);

    GUIWindow::InitializeGUI();
}

//----- (00466082) --------------------------------------------------------
void MM6_Initialize() {
    viewparams = std::make_unique<ViewingParams>();
    pAudioPlayer = std::make_unique<AudioPlayer>();
}

//----- (00464479) --------------------------------------------------------
void Engine::ResetCursor_Palettes_LODs_Level_Audio_SFT_Windows() {
    if (mouse)
        mouse->SetCursorImage("MICON1");

    // Billboards are used in hit tests, and they point at images that the next level load can free.
    uNumBillboardsToDraw = 0; // Entries used in `pBillboardRenderList`.
    render->uNumBillboardsToDraw = 0; // Entries used in `pBillboardRenderListD3D`.

    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        pIndoor->Release();
    } else if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        pOutdoor->Release();
    }

    particle_engine->ResetParticles();
    pSpriteFrameTable->resetLoadedSprites();
    pTextureFrameTable->resetLoadedTextures();
    spell_fx_renedrer->resetProjectiles();

    pAudioPlayer->stopSounds();
    uCurrentlyLoadedLevelType = LEVEL_NULL;
    pParty->armageddon_timer = 0_ticks;

    windowManager.DeleteAllVisibleWindows();
    equipmentHitMap.clear();
}

//----- (00461103) --------------------------------------------------------
void Engine::_461103_load_level_sub() {
    if (engine->config->debug.NoActors.value()) {
        pActors.clear();
        nextActorReuseScanStart = 0;
    }

    GenerateItemsInChest();
    pGameLoadingUI_ProgressBar->Progress();
    pParty->arenaState = ARENA_STATE_INITIAL;
    pParty->arenaLevel = ARENA_LEVEL_INVALID;
    pNPCStats->uNewlNPCBufPos = 0;

    for (Actor &actor : pActors) {
        // In MM7 the weakest tier is rats/bats that never talk. In MM8 each species' lowest tier is its
        // "<Species> Peasant" variant (Lizardman Peasant is monsters.txt id 1), and EnglishT.lod's npcdata.txt
        // has portrait-template rows 516-527 for these ids, so they talk like any other peasant
        // (see mm8PeasantPortraitIdForMonsterId).
        if (gameType() == GAME_TYPE_MM7 && monsterTierForMonsterId(actor.monsterInfo.id) == MONSTER_TIER_A)
            continue; // Weakest peasants are just peasants.

        if (actor.npcId && actor.npcId < 5000)
            continue;

        if (isPeasant(actor.monsterInfo.id)) {
            // `pAdditionalNPC` is a fixed 100-slot buffer from MM7's save-game format (`pOriginalNPCData` has a
            // matching 500-slot cap, see NPCTable.cpp). MM8 maps can place more than 100 peasant-tier actors,
            // so the bounds check below is required.
            if (pNPCStats->uNewlNPCBufPos >= static_cast<int>(pNPCStats->pAdditionalNPC.size())) {
                MM_WARNING("Engine: dropping additional NPC for actor, doesn't fit in a {}-slot table", pNPCStats->pAdditionalNPC.size());
                actor.npcId = 0;
                continue;
            }

            pNPCStats->InitializeAdditionalNPCs(
                &pNPCStats->pAdditionalNPC[pNPCStats->uNewlNPCBufPos],
                actor.monsterInfo.id, HOUSE_INVALID, engine->_currentLoadedMapId);
            actor.npcId = pNPCStats->uNewlNPCBufPos + 5000;
            pNPCStats->uNewlNPCBufPos++;
            continue;
        }

        actor.npcId = 0;
    }

    pGameLoadingUI_ProgressBar->Progress();

    pGameLoadingUI_ProgressBar->Progress();

    if (engine->config->debug.NoActors.value()) {
        pActors.clear();
        nextActorReuseScanStart = 0;
    }
    if (engine->config->debug.NoDecorations.value())
        pLevelDecorations.clear();
    initDecorationEvents();

    pGameLoadingUI_ProgressBar->Progress();

    pCamera3D->vCameraPos.x = 0;
    pCamera3D->vCameraPos.y = 0;
    pCamera3D->vCameraPos.z = 100;
    pCamera3D->_viewPitch = 0;
    pCamera3D->_viewYaw = 0;
    if (pParty->pPickedItem.itemId != ITEM_NULL)
        mouse->SetCursorBitmapFromItemID(pParty->pPickedItem.itemId);
}

//----- (0042F3D6) --------------------------------------------------------
void InitializeTurnBasedAnimations(void *_this) {
    uSpriteID_Spell11 = pSpriteFrameTable->FastFindSprite("spell11");

    turnBasedOverlay.loadIcons();
}

//----- (0046BDA8) --------------------------------------------------------
int GetGravityStrength() {
    return engine->config->gameplay.Gravity.value();
}

void sub_44861E_set_texture_indoor(unsigned int uFaceCog, std::string_view filename) {
    for (unsigned i = 0; i < pIndoor->faces.size(); ++i)
        if (pIndoor->faces[i].cogNumber == uFaceCog)
            pIndoor->faces[i].SetTexture(filename);
}

void sub_44861E_set_texture_outdoor(unsigned int uFaceCog, std::string_view filename) {
    for (BLVFace &face : pOutdoor->faces)
        if (face.cogNumber == uFaceCog)
            face.SetTexture(filename);
}

void setTexture(unsigned int uFaceCog, std::string_view pFilename) {
    if (uFaceCog) {
        // unsigned int texture = pBitmaps_LOD->LoadTexture(pFilename);
        // if (texture != -1)
        {
            if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
                sub_44861E_set_texture_indoor(uFaceCog, pFilename);
            } else {
                sub_44861E_set_texture_outdoor(uFaceCog, pFilename);
            }
        }
    }
}

void setFacesBit(int sCogNumber, FaceAttribute bit, int on) {
    if (sCogNumber) {
        if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
            for (unsigned i = 0; i < pIndoor->faces.size(); ++i) {
                if (pIndoor->faces[i].cogNumber == sCogNumber) {
                    if (on) {
                        pIndoor->faces[i].attributes |= bit;
                    } else {
                        pIndoor->faces[i].attributes &= ~bit;
                    }
                }
            }
        } else {
            for (BLVFace &face : pOutdoor->faces) {
                if (face.cogNumber == sCogNumber) {
                    if (on) {
                        face.attributes |= bit;
                    } else {
                        face.attributes &= ~bit;
                    }
                }
            }
        }
    }
}

void setDecorationSprite(uint16_t uCog, bool isVisible, std::string_view pFileName) {
    for (size_t i = 0; i < pLevelDecorations.size(); i++) {
        if (pLevelDecorations[i].uCog == uCog) {
            if (!pFileName.empty() && pFileName != "0")
                pLevelDecorations[i].uDecorationDescID = pDecorationTable->decorationId(pFileName);

            if (isVisible) {
                pLevelDecorations[i].uFlags &= ~LEVEL_DECORATION_INVISIBLE;
            } else {
                pLevelDecorations[i].uFlags |= LEVEL_DECORATION_INVISIBLE;
            }
        }
    }
}

//----- (004356FF) --------------------------------------------------------
void back_to_game() {
    holdingMouseRightButton = false;
    rightClickItemActionPerformed = false;
    identifyOrRepairReactionPlayed = false;
    monsterIdReactionPlayed = false;

    pGUIWindow_ScrollWindow = nullptr;

    if (current_screen_type == SCREEN_GAME && sCurrentMenuID == MENU_NONE && !pGUIWindow_CastTargetedSpell)
        gameTimer->setPaused(false);
}

//----- (00494035) --------------------------------------------------------
void _494035_timed_effects__water_walking_damage__etc(Duration dt) {
    Time oldTime = pParty->GetPlayingTime();
    Time newTime = oldTime + dt;
    pParty->GetPlayingTime() = newTime;

    CivilTime time = pParty->GetPlayingTime().toCivilTime();
    pParty->uCurrentTimeSecond = time.second;
    pParty->uCurrentMinute = time.minute;
    pParty->uCurrentHour = time.hour;
    pParty->uCurrentMonthWeek = time.week - 1;
    pParty->uCurrentDayOfMonth = time.day - 1;
    pParty->uCurrentMonth = time.month - 1;
    pParty->uCurrentYear = time.year;

    // New day dawns at 3am.
    Time next3am = Time::fromDurationSinceSilence((oldTime.toDurationSinceSilence() - Duration::fromHours(3)).roundedUp(Duration::fromDays(1)) + Duration::fromHours(3));
    if (oldTime < next3am && newTime >= next3am) {
        pParty->pHirelings[0].hasUsedAbility = false;
        pParty->pHirelings[1].hasUsedAbility = false;

        for (unsigned i = 0; i < pNPCStats->uNumNewNPCs; ++i)
            pNPCStats->pNPCData[i].hasUsedAbility = false;

        ++pParty->days_played_without_rest;
        if (pParty->days_played_without_rest > 1) {
            for (int i = 0; i < pParty->activeCharacterCount(); i++)
                pParty->pCharacters[i].SetCondWeakWithBlockCheck(0);

            // starving
            if (pParty->GetFood() > 0) {
                pParty->TakeFood(1);
            } else {
                for (int i = 0; i < pParty->activeCharacterCount(); i++) {
                    Character &character = pParty->pCharacters[i];
                    character.health = character.health / (pParty->days_played_without_rest + 1) + 1;
                }
            }

            // players go insane without rest
            if (pParty->days_played_without_rest > 3) {
                for (int i = 0; i < pParty->activeCharacterCount(); i++) {
                    Character &character = pParty->pCharacters[i];
                    character.resetTempBonuses();
                    if (!character.IsPetrified() && !character.IsEradicated() && !character.IsDead()) {
                        if (grng->random(100) < 5 * pParty->days_played_without_rest)
                            character.SetCondDeadWithBlockCheck(0);
                        if (grng->random(100) < 10 * pParty->days_played_without_rest)
                            character.SetCondInsaneWithBlockCheck(0);
                    }
                }
            }
        }
        if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR)
            pOutdoor->SetFog();

        for (int i = 0; i < pParty->activeCharacterCount(); i++) {
            Character &character = pParty->pCharacters[i];
            character.uNumDivineInterventionCastsThisDay = 0;
            character.uNumArmageddonCasts = 0;
            character.uNumFireSpikeCasts = 0; // TODO(pskelton): adding this here for now but behaviour around firespike permanence needs checking
        }
    }

    // Test-only lava hp tracking. Any hp rise since the last sample counts as a heal, a fall as damage. A heal and a hit
    // in the same sampling window net out. When the character's real max hp moves (a level-up, an item), tracking
    // restarts at the new max, so the hp the move added is not counted as a heal.
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        Character &character = pParty->pCharacters[i];
        if (!character._survivableConditions)
            continue;
        if (character.GetRetailMaxHealth() != character._ledgerRetail) {
            character._ledgerRetail = character.GetRetailMaxHealth();
            character._lavaHp = character._ledgerRetail;
            character._ledgerHealth = character.health;
        } else if (character.health > character._ledgerHealth) {
            character._lavaHp = std::min<int64_t>(character._lavaHp + (character.health - character._ledgerHealth), character.GetRetailMaxHealth());
        }
    }

    // TODO(pskelton): do water and lava damage need to be more accurate to dt?
    // water damage
    if (pParty->uFlags & PARTY_FLAG_WATER_DAMAGE && pParty->_6FC_water_lava_timer < pParty->GetPlayingTime()) {
        pParty->_6FC_water_lava_timer = pParty->GetPlayingTime() + 128_ticks;
        for (int i = 0; i < pParty->activeCharacterCount(); i++) {
            Character &character = pParty->pCharacters[i];
            if (character.wearsItem(ITEM_RELIC_HARECKS_LEATHER) ||
                character.wearsEnchantedItem(ITEM_ENCHANTMENT_OF_WATER_WALKING) ||
                character.pCharacterBuffs[CHARACTER_BUFF_WATER_WALK].Active()) {
                character.playEmotion(PORTRAIT_SMILE, 0_ticks);
            } else if (!character.hasUnderwaterSuitEquipped()) {
                int64_t lostBefore = character._hpLost;
                character.receiveDamage((int64_t)character.GetRetailMaxHealth() * 0.1, DAMAGE_FIRE); // TODO(pskelton): fire damage?
                character._drownDamage += character._hpLost - lostBefore;
                engine->_statusBar->setEventShort(LSTR_YOU_ARE_DROWNING);
            } else {
                character.playEmotion(PORTRAIT_SMILE, 0_ticks);
            }
        }
    }

    // lava damage
    if (pParty->uFlags & PARTY_FLAG_BURNING && pParty->_6FC_water_lava_timer < pParty->GetPlayingTime()) {
        pParty->_6FC_water_lava_timer = pParty->GetPlayingTime() + 128_ticks;

        for (int i = 0; i < pParty->activeCharacterCount(); i++) {
            Character &character = pParty->pCharacters[i];
            int64_t lostBefore = character._hpLost;
            character.receiveDamage((int64_t)character.GetRetailMaxHealth() * 0.1, DAMAGE_FIRE);  // the character's real max hp
            character._burnTicks++;
            character._lavaDamage += character._hpLost - lostBefore;
            if (character._survivableConditions)
                character._lavaHp -= character._hpLost - lostBefore;
        }
        engine->_statusBar->setEventShort(LSTR_YOU_ARE_BURNING);
    }

    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        pParty->pCharacters[i]._ledgerHealth = pParty->pCharacters[i].health;  // The next heal sample's baseline

    RegeneratePartyHealthMana();

    // TODO(captainurist): #time drop once we move to msecs in duration.
    Duration recoveryTimeDt = dt;
    recoveryTimeDt += pParty->_roundingDt;
    pParty->_roundingDt = 0_ticks;
    if (pParty->uFlags2 & PARTY_FLAGS_2_RUNNING && recoveryTimeDt > 0_ticks) {  // half recovery speed if party is running
        pParty->_roundingDt = recoveryTimeDt % 2_ticks;
        recoveryTimeDt /= 2;
    }

    unsigned numPlayersCouldAct = pParty->activeCharacterCount();
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        Character &character = pParty->pCharacters[i];
        if (character.timeToRecovery && recoveryTimeDt > 0_ticks)
            character.Recover(recoveryTimeDt);

        if (character.GetBaseEndurance() + character.health >= 1 ||
            character.pCharacterBuffs[CHARACTER_BUFF_PRESERVATION].Active()) {
            if (character.health < 1)
                character.SetCondition(CONDITION_UNCONSCIOUS, 0);
        } else {
            character.SetCondition(CONDITION_DEAD, 0);
        }

        if (!character.CanAct())
            --numPlayersCouldAct;

        if (character.pCharacterBuffs[CHARACTER_BUFF_HASTE].isExpired(newTime))
            character.SetCondition(CONDITION_WEAK, 0);

        for (SpellBuff &buff : character.pCharacterBuffs)
            if (buff.isExpired(newTime))
                buff.Reset();
    }

    if (pParty->pPartyBuffs[PARTY_BUFF_HASTE].isExpired(newTime)) {
        for (int i = 0; i < pParty->activeCharacterCount(); i++)
            pParty->pCharacters[i].SetCondition(CONDITION_WEAK, 0);
    }

    for (SpellBuff &buff : pParty->pPartyBuffs)
        if (buff.isExpired(newTime))
            buff.Reset();

    // Check if Fly/Water Walk caster can act
    for (PartyBuff buffIdx : {PARTY_BUFF_WATER_WALK, PARTY_BUFF_FLY}) {
        SpellBuff *pBuff = &pParty->pPartyBuffs[buffIdx];
        if (!pBuff->Active())
            continue;

        if (!pBuff->isGM) {
            if (!pParty->pCharacters[pBuff->caster].CanAct()) {
                pBuff->Reset();
                if (buffIdx == PARTY_BUFF_FLY)
                    pParty->bFlying = false;
            }
        }
    }

    maybeWakeSoloSurvivor();
    updatePartyDeathState();
    dropFocusFromIncapacitatedCharacter();
}

void maybeWakeSoloSurvivor() {
    if (current_screen_type == SCREEN_REST)
        return;

    if (pParty->canActCount() != 0)
        return;

    // Try waking up a single character.
    for (int i = 0; i < pParty->activeCharacterCount(); ++i) {
        Character &character = pParty->pCharacters[i];
        if (character.conditions.has(CONDITION_SLEEP)) {
            if (character.conditions.hasNone({ CONDITION_PARALYZED, CONDITION_UNCONSCIOUS, CONDITION_DEAD, CONDITION_PETRIFIED, CONDITION_ERADICATED })) {
                character.conditions.reset(CONDITION_SLEEP);
                pParty->setActiveToFirstCanAct();
                break;
            }
        }
    }
}

void updatePartyDeathState() {
    if (current_screen_type != SCREEN_REST && pParty->canActCount() == 0)
        uGameState = GAME_STATE_PARTY_DIED;
}

void dropFocusFromIncapacitatedCharacter() {
    if (current_screen_type != SCREEN_REST && pParty->hasActiveCharacter() && !pParty->activeCharacter().CanAct())
        pParty->switchToNextActiveCharacter();
}

void RegeneratePartyHealthMana() {
    Duration newTime = pParty->GetPlayingTime().toDurationSinceSilence();
    Duration oldTime = pParty->last_regenerated.toDurationSinceSilence();

    // Calculate the number of 5-min ticks that have passed. E.g. there is only one 5-min tick between 1 and 9.
    // Do a single run of the logic below.

    auto ticksBetween = [](Duration lo, Duration hi, Duration interval) {
        // Calculate # of interval-spaced ticks in [lo, hi).
        Duration loUp = lo.roundedUp(interval);
        Duration hiDn = (hi - 1_ticks).roundedDown(interval);
        return (hiDn - loUp) / interval + 1;
    };

    int ticks5 = ticksBetween(oldTime, newTime, Duration::fromMinutes(5));
    if (ticks5 <= 0)
        return;

    // TODO: actually this looks like it never triggers.
    // we get cursed_times, which is a time the character was cursed since the start of the game (a very large number),
    // and compare it with times_triggered, which is a small number

    // See #123 for discussion about this logic.
    // Curse processing seems to be broken here.
#if 0
    // chance to flight break due to a curse
    if (pParty->FlyActive()) {
        if (pParty->bFlying) {
            if (!(pParty->pPartyBuffs[PARTY_BUFF_FLY].uFlags & 1)) {
                // uPower is 0 for GM, 1 for every other skill level
                unsigned short spell_power = times_triggered * pParty->pPartyBuffs[PARTY_BUFF_FLY].uPower;

                int caster = pParty->pPartyBuffs[PARTY_BUFF_FLY].uCaster - 1;
                GameTime cursed_times = pParty->pCharacters[caster].conditions.Get(CONDITION_CURSED);
                if (cursed_times.Valid() && cursed_times.value < spell_power) {
                    // TODO: cursed_times was a pointer before, and we had cursed_times = 0 here,
                    // was this meant to cancel the curse?
                    pParty->uFlags &= 0xFFFFFFBF;
                    pParty->bFlying = false;
                }
            }
        }
    }
#endif

    // See #123 for discussion about this logic.
    // And also current code seems to be broken because it plainly curses Water Walk caster.
#if 0
    // chance to waterwalk drowning due to a curse
    if (pParty->WaterWalkActive()) {
        if (pParty->uFlags & PARTY_FLAG_STANDING_ON_WATER) {
            if (!(pParty->pPartyBuffs[PARTY_BUFF_WATER_WALK].uFlags & 1)) {  // taking on water
                int caster = pParty->pPartyBuffs[PARTY_BUFF_WATER_WALK].uCaster - 1;
                GameTime cursed_times = pParty->pCharacters[caster].conditions.Get(CONDITION_CURSED);
                cursed_times.value -= times_triggered;
                if (cursed_times.value <= 0) {
                    cursed_times.value = 0;
                    pParty->uFlags &= ~PARTY_FLAG_STANDING_ON_WATER;
                }
                pParty->pCharacters[caster].conditions.set(CONDITION_CURSED, cursed_times);
            }
        }
    }
#endif

    // Mana drain from flying
    // GM does not drain
    if (!engine->config->debug.AllMagic.value() && pParty->FlyActive() && !pParty->pPartyBuffs[PARTY_BUFF_FLY].isGM) {
        if (pParty->bFlying) {
            int caster = pParty->pPartyBuffs[PARTY_BUFF_FLY].caster;
            pParty->pCharacters[caster].mana = std::max(0, pParty->pCharacters[caster].mana - ticks5);
        }
    }

    // Mana drain from water walk
    // GM does not drain
    if (!engine->config->debug.AllMagic.value() && pParty->WaterWalkActive() && !pParty->pPartyBuffs[PARTY_BUFF_WATER_WALK].isGM) {
        if (pParty->uFlags & PARTY_FLAG_STANDING_ON_WATER) {
            int caster = pParty->pPartyBuffs[PARTY_BUFF_WATER_WALK].caster;

            int ticksW = ticks5;
            // Vanilla bug: Water Walk drains mana with the same speed as Fly.
            if (engine->config->gameplay.FixWaterWalkManaDrain.value())
                ticksW = ticksBetween(oldTime, newTime, Duration::fromMinutes(20));

            pParty->pCharacters[caster].mana = std::max(0, pParty->pCharacters[caster].mana - ticksW);
        }
    }

    // Immolation fire spell aura damage.
    // Note that immolation hits only once, even if we have more than 1 tick. This is intentional, because why would you
    // care about immolation if you're traveling, or if you're in jail? You won't be getting several ticks here during
    // normal gameplay.
    if (pParty->ImmolationActive()) {
        SpriteObject spellSprite;
        spellSprite.containing_item.Reset();
        spellSprite.spell_level = pParty->pPartyBuffs[PARTY_BUFF_IMMOLATION].power;
        spellSprite.spell_skill = pParty->ImmolationSkillLevel();
        spellSprite.spriteId = SPRITE_SPELL_FIRE_IMMOLATION;
        spellSprite.uSpellID = SPELL_FIRE_IMMOLATION;
        spellSprite.uObjectDescID = pObjectTable->ObjectIDByItemID(SpellSpriteMapping[SPELL_FIRE_IMMOLATION]);
        spellSprite.field_60_distance_related_prolly_lod = 0;
        spellSprite.uAttributes = 0;
        spellSprite.uSectorID = 0;
        spellSprite.timeSinceCreated = 0_ticks;
        int caster = pParty->pPartyBuffs[PARTY_BUFF_IMMOLATION].caster;
        if (caster == -1) // Cast by a map event, or loaded from a vanilla save.
            caster = pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : 0;
        spellSprite.spell_caster_pid = Pid::character(caster);
        spellSprite.uFacing = 0;

        int actorsAffectedByImmolation[100];
        size_t numberOfActorsAffected = pParty->immolationAffectedActors(actorsAffectedByImmolation, 100, 307);
        int totalDmg = 0; int hitCount = 0;
        for (size_t idx = 0; idx < numberOfActorsAffected; ++idx) {
            int actorID = actorsAffectedByImmolation[idx];
            spellSprite.vPosition.x = pActors[actorID].pos.x;
            spellSprite.vPosition.y = pActors[actorID].pos.y;
            spellSprite.vPosition.z = pActors[actorID].pos.z;
            spellSprite.spell_target_pid = Pid(OBJECT_Actor, actorID);
            int thisDmg = Actor::DamageMonsterFromParty(Pid(OBJECT_Sprite, spellSprite.Create(0, 0, 0, 0)), actorID, Vec3f());
            if (thisDmg) hitCount++;
            totalDmg += thisDmg;
        }

        // Override status bar
        if (engine->config->settings.ShowHits.value() && totalDmg > 0)
            engine->_statusBar->setEvent(LSTR_IMMOLATION_DAMAGE, totalDmg, hitCount);
    }

    for (Character &character : pParty->pCharacters) {
        if (character.conditions.hasAny({CONDITION_DEAD, CONDITION_ERADICATED}))
            continue; // No HP/MP regen/drain for dead characters.

        RegenData thisChar;
        // Item regeneration
        for (InventoryEntry item : character.inventory.functionalEquipment()) {
            if (!isRegular(item->itemId)) {
                // These 4 ids resolve to unrelated real MM8 artifacts/relics after the items.txt block-shift
                // (not Ethric's Staff/Hermes Sandals/Mind's Eye/Hero's Belt), so they only apply to MM7.
                if (gameType() == GAME_TYPE_MM7) {
                    if (item->itemId == ITEM_RELIC_ETHRICS_STAFF) {
                        bool undead = character.classType == CLASS_LICH || character.conditions.has(CONDITION_ZOMBIE);
                        if (!undead) // Vanilla bug: the staff drained every wielder, while its description only has it drain mortals.
                            character.health -= ticks5;
                    }
                    if (item->itemId == ITEM_ARTIFACT_HERMES_SANDALS) {
                        thisChar.hpRegen++;
                        thisChar.spRegen++;
                    }
                    if (item->itemId == ITEM_ARTIFACT_MINDS_EYE)
                        thisChar.spRegen++;
                    if (item->itemId == ITEM_ARTIFACT_HEROS_BELT)
                        thisChar.hpRegen++;
                }
            } else {
                ItemEnchantment special_enchantment = item->specialEnchantment;
                if (special_enchantment == ITEM_ENCHANTMENT_OF_REGENERATION
                    || special_enchantment == ITEM_ENCHANTMENT_OF_LIFE
                    || special_enchantment == ITEM_ENCHANTMENT_OF_PHOENIX
                    || special_enchantment == ITEM_ENCHANTMENT_OF_TROLL) {
                    thisChar.hpRegen++;
                }

                if (special_enchantment == ITEM_ENCHANTMENT_OF_MANA
                    || special_enchantment == ITEM_ENCHANTMENT_OF_ECLIPSE
                    || special_enchantment == ITEM_ENCHANTMENT_OF_UNICORN) {
                    thisChar.spRegen++;
                }

                if (special_enchantment == ITEM_ENCHANTMENT_OF_PLENTY) {
                    thisChar.hpRegen++;
                    thisChar.spRegen++;
                }
            }
        }

        // Regeneration buff.
        if (character.pCharacterBuffs[CHARACTER_BUFF_REGENERATION].Active())
            thisChar.hpSpellRegen = 5 * character.pCharacterBuffs[CHARACTER_BUFF_REGENERATION].power;

        // Warlock mana regen.
        if (PartyHasDragon() && character.classType == CLASS_WARLOCK)
            thisChar.spRegen++;

        // Lich mana/health drain/regen.
        if (character.classType == CLASS_LICH) {
            bool lich_has_jar = false;
            for (InventoryEntry jar : character.inventory.entries(ITEM_QUEST_LICH_JAR_FULL))
                if (jar->lichJarCharacterIndex == character.characterIndex())
                    lich_has_jar = true;

            if (lich_has_jar) {
                thisChar.spRegen++;
            } else {
                character.health = std::min(character.health, std::max(character.GetMaxHealth() / 2, character.health - 2 * ticks5));
                character.mana = std::min(character.mana, std::max(character.GetMaxMana() / 2, character.mana - 2 * ticks5));
            }
        }

        // MM8 Troll race innate ability (see CharacterMM8Abilities.h): Trolls start with the
        // Regeneration skill, slowly healing hp every tick. Gated on game type and race.
        if (gameType() == GAME_TYPE_MM8 && character.GetRace() == RACE_MM8_TROLL) {
            thisChar.hpRegen += mm8TrollRegenerationHpPerTick();
        }

        character.tickRegeneration(ticks5, thisChar);

        // Zombie mana/health drain.
        if (character.conditions.has(CONDITION_ZOMBIE)) {
            character.health = std::min(character.health, std::max(character.GetMaxHealth() / 2, character.health - ticks5));
            character.mana = std::max(0, character.mana - ticks5);
        }

        // Wake up unconscious chars due to hp regen.
        if (character.health > 0 && character.conditions.has(CONDITION_UNCONSCIOUS))
            character.conditions.reset(CONDITION_UNCONSCIOUS);

        // Knock out / kill chars due to hp drain.
        if (character.health <= 0) {
            int enduranceCheck = character.health + character.GetBaseEndurance();
            Condition targetCondition = enduranceCheck >= 1 || character.pCharacterBuffs[CHARACTER_BUFF_PRESERVATION].Active() ? CONDITION_UNCONSCIOUS : CONDITION_DEAD;
            if (character._survivableConditions)  // Test-only: this raw write bypasses the SetCondition guard.
                character.SetCondition(targetCondition, 0);  // refused + counted
            else if (!character.conditions.has(targetCondition))
                character.conditions.set(targetCondition, pParty->GetPlayingTime());
        }
    }

    pParty->last_regenerated = pParty->GetPlayingTime();
}

Duration timeUntilDawn() {
    Time now = pParty->GetPlayingTime();
    Time next5am = Time::fromDurationSinceSilence((now.toDurationSinceSilence() - Duration::fromHours(5) + 1_ticks).roundedUp(Duration::fromDays(1)) + Duration::fromHours(5));
    return next5am - now;
}

void initLevelStrings(const Blob &blob) {
    engine->_levelStrings.clear();

    int offs = 0;
    while (offs < blob.size()) {
        const char *nextNullTerm = (const char*)memchr(&blob.str()[offs], '\0', blob.size() - offs);
        size_t stringSize = nextNullTerm ? (nextNullTerm - &blob.str()[offs]) : (blob.size() - offs);
        engine->_levelStrings.push_back(trimRemoveQuotes(std::string(&blob.str()[offs], stringSize)));
        offs += stringSize + 1;
    }
}

std::string levelString(int index) {
    // TODO(captainurist): log an error on an out of range index.
    return index >= 0 && index < engine->_levelStrings.size() ? engine->_levelStrings[index] : std::string();
}

void loadMapEventsAndStrings(MapId mapid) {
    std::string mapName = pMapTable->pInfos[mapid].fileName;
    std::string mapNameWithoutExt = mapName.substr(0, mapName.rfind('.'));

    initLevelStrings(engine->resources()->eventsData(fmt::format("{}.str", mapNameWithoutExt)));

    engine->_localEventMap = EvtProgram::load(engine->resources()->eventsData(fmt::format("{}.evt", mapNameWithoutExt)));
}

bool _44100D_should_alter_right_panel() {
    return current_screen_type == SCREEN_NPC_DIALOGUE ||
           current_screen_type == SCREEN_CHARACTERS ||
           current_screen_type == SCREEN_HOUSE ||
           current_screen_type == SCREEN_SHOP_INVENTORY ||
           current_screen_type == SCREEN_CHANGE_LOCATION ||
           current_screen_type == SCREEN_INPUT_BLV ||
           current_screen_type == SCREEN_CASTING;
}

// TODO(captainurist): six more sites set _pendingTransition and uGameState by hand, route them through here.
void startMapTransition(const MapDestination &destination) {
    assert(destination.map() != MAP_INVALID);

    pAudioPlayer->stopSounds();

    // pGameLoadingUI_ProgressBar->Initialize(GUIProgressBar::TYPE_None);

    if (engine->_currentLoadedMapId != destination.map())
        autoSave();

    uGameState = GAME_STATE_CHANGE_LOCATION;
    engine->_pendingTransition = destination;
}

//----- (0044C28F) --------------------------------------------------------
void TeleportToNWCDungeon() {
    // return if we are already in the NWC dungeon
    if (engine->_currentLoadedMapId == MAP_STRANGE_TEMPLE)
        return;

    // start tranistion to dungeon
    pGameLoadingUI_ProgressBar->Initialize(GUIProgressBar::TYPE_Fullscreen);
    startMapTransition(MapDestination(pMapTable->GetMapInfo("nwc.blv"), MAP_START_POINT_PARTY));
    current_screen_type = SCREEN_GAME;
}
