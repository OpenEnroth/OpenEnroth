#include "MonsterPopup.h"

#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Application/GameConfig.h"

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/ActorEnumFunctions.h"
#include "Engine/Party.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Spells/Spells.h"

#include "GUI/GUIFont.h"
#include "GUI/UI/MonsterDollWidget.h"
#include "GUI/UI/MonsterHealthBar.h"
#include "GUI/UI/Popups/PopupFilter.h"
#include "GUI/UiPresentation.h"

#include "Library/Color/ColorTable.h"

#include "Utility/IndexedArray.h"

static constexpr int EFFECT_INDENT = 16;
static constexpr int DETAIL_INDENT = 20;
static constexpr int DETAIL_NAME_WIDTH = 91;

// OE addition - colors for monster special attack text.
static constexpr IndexedArray<Color, SPECIAL_ATTACK_FIRST, SPECIAL_ATTACK_LAST> specialAttackColors = {
    {SPECIAL_ATTACK_CURSE,          colorTable.Cioccolato},
    {SPECIAL_ATTACK_WEAK,           colorTable.Mimosa},
    {SPECIAL_ATTACK_SLEEP,          colorTable.ScienceBlue},
    {SPECIAL_ATTACK_DRUNK,          colorTable.NavyBlue},
    {SPECIAL_ATTACK_INSANE,         colorTable.JazzberryJam},
    {SPECIAL_ATTACK_POISON_WEAK,    colorTable.Eucalyptus},
    {SPECIAL_ATTACK_POISON_MEDIUM,  colorTable.GreenTeal},
    {SPECIAL_ATTACK_POISON_SEVERE,  colorTable.VibrantGreen},
    {SPECIAL_ATTACK_DISEASE_WEAK,   colorTable.FlushOrange},
    {SPECIAL_ATTACK_DISEASE_MEDIUM, colorTable.DarkOrange},
    {SPECIAL_ATTACK_DISEASE_SEVERE, colorTable.OrangeyRed},
    {SPECIAL_ATTACK_PARALYZED,      colorTable.Primrose},
    {SPECIAL_ATTACK_UNCONSCIOUS,    colorTable.StarkWhite},
    {SPECIAL_ATTACK_DEAD,           colorTable.BloodRed},
    {SPECIAL_ATTACK_PETRIFIED,      colorTable.MediumGrey},
    {SPECIAL_ATTACK_ERADICATED,     colorTable.MoonRaker},
    {SPECIAL_ATTACK_BREAK_ANY,      colorTable.LaserLemon},
    {SPECIAL_ATTACK_BREAK_ARMOR,    colorTable.LaserLemon},
    {SPECIAL_ATTACK_BREAK_WEAPON,   colorTable.LaserLemon},
    {SPECIAL_ATTACK_STEAL,          colorTable.DirtyYellow},
    {SPECIAL_ATTACK_AGING,          colorTable.White},
    {SPECIAL_ATTACK_MANA_DRAIN,     colorTable.BoltBlue},
    {SPECIAL_ATTACK_FEAR,           colorTable.CornFlowerBlue}
};

// OE addition - colors for monster special ability text.
static constexpr IndexedArray<Color, MONSTER_SPECIAL_ABILITY_FIRST, MONSTER_SPECIAL_ABILITY_LAST> specialAbilityColors = {
    {MONSTER_SPECIAL_ABILITY_MULTI_SHOT, colorTable.Mercury},
    {MONSTER_SPECIAL_ABILITY_SUMMON, colorTable.EasternBlue},
    {MONSTER_SPECIAL_ABILITY_EXPLODE, colorTable.Sunflower}
};
/**
 * What the active character knows about a monster.
 */
struct MonsterKnowledge {
    Mastery mastery = MASTERY_NONE; // Of the Monster ID skill.
    bool points = false; // Hit points and armor class.
    bool attacks = false;
    bool spells = false; // Its own spells, and the ones on it.
    bool resistances = false;
};

static MonsterKnowledge knowledgeOf(const MonsterInfo &monster) {
    if (engine->config->debug.FullMonsterID.value())
        return {MASTERY_GRANDMASTER, true, true, true, true};
    if (!pParty->hasActiveCharacter())
        return {};

    CombinedSkillValue skill = pParty->activeCharacter().getActualSkillValue(SKILL_MONSTER_ID);
    if (skill.level() <= 0)
        return {};
    Mastery mastery = skill.mastery();
    bool isKnown = mastery == MASTERY_GRANDMASTER || std::to_underlying(mastery) * skill.level() + 10 >= monster.level;
    return {mastery, isKnown, isKnown && mastery >= MASTERY_EXPERT, isKnown && mastery >= MASTERY_MASTER, mastery == MASTERY_GRANDMASTER};
}

/**
 * Color a spell's name has in its school.
 *
 * @offset 0x45828B
 *
 * @param spell                         The spell, or `SPELL_NONE`.
 * @return                              The color.
 */
static Color spellColor(SpellId spell) {
    if (spell == SPELL_NONE)
        return colorTable.White;

    switch (magicSchoolForSpell(spell)) {
    case MAGIC_SCHOOL_FIRE: return colorTable.DarkOrange;
    case MAGIC_SCHOOL_AIR: return colorTable.Anakiwa;
    case MAGIC_SCHOOL_WATER: return colorTable.AzureRadiance;
    case MAGIC_SCHOOL_EARTH: return colorTable.Gray;
    case MAGIC_SCHOOL_SPIRIT: return colorTable.Mercury;
    case MAGIC_SCHOOL_MIND: return colorTable.PurplePink;
    case MAGIC_SCHOOL_BODY: return colorTable.FlushOrange;
    case MAGIC_SCHOOL_LIGHT: return colorTable.PaleCanary;
    case MAGIC_SCHOOL_DARK: return colorTable.MoonRaker;
    default:
        assert(false);
        return colorTable.White;
    }
}

static std::string damageText(int rolls, int sides, int bonus) {
    return bonus ? fmt::format("{}d{}+{}", rolls, sides, bonus) : fmt::format("{}d{}", rolls, sides);
}

static std::string resistanceText(int resistance, bool extended) {
    if (resistance == 200)
        return localization->str(LSTR_IMMUNE);
    if (!resistance)
        return localization->str(LSTR_NONE);
    return extended ? std::to_string(resistance) : localization->str(LSTR_RESISTANT);
}

namespace {
/**
 * The right side of the popup: names and values in two columns. A narrow column before the names indents some of them.
 */
class DetailTable {
 public:
    explicit DetailTable(Popup *popup) : _popup(popup), _grid(popup->make<GridWidget>()) {
        _grid->grid()->setColumn(0, {.minSize = DETAIL_INDENT, .maxSize = DETAIL_INDENT});
        _grid->grid()->setColumn(1, {.minSize = DETAIL_NAME_WIDTH - DETAIL_INDENT});
    }

    [[nodiscard]] GridWidget *grid() {
        return _grid;
    }

    /**
     * @param name                      Name of the value.
     * @param value                     The value, or empty for a heading.
     */
    void addRow(std::string name, std::string value = {}) {
        addLabel(std::move(name), colorTable.Jonquil, 0, 2);
        if (!value.empty())
            addLabel(std::move(value), colorTable.White, 2, 1);
        _row++;
    }

    /**
     * Adds a row with an indented name.
     *
     * @param name                      Name of the value.
     * @param value                     The value.
     */
    void addDetail(std::string name, std::string value) {
        addLabel(std::move(name), colorTable.Jonquil, 1, 1);
        addLabel(std::move(value), colorTable.White, 2, 1);
        _row++;
    }

    /**
     * @param text                      Text of an indented row of its own.
     * @param color                     Color of the text.
     */
    void addLine(std::string text, Color color) {
        addLabel(std::move(text), color, 1, 2);
        _row++;
    }

    void addGap() {
        addLabel(" ", colorTable.White, 0, 1);
        _row++;
    }

 private:
    void addLabel(std::string text, Color color, int column, int columnSpan) {
        _grid->addChild(_popup->makeLabel(assets->pFontSmallnum.get(), color, std::move(text)), _row, column, 1, columnSpan);
    }

 private:
    Popup *_popup;
    GridWidget *_grid;
    int _row = 0;
};
} // namespace

static void addPoints(DetailTable *table, const Actor &actor, const MonsterKnowledge &knowledge, bool showsCurrentHp) {
    const std::string &unknown = localization->str(LSTR_UNKNOWN_VALUE);
    std::string hp = knowledge.points ? std::to_string(actor.monsterInfo.hp) : unknown;
    if (showsCurrentHp)
        hp = fmt::format("{} / {}", actor.hp, hp);
    table->addRow(localization->str(LSTR_HIT_POINTS), hp);
    table->addRow(localization->str(LSTR_ARMOR_CLASS), knowledge.points ? std::to_string(actor.monsterInfo.ac) : unknown);
    table->addGap();
}

static void addAttacks(DetailTable *table, const MonsterInfo &monster, const MonsterKnowledge &knowledge, bool extended) {
    auto addAttack = [&](std::string type, std::string damage) {
        table->addRow(localization->str(LSTR_ATTACK), std::move(type));
        table->addRow(localization->str(LSTR_DAMAGE), std::move(damage));
    };

    // TODO(captainurist): Display ranged attack as "Ranged attack".
    if (knowledge.attacks) {
        addAttack(displayNameForDamageType(monster.attack1Type, localization),
                  damageText(monster.attack1DamageDiceRolls, monster.attack1DamageDiceSides, monster.attack1DamageBonus));
        if (extended && monster.attack2Chance > 0 && (monster.attack2DamageDiceRolls > 0 || monster.attack2DamageBonus > 0)) {
            addAttack(displayNameForDamageType(monster.attack2Type, localization),
                      damageText(monster.attack2DamageDiceRolls, monster.attack2DamageDiceSides, monster.attack2DamageBonus));
        }
    } else {
        addAttack(localization->str(LSTR_UNKNOWN_VALUE), localization->str(LSTR_UNKNOWN_VALUE));
    }

    if (knowledge.spells && extended) {
        if (monster.specialAttackType != SPECIAL_ATTACK_NONE)
            table->addLine(localization->specialAttackName(monster.specialAttackType), specialAttackColors[monster.specialAttackType]);
        if (monster.specialAbilityType != MONSTER_SPECIAL_ABILITY_NONE)
            table->addLine(localization->monsterSpecialAbilityName(monster.specialAbilityType), specialAbilityColors[monster.specialAbilityType]);
    }
    table->addGap();
}

static void addSpells(DetailTable *table, const MonsterInfo &monster, const MonsterKnowledge &knowledge, bool extended) {
    std::vector<std::string> spells;
    for (auto [spell, skill] : {std::pair(monster.spell1Id, monster.spell1SkillMastery), std::pair(monster.spell2Id, monster.spell2SkillMastery)}) {
        if (spell == SPELL_NONE)
            continue;
        const std::string &name = pSpellStats->pInfos[spell].pShortName;
        spells.push_back(extended ? fmt::format("{} {}", name, localization->skillValueShortString(skill)) : name);
    }

    std::string title = localization->str(knowledge.spells && spells.size() > 1 ? LSTR_SPELLS : LSTR_SPELL);
    if (!knowledge.spells) {
        table->addRow(title, localization->str(LSTR_UNKNOWN_VALUE));
    } else if (spells.empty()) {
        table->addRow(title, localization->str(LSTR_NONE));
    } else if (extended) {
        table->addRow(title);
        for (std::string &spell : spells)
            table->addLine(std::move(spell), colorTable.White);
    } else {
        for (size_t i = 0; i < spells.size(); i++)
            table->addRow(i == 0 ? title : " ", std::move(spells[i]));
    }
    table->addGap();
}

static void addResistances(DetailTable *table, const MonsterInfo &monster, const MonsterKnowledge &knowledge, bool extended) {
    table->addRow(localization->str(LSTR_RESISTANCES));
    for (auto [name, resistance] : {
             std::pair(localization->spellSchoolName(MAGIC_SCHOOL_FIRE), monster.resFire),
             std::pair(localization->spellSchoolName(MAGIC_SCHOOL_AIR), monster.resAir),
             std::pair(localization->spellSchoolName(MAGIC_SCHOOL_WATER), monster.resWater),
             std::pair(localization->spellSchoolName(MAGIC_SCHOOL_EARTH), monster.resEarth),
             std::pair(localization->spellSchoolName(MAGIC_SCHOOL_SPIRIT), monster.resSpirit),
             std::pair(localization->spellSchoolName(MAGIC_SCHOOL_MIND), monster.resMind),
             std::pair(localization->spellSchoolName(MAGIC_SCHOOL_BODY), monster.resBody),
             std::pair(localization->spellSchoolName(MAGIC_SCHOOL_LIGHT), monster.resLight),
             std::pair(localization->spellSchoolName(MAGIC_SCHOOL_DARK), monster.resDark),
             std::pair(localization->str(LSTR_PHYSICAL), monster.resPhysical)})
        table->addDetail(name, knowledge.resistances ? resistanceText(resistance, extended) : localization->str(LSTR_UNKNOWN_VALUE));
}

MonsterPopup::MonsterPopup(int actorId) : Popup(POPUP_BESIDE_MOUSE) {
    const Actor &actor = pActors[actorId];
    MonsterKnowledge knowledge = knowledgeOf(actor.monsterInfo);
    bool extended = engine->config->settings.ExtendedMonsterInfo.value();
    bool showsAll = engine->config->debug.FullMonsterID.value();
    bool showsCurrentHp = showsAll || pParty->pPartyBuffs[PARTY_BUFF_DETECT_LIFE].Active();

    grid()->setColumnSpacing(8);
    grid()->setRowSpacing(4);

    MonsterHealthBar *healthBar = make<MonsterHealthBar>(actor);
    addChild(makeTitle(assets->pFontComic.get(), colorTable.PaleCanary, actor.GetDisplayName()), 0, 0, 1, 2);
    addChild(healthBar, 1, 0, 1, 2);
    setAlignment(healthBar, CELL_CENTER, CELL_CENTER);

    GridWidget *effects = makeEffects(actor, knowledge.spells);
    addChild(effects, 2, 0);
    setAlignment(effects, CELL_FILL, CELL_START);

    DetailTable table(this);
    addPoints(&table, actor, knowledge, showsCurrentHp && extended);
    addAttacks(&table, actor.monsterInfo, knowledge, extended);
    addSpells(&table, actor.monsterInfo, knowledge, extended);
    addResistances(&table, actor.monsterInfo, knowledge, extended);
    addChild(table.grid(), 2, 1);
    setAlignment(table.grid(), CELL_FILL, CELL_START);

    GUIFont *smallnum = assets->pFontSmallnum.get();
    if (showsCurrentHp && !extended) // Cast spell: Detect life.
        addChild(makeTitle(smallnum, colorTable.White, fmt::format("{}: {}", localization->str(LSTR_CURRENT_HIT_POINTS), actor.hp)), 3, 0, 1, 2);
    if (showsAll)
        addChild(makeTitle(smallnum, colorTable.White, fmt::format("ActorId: {}   AI State: {}", actorId, std::to_underlying(actor.aiState))), 4, 0, 1, 2);
}

MonsterPopup::~MonsterPopup() = default;

GridWidget *MonsterPopup::makeEffects(const Actor &actor, bool showsEffects) {
    GUIFont *font = assets->pFontSmallnum.get();
    GridWidget *result = make<GridWidget>();

    MonsterDollWidget *doll = make<MonsterDollWidget>(actor.id);
    result->grid()->setColumn(0, {.minSize = EFFECT_INDENT, .maxSize = EFFECT_INDENT});
    result->grid()->setColumn(1, {.stretch = 1});
    result->addChild(doll, 0, 0, 1, 2);
    result->grid()->setRow(1, {.minSize = 6});
    result->addChild(makeLabel(font, colorTable.Jonquil, localization->str(LSTR_EFFECTS)), 2, 0, 1, 2);

    auto addEffect = [&](std::string text, Color color) {
        result->addChild(makeLabel(font, color, std::move(text)), result->grid()->rowCount(), 1);
    };
    bool hasEffects = false;
    for (ActorBuff buff : actor.buffs.indices()) {
        if (!showsEffects || !actor.buffs[buff].Active())
            continue;
        hasEffects = true;
        if (std::string name = localization->actorBuffName(buff); !name.empty())
            addEffect(std::move(name), spellColor(spellForActorBuff(buff)));
    }
    if (!hasEffects)
        addEffect(localization->str(showsEffects ? LSTR_NONE : LSTR_UNKNOWN_VALUE), colorTable.White);
    return result;
}

/**
 * @param actor                         A monster.
 * @return                              What the active character says when it looks at the monster, or `SPEECH_NONE`.
 */
static SpeechId monsterSpeech(const Actor &actor) {
    if (!pParty->hasActiveCharacter() || actor.aiState == Dead || actor.aiState == Dying)
        return SPEECH_NONE;

    MonsterKnowledge knowledge = knowledgeOf(actor.monsterInfo);
    if (knowledge.mastery == MASTERY_NONE)
        return SPEECH_NONE;
    if (!knowledge.points)
        return SPEECH_ID_MONSTER_FAIL;
    return actor.monsterInfo.level >= pParty->activeCharacter().uLevel - 5 ? SPEECH_ID_MONSTER_STRONG : SPEECH_ID_MONSTER_WEAK;
}

PopupSubject monsterSubject(int actorId) {
    int characterId = pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : -1; // What the popup says depends on the character's skill.
    return {fmt::format("actor {} for character {}", actorId, characterId), [actorId] {
        popupFilter()->react(monsterSpeech(pActors[actorId]));
        return std::make_unique<MonsterPopup>(actorId);
    }};
}
