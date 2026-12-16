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

bool GUIButton::containsOval(Pointi position) const {
    assert(uButtonType == BUTTON_TYPE_CHARACTER);

    if (rect.isEmpty())
        return false;

    Pointi center = rect.center();
    int dx = position.x - center.x;
    int dy = position.y - center.y;
    int semiW = rect.w / 2;
    int semiH = rect.h / 2;
    return 1.0 * dx * dx / (semiW * semiW) + 1.0 * dy * dy / (semiH * semiH) < 1.0;
}
