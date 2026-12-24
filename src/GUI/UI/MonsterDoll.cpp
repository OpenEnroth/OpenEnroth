#include "MonsterDoll.h"

#include "Engine/Graphics/Renderer/Renderer.h"

MonsterDoll::MonsterDoll(SpriteFrame *frame, int yOffset) : _frame(frame), _yOffset(yOffset) {
    setTransparentForMouseEvents(true);
    setFixedSize({128, 128});
}

void MonsterDoll::paint(Renderer *renderer) {
    Recti area = rect();
    renderer->FillRect(area, colorTable.Black);
    Recti frameRect(area.topLeft() - Pointi(1, 1), area.bottomRight() + Pointi(1, 1));
    renderer->BeginLines2D();
    renderer->RasterLine2D(frameRect.topLeft(), frameRect.topRight(), colorTable.Jonquil);
    renderer->RasterLine2D(frameRect.topRight(), frameRect.bottomRight(), colorTable.Jonquil);
    renderer->RasterLine2D(frameRect.bottomRight(), frameRect.bottomLeft(), colorTable.Jonquil);
    renderer->RasterLine2D(frameRect.bottomLeft(), frameRect.topLeft(), colorTable.Jonquil);
    renderer->EndLines2D();
    renderer->DrawMonsterPortrait(area, _frame, _yOffset);
}
