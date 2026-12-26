#include "MonsterDollWidget.h"

#include <memory>

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Sprites.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Random/Random.h"

#include "GUI/Widgets/Gui.h"

#include "Library/Color/ColorTable.h"
#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"

#include "Utility/IndexedArray.h"

/** Where a monster's sprite is in the portrait, from 40 art pixels above its top. */
static constexpr IndexedArray<int, MONSTER_TYPE_FIRST, MONSTER_TYPE_LAST> dollOffsets = {
    {MONSTER_TYPE_ANGEL,                    -20},
    {MONSTER_TYPE_ARCHER,                   20},
    {MONSTER_TYPE_BAT,                      0},
    {MONSTER_TYPE_BEHEMOTH,                 -40},
    {MONSTER_TYPE_BEHOLDER,                 0},
    {MONSTER_TYPE_CLERIC_MOON,              0},
    {MONSTER_TYPE_CLERIC_SUN,               0},
    {MONSTER_TYPE_DEVIL,                    0},
    {MONSTER_TYPE_DRAGON,                   0},
    {MONSTER_TYPE_DRAGONFLY,                0},
    {MONSTER_TYPE_DWARF,                    -50},
    {MONSTER_TYPE_ELEMENTAL_AIR,            20},
    {MONSTER_TYPE_ELEMENTAL_EARTH,          0},
    {MONSTER_TYPE_ELEMENTAL_FIRE,           -10},
    {MONSTER_TYPE_ELEMENTAL_LIGHT,          -10},
    {MONSTER_TYPE_ELEMENTAL_WATER,          -20},
    {MONSTER_TYPE_ELF_ARCHER,               10},
    {MONSTER_TYPE_ELF_SPEARMAN,             -10},
    {MONSTER_TYPE_FIGHTER_CHAIN,            0},
    {MONSTER_TYPE_FIGHTER_LEATHER,          0},
    {MONSTER_TYPE_FIGHTER_PLATE,            0},
    {MONSTER_TYPE_GARGOYLE,                 -20},
    {MONSTER_TYPE_GENIE,                    10},
    {MONSTER_TYPE_GHOST,                    -10},
    {MONSTER_TYPE_GOBLIN,                   0},
    {MONSTER_TYPE_GOG,                      0},
    {MONSTER_TYPE_GOLEM,                    0},
    {MONSTER_TYPE_GRIFFIN,                  -20},
    {MONSTER_TYPE_HARPY,                    -10},
    {MONSTER_TYPE_HYDRA,                    0},
    {MONSTER_TYPE_LICH,                     0},
    {MONSTER_TYPE_MAGE,                     0},
    {MONSTER_TYPE_MANTICORE,                -40},
    {MONSTER_TYPE_MEDUSA,                   -20},
    {MONSTER_TYPE_MINOTAUR,                 0},
    {MONSTER_TYPE_MONK,                     0},
    {MONSTER_TYPE_NECROMANCER,              0},
    {MONSTER_TYPE_OOZE,                     -50},
    {MONSTER_TYPE_PEASANT_DWARF_FEMALE_A,   -30},
    {MONSTER_TYPE_PEASANT_DWARF_FEMALE_B,   -30},
    {MONSTER_TYPE_PEASANT_DWARF_FEMALE_C,   -30},
    {MONSTER_TYPE_PEASANT_DWARF_MALE_A,     -30},
    {MONSTER_TYPE_PEASANT_DWARF_MALE_B,     -30},
    {MONSTER_TYPE_PEASANT_DWARF_MALE_C,     -30},
    {MONSTER_TYPE_PEASANT_ELF_FEMALE_A,     0},
    {MONSTER_TYPE_PEASANT_ELF_FEMALE_B,     0},
    {MONSTER_TYPE_PEASANT_ELF_FEMALE_C,     0},
    {MONSTER_TYPE_PEASANT_ELF_MALE_A,       0},
    {MONSTER_TYPE_PEASANT_ELF_MALE_B,       0},
    {MONSTER_TYPE_PEASANT_ELF_MALE_C,       0},
    {MONSTER_TYPE_PEASANT_HUMAN1_FEMALE_A,  -20},
    {MONSTER_TYPE_PEASANT_HUMAN1_FEMALE_B,  -20},
    {MONSTER_TYPE_PEASANT_HUMAN1_FEMALE_C,  -20},
    {MONSTER_TYPE_PEASANT_HUMAN1_MALE_A,    20},
    {MONSTER_TYPE_PEASANT_HUMAN1_MALE_B,    20},
    {MONSTER_TYPE_PEASANT_HUMAN1_MALE_C,    20},
    {MONSTER_TYPE_PEASANT_HUMAN2_MALE_A,    10},
    {MONSTER_TYPE_PEASANT_HUMAN2_MALE_B,    10},
    {MONSTER_TYPE_PEASANT_HUMAN2_MALE_C,    10},
    {MONSTER_TYPE_PEASANT_HUMAN2_FEMALE_A,  10},
    {MONSTER_TYPE_PEASANT_HUMAN2_FEMALE_B,  10},
    {MONSTER_TYPE_PEASANT_HUMAN2_FEMALE_C,  10},
    {MONSTER_TYPE_RAT,                      -90},
    {MONSTER_TYPE_ROBOT,                    -60},
    {MONSTER_TYPE_ROC,                      -40},
    {MONSTER_TYPE_SEA_MONSTER,              -20},
    {MONSTER_TYPE_SKELETON_WARRIOR,         -20},
    {MONSTER_TYPE_SPIDER,                   -80},
    {MONSTER_TYPE_SWORDSMAN,                -10},
    {MONSTER_TYPE_THIEF,                    0},
    {MONSTER_TYPE_TITAN,                    0},
    {MONSTER_TYPE_TROGLODYTE,               -40},
    {MONSTER_TYPE_VAMPIRE,                  0},
    {MONSTER_TYPE_WARLOCK,                  0},
    {MONSTER_TYPE_WIGHT,                    0},
    {MONSTER_TYPE_WYVERN,                   -20},
    {MONSTER_TYPE_ZOMBIE,                   10},
    {MONSTER_TYPE_PEASANT_GOBLIN_FEMALE_A,  0},
    {MONSTER_TYPE_PEASANT_GOBLIN_FEMALE_B,  0},
    {MONSTER_TYPE_PEASANT_GOBLIN_FEMALE_C,  0},
    {MONSTER_TYPE_PEASANT_GOBLIN_MALE_A,    0},
    {MONSTER_TYPE_PEASANT_GOBLIN_MALE_B,    0},
    {MONSTER_TYPE_PEASANT_GOBLIN_MALE_C,    0},
    {MONSTER_TYPE_TROLL,                    -60},
    {MONSTER_TYPE_TREANT,                   0},
    {MONSTER_TYPE_GHOUL,                    0},
    {MONSTER_TYPE_BLASTERGUY,               0},
    {MONSTER_TYPE_ULTRA_DRAGON,             0},

    // OE addition, original data table was smaller:
    {MONSTER_TYPE_UNUSED_CAT,               0},
    {MONSTER_TYPE_UNUSED_CHICKEN,           0},
    {MONSTER_TYPE_UNUSED_DOG,               0},
    {MONSTER_TYPE_UNUSED_RAT,               0},
};

MonsterDollWidget::MonsterDollWidget(int actorId) : _actorId(actorId) {
    setTransparentForMouseEvents(true);
    setFixedSize({130, 130});
    _actionTimer.timeout().connect(this, &MonsterDollWidget::nextAction);
}

MonsterDollWidget::~MonsterDollWidget() = default;

void MonsterDollWidget::placed() {
    if (!_actionTimer.isActive())
        act(ANIM_Bored, Duration::randomRealtimeSeconds(vrng, 1, 3));
}

void MonsterDollWidget::paint(Renderer *renderer) {
    const Actor &actor = pActors[_actorId];
    SpriteFrame *frame = pSpriteFrameTable->GetFrame(actor.spriteIds[_action], gui()->time() - _actionStart);
    std::shared_ptr<GraphicsImage> sprite = frame->sprites[0];
    Recti inside = art().rect(Recti(1, 1, 128, 128));

    renderer->FillRect(rect(), colorTable.Jonquil);
    renderer->FillRect(inside, colorTable.Black);
    renderer->SetUIClipRect(inside);
    renderer->DrawImage(sprite, art().rect(Pointi(65 - sprite->width() / 2, 1 + dollOffsets[monsterTypeForMonsterId(actor.monsterInfo.id)] - 40), sprite->size()), frame->paletteId);
    renderer->ResetUIClipRect();
}

void MonsterDollWidget::act(ActorAnimation action, Duration length) {
    _action = action;
    _actionStart = gui()->time();
    _actionTimer.startOnce(length);
}

void MonsterDollWidget::nextAction() {
    const Actor &actor = pActors[_actorId];
    if (_action != ANIM_Standing) {
        act(ANIM_Standing, Duration::randomRealtimeSeconds(vrng, 1, 2));
    } else {
        ActorAnimation action = isPeasant(actor.monsterInfo.id) ? ANIM_Bored : ANIM_AtkMelee;
        act(action, pSpriteFrameTable->pSpriteSFrames[actor.spriteIds[action]].animationLength);
    }
}
