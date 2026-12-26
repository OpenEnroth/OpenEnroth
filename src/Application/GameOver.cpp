#include "GameOver.h"

#include "Engine/mm7_data.h"

#include "GUI/Screens/HouseScreen.h"
#include "GUI/Screens/OpenScreens.h"

#include "Media/Audio/AudioPlayer.h"

//----- (004BF91E) --------------------------------------------------------
void GameOver_Setup() {
    GameOverNoSound = true;
    pAudioPlayer->stopSounds();

    // break out of house and dialogue
    window_SpeakInHouse = nullptr;
    pDialogueWindow = nullptr;
}
