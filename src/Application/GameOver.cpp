#include "GameOver.h"

#include "Engine/EngineGlobals.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIHouses.h"

#include "Media/Audio/AudioPlayer.h"

//----- (004BF91E) --------------------------------------------------------
void GameOver_Setup() {
    engineFlags &= ~ENGINE_ESCAPE_ENABLED;
    GameOverNoSound = true;
    pAudioPlayer->stopSounds();

    // break out of house and dialogue
    window_SpeakInHouse = nullptr;
    pDialogueWindow = nullptr;
}
