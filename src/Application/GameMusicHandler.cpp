#include "GameMusicHandler.h"

#include "Media/Audio/AudioPlayer.h"

void GameMusicHandler::swapBuffers() {
    if (pAudioPlayer)
        pAudioPlayer->updateMusic();

    ProxyOpenGLContext::swapBuffers();
}
