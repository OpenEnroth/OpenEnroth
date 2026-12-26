#include "CharacterPortraitWidget.h"

#include <array>
#include <memory>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/Tables/PortraitFrameTable.h"

#include "Library/Geometry/Point.h"

#include "Utility/String/Format.h"

std::array<std::array<std::shared_ptr<GraphicsImage>, 56>, 4> game_ui_player_faces;
static std::shared_ptr<GraphicsImage> game_ui_player_face_eradicated;
static std::shared_ptr<GraphicsImage> game_ui_player_face_dead;

//----- (00491CB5) --------------------------------------------------------
void GameUI_LoadPlayerPortraitsAndVoices() {
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned j = 0; j < 56; ++j) {
            game_ui_player_faces[i][j] = assets->getIcon(
                fmt::format("{}{:02}", pPlayerPortraitsNames[pParty->pCharacters[i].uCurrentFace], j + 1));
        }
    }

    game_ui_player_face_eradicated =
        assets->getIcon("ERADCATE");
    game_ui_player_face_dead = assets->getIcon("DEAD");
    /*
        if (SoundSetAction[24][0])
        {
            for (unsigned i = 0; i < 4; ++i)
            {
                pSoundList->LoadSound(2 * (SoundSetAction[24][0] + 50 *
       pParty->pCharacters[i].uVoiceID) + 4998, 0); pSoundList->LoadSound(2 *
       (SoundSetAction[24][0] + 50 * pParty->pCharacters[i].uVoiceID) + 4999, 0);
            }
        }
    */
}

//----- (00491DE7) --------------------------------------------------------
void GameUI_ReloadPlayerPortraits(int player_id, int face_id) {  // the transition from the zombies to the normal state
    for (unsigned i = 0; i <= 55; ++i) {
        auto filename =
            fmt::format("{}{:02}", pPlayerPortraitsNames[face_id], i + 1);
        game_ui_player_faces[player_id][i] =
            assets->getIcon(filename);
    }
}

std::shared_ptr<GraphicsImage> characterFace(int index) {
    Character &character = pParty->pCharacters[index];
    if (character.IsEradicated())
        return game_ui_player_face_eradicated;
    if (character.IsDead())
        return game_ui_player_face_dead;

    return game_ui_player_faces[index][character.portraitImageIndex];
}

CharacterPortraitWidget::CharacterPortraitWidget(int index) : _index(index) {
    setTransparentForMouseEvents(true);
    setFixedSize(characterFace(index)->size());
}

void CharacterPortraitWidget::paint(Renderer *renderer) {
    std::shared_ptr<GraphicsImage> face = characterFace(_index);
    renderer->DrawQuad2D(face, art().rect(Pointi(), face->size()));
}
