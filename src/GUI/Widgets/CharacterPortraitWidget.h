#pragma once

#include <array>
#include <memory>

#include "GUI/Toolkit/Widget.h"

class GraphicsImage;

extern std::array<std::array<std::shared_ptr<GraphicsImage>, 56>, 4> game_ui_player_faces;

void GameUI_LoadPlayerPortraitsAndVoices();
void GameUI_ReloadPlayerPortraits(int player_id, int face_id);

/**
 * @param index                         Index of the character.
 * @return                              The character's face as it is now: talking, with an expression, or dead.
 */
[[nodiscard]] std::shared_ptr<GraphicsImage> characterFace(int index);

/**
 * A character's face, which moves as the one on the band does.
 */
class CharacterPortraitWidget : public Widget {
 public:
    /**
     * @param index                     Index of the character.
     */
    explicit CharacterPortraitWidget(int index);

    virtual void paint(Renderer *renderer) override;

 private:
    int _index = 0;
};
