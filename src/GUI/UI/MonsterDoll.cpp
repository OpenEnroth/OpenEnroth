#include "MonsterDoll.h"

#include "Engine/Graphics/Renderer/Renderer.h"

MonsterDoll::MonsterDoll(SpriteFrame *frame, int yOffset) : _frame(frame), _yOffset(yOffset) {
    setTransparentForMouseEvents(true);
    box().setFixedSize({128, 128});
}

void MonsterDoll::paint() {
    Recti area = rect();
    render->FillRect(area, colorTable.Black);
    Recti frameRect(area.topLeft() - Pointi(1, 1), area.bottomRight() + Pointi(1, 1));
    render->BeginLines2D();
    render->RasterLine2D(frameRect.topLeft(), frameRect.topRight(), colorTable.Jonquil);
    render->RasterLine2D(frameRect.topRight(), frameRect.bottomRight(), colorTable.Jonquil);
    render->RasterLine2D(frameRect.bottomRight(), frameRect.bottomLeft(), colorTable.Jonquil);
    render->RasterLine2D(frameRect.bottomLeft(), frameRect.topLeft(), colorTable.Jonquil);
    render->EndLines2D();
    render->DrawMonsterPortrait(area, _frame, _yOffset);
}
