#include "CharacterFace.h"

#include <memory>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/Tables/PortraitFrameTable.h"

#include "GUI/UI/UIGame.h"

std::shared_ptr<GraphicsImage> characterFace(int index) {
    Character &character = pParty->pCharacters[index];
    if (character.IsEradicated())
        return game_ui_player_face_eradicated;
    if (character.IsDead())
        return game_ui_player_face_dead;

    int frame = character.portrait == PORTRAIT_TALK ?
        character.talkAnimation.currentFrameIndex() :
        pPortraitFrameTable->animationFrameIndex(pPortraitFrameTable->animationId(character.portrait), character.portraitTimePassed);
    character.portraitImageIndex = frame - 1;
    return game_ui_player_faces[index][frame - 1];
}

CharacterFace::CharacterFace(int index) : _index(index) {
    setTransparentForMouseEvents(true);
    setFixedSize(characterFace(index)->size());
}

void CharacterFace::paint(Renderer *renderer) {
    std::shared_ptr<GraphicsImage> face = characterFace(_index);
    renderer->DrawQuad2D(face, art().rect(Pointi(), face->size()));
}
