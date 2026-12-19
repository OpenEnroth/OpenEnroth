#include "GUI/GUIButton.h"

#include <cassert>
#include <vector>

#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIFont.h"







GUIButton *pMMT_MainMenu_BtnMM6;
GUIButton *pMMT_MainMenu_BtnMM7;
GUIButton *pMMT_MainMenu_BtnMM8;
GUIButton *pMMT_MainMenu_BtnContinue;
GUIButton *pMMT_MainMenu_BtnExit;






void GUIButton::Release() {
    std::vector<GUIButton *>::iterator it =
        std::find(pParent->vButtons.begin(), pParent->vButtons.end(), this);
    if (it != pParent->vButtons.end())
        pParent->vButtons.erase(it);
    delete this;
}

bool GUIButton::Contains(unsigned int x, unsigned int y) {
    return rect.contains(Pointi(x, y));
}

bool GUIButton::Contains(Pointi position) {
    return rect.contains(position);
}

