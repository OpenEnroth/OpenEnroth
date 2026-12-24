#include "MonsterDoll.h"

#include <memory>

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Sprites.h"

MonsterDoll::MonsterDoll(SpriteFrame *frame, int yOffset) : _frame(frame), _yOffset(yOffset) {
    setTransparentForMouseEvents(true);
    setFixedSize({128, 128});
}

void MonsterDoll::paint(Renderer *renderer) {
    renderer->FillRect(art().rect(Recti(-1, -1, 130, 130)), colorTable.Jonquil);
    renderer->FillRect(rect(), colorTable.Black);
    renderer->SetUIClipRect(rect());
    std::shared_ptr<GraphicsImage> sprite = _frame->sprites[0];
    renderer->DrawImage(sprite, art().rect(Pointi(64 - sprite->width() / 2, _yOffset), sprite->size()), _frame->paletteId);
    renderer->ResetUIClipRect();
}
