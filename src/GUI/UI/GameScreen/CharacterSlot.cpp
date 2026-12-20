#include "CharacterSlot.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>

#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Character.h"
#include "Engine/Party.h"
#include "Engine/Tables/PortraitFrameTable.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/SpellFxRenderer.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIGame.h"

#include "Io/InputEnums.h"

#include "Media/MediaPlayer.h"

/**
 * Draws a character's place on the band: the buff icons, the portrait, the alert, the health and mana bars and the
 * selection frame.
 *
 * @param index                         Index of the character.
 * @param origin                        Top left corner of the place. In the vanilla layout it's 11 units left of the
 *                                      portrait and at y 380.
 */
static void drawCharacterSlot(int index, Pointi origin) {
    Character &character = pParty->pCharacters[index];
    bool invisible = pParty->pPartyBuffs[PARTY_BUFF_INVISIBILITY].Active();

    if (character.pCharacterBuffs[CHARACTER_BUFF_BLESS].Active())
        render->DrawQuad2D(game_ui_playerbuff_bless, origin + Pointi(83, 13));
    if (character.pCharacterBuffs[CHARACTER_BUFF_PRESERVATION].Active())
        render->DrawQuad2D(game_ui_playerbuff_preservation, origin + Pointi(83, 30));
    if (character.pCharacterBuffs[CHARACTER_BUFF_HAMMERHANDS].Active())
        render->DrawQuad2D(game_ui_playerbuff_hammerhands, origin + Pointi(83, 47));
    if (character.pCharacterBuffs[CHARACTER_BUFF_PAIN_REFLECTION].Active())
        render->DrawQuad2D(game_ui_playerbuff_pain_reflection, origin + Pointi(83, 64));

    // An invisible party's faces are gray and a unit to the left.
    Pointi facePosition = origin + Pointi(invisible ? 11 : 12, 8);
    std::shared_ptr<GraphicsImage> face;
    if (character.IsEradicated()) {
        face = game_ui_player_face_eradicated;
        facePosition.y--;
    } else if (character.IsDead()) {
        face = game_ui_player_face_dead;
    } else {
        int faceTextureIndex = 1;
        if (character.portrait == PORTRAIT_TALK) {
            faceTextureIndex = character.talkAnimation.currentFrameIndex();
        } else {
            faceTextureIndex = pPortraitFrameTable->animationFrameIndex(pPortraitFrameTable->animationId(character.portrait),
                                                                        character.portraitTimePassed);
        }
        character.portraitImageIndex = faceTextureIndex - 1;
        face = game_ui_player_faces[index][character.portraitImageIndex];
    }
    if (invisible) {
        render->DrawQuad2D(face, facePosition, colorTable.MediumGrey);
    } else {
        render->DrawQuad2D(face, facePosition);
    }

    bool alert = false;
    if (pParty->bTurnBasedModeOn) {
        if (pTurnEngine->turn_stage != TE_WAIT && pTurnEngine->pQueue[0].uPackedID.type() == OBJECT_Character) {
            for (const TurnBased_QueueElem &element : pTurnEngine->pQueue) {
                if (element.uPackedID.type() != OBJECT_Character)
                    break;
                alert |= element.uPackedID.id() == index;
            }
        }
    } else {
        alert = character.CanAct() && !character.timeToRecovery;
    }
    if (alert) {
        std::shared_ptr<GraphicsImage> alertTexture = game_ui_player_alert_green;
        if (pParty->GetRedAlert()) {
            alertTexture = game_ui_player_alert_red;
        } else if (pParty->GetYellowAlert()) {
            alertTexture = game_ui_player_alert_yellow;
        }
        render->DrawQuad2D(alertTexture, origin + Pointi(7, 4));
    }

    if (character.health > 0) {
        double hpFillRatio = std::min(1.0, static_cast<double>(character.health) / character.GetMaxHealth());
        std::shared_ptr<GraphicsImage> healthBar = game_ui_bar_green;
        if (hpFillRatio <= 0.25) {
            healthBar = game_ui_bar_red;
        } else if (hpFillRatio <= 0.5) {
            healthBar = game_ui_bar_yellow;
        }
        int height = healthBar->height() * hpFillRatio;
        Pointi position = origin + Pointi(0, 22);
        render->SetUIClipRect(Recti(position.x, position.y + healthBar->height() - height, healthBar->width(), height));
        render->DrawQuad2D(healthBar, position);
        render->ResetUIClipRect();
    }
    if (character.mana > 0) {
        double mpFillRatio = std::min(1.0, static_cast<double>(character.mana) / character.GetMaxMana());
        int height = mpFillRatio * game_ui_bar_blue->height();
        Pointi position = origin + Pointi(79, 22);
        render->SetUIClipRect(Recti(position.x, position.y + game_ui_bar_blue->height() - height, game_ui_bar_blue->width(), height));
        render->DrawQuad2D(game_ui_bar_blue, position);
        render->ResetUIClipRect();
    }

    if (pParty->hasActiveCharacter() && pParty->activeCharacterIndex() == index)
        render->DrawQuad2D(game_ui_player_selection_frame, origin + Pointi(2, 0));
}

static std::string healthManaText(int characterIndex) {
    Character *character = &pParty->pCharacters[characterIndex];
    return fmt::format("{} / {} {}    {} / {} {}",
        character->GetHealth(), character->GetMaxHealth(), localization->str(LSTR_HIT_POINTS),
        character->GetMana(), character->GetMaxMana(), localization->str(LSTR_SPELL_POINTS));
}

static std::string characterStatusText(int characterIndex) {
    Character *character = &pParty->pCharacters[characterIndex];
    return fmt::format("{}: {}", NameAndTitle(character->name, character->classType),
        localization->characterConditionName(character->GetMajorConditionIdx()));
}

CharacterSlot::CharacterSlot(int index) :
    _index(index),
    _health({6, 50}, [index] { return healthManaText(index); }),
    _mana({6, 50}, [index] { return healthManaText(index); }) {
    static constexpr std::array<InputAction, 4> actions = {
        INPUT_ACTION_SELECT_CHAR_1, INPUT_ACTION_SELECT_CHAR_2, INPUT_ACTION_SELECT_CHAR_3, INPUT_ACTION_SELECT_CHAR_4
    };

    setSize({96, 85});
    _portrait.setId(fmt::format("Game_Character{}", index + 1));
    _portrait.setMessage(UIMSG_SelectCharacter, index);
    _portrait.setAction(actions[index]);
    _portrait.setSize({63, 81});
    _portrait.setHintFunction([index] { return characterStatusText(index); });
    addChild(&_portrait, {6, 3});
    addChild(&_health, {0, 22});
    addChild(&_mana, {79, 22});
}

void CharacterSlot::paintBackground() {
    Pointi origin = rect().topLeft();
    drawCharacterSlot(_index, origin);
    if (!pMovie_Track)
        engine->spell_fx_renedrer->drawCharacterBuffAnim(_index, origin + Pointi(11, 5));
}
