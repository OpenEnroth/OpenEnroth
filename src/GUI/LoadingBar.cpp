#include "LoadingBar.h"

#include "Engine/Graphics/Renderer/Renderer.h"

LoadingBar::LoadingBar(int length) {
    setTransparentForMouseEvents(true);
    setFixedSize({length, 16});
}

void LoadingBar::paint(Renderer *renderer) {
    renderer->FillRect(rect(), colorTable.Red);
}
