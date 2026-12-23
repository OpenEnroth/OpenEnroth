#include "LoadingBar.h"

#include "Engine/Graphics/Renderer/Renderer.h"

LoadingBar::LoadingBar(int length) {
    setTransparentForMouseEvents(true);
    box().setFixedSize({length, 16});
}

void LoadingBar::paint() {
    render->FillRect(rect(), colorTable.Red);
}
