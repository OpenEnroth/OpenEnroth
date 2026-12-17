#include <array>
#include <algorithm>
#include <string>
#include <utility>
#include <memory>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/AssetsManager.h"
#include "Engine/EngineCallObserver.h"
#include "Engine/EngineIocContainer.h"
#include "Engine/Graphics/Sprites.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/PortraitFrameTable.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Party.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/Timer.h"
#include "Engine/Conditions.h"
#include "Engine/Objects/ActorEnumFunctions.h"
#include "Engine/Spells/SpellEnumFunctions.h"

#include "Io/Mouse.h"

#include "GUI/GUIButton.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/Books/MapBook.h"
#include "GUI/UI/UICharacter.h"
#include "GUI/UI/UIPopup.h"
#include "GUI/UI/ParchmentBox.h"
#include "GUI/UI/PopupBox.h"

#include "ItemGrid.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/UI/UISpellbook.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/FrameArt.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/UIChest.h"
#include "GUI/UI/Houses/Shops.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Logger/Logger.h"

std::shared_ptr<GraphicsImage> parchment;
std::shared_ptr<GraphicsImage> messagebox_corner_x;                 // 5076AC
std::shared_ptr<GraphicsImage> messagebox_corner_y;                 // 5076B4
std::shared_ptr<GraphicsImage> messagebox_corner_z;                 // 5076A8
std::shared_ptr<GraphicsImage> messagebox_corner_w;                 // 5076B0
std::shared_ptr<GraphicsImage> messagebox_border_top;               // 507698
std::shared_ptr<GraphicsImage> messagebox_border_bottom;            // 5076A4
std::shared_ptr<GraphicsImage> messagebox_border_left;              // 50769C
std::shared_ptr<GraphicsImage> messagebox_border_right;             // 5076A0

bool holdingMouseRightButton = false;
bool rightClickItemActionPerformed = false;
bool identifyOrRepairReactionPlayed = false;
bool monsterIdReactionPlayed = false;

std::array<int16_t, 4> RightClickPortraitXmin = {{20, 131, 242, 357}};
std::array<int16_t, 4> RightClickPortraitXmax = {{83, 198, 312, 423}};

bool tryUseItemOnPortrait(Pointi mousePos) {
    if (pParty->pPickedItem.itemId == ITEM_NULL)
        return false;

    mousePos = GameUI_LegacyPoint(mousePos);
    for (int i = 0; i < pParty->pCharacters.size(); ++i) {
        if (mousePos.x > RightClickPortraitXmin[i] && mousePos.x < RightClickPortraitXmax[i] &&
            mousePos.y > 375 && mousePos.y < 466) {
            pParty->activeCharacter().useItem(i, true);
            return true;
        }
    }
    return false;
}

IndexedArray<int, MONSTER_TYPE_FIRST, MONSTER_TYPE_LAST> monster_popup_y_offsets = {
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

// OE addition - colors for monster special attack text.
static constexpr IndexedArray<Color, SPECIAL_ATTACK_FIRST, SPECIAL_ATTACK_LAST> monsterSpecialAttackColors = {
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
static constexpr IndexedArray<Color, MONSTER_SPECIAL_ABILITY_FIRST, MONSTER_SPECIAL_ABILITY_LAST> monsterSpecialAbilityColors = {
    {MONSTER_SPECIAL_ABILITY_MULTI_SHOT, colorTable.Mercury},
    {MONSTER_SPECIAL_ABILITY_SUMMON, colorTable.EasternBlue},
    {MONSTER_SPECIAL_ABILITY_EXPLODE, colorTable.Sunflower}
};

void Inventory_ItemPopupAndAlchemy();
Color GetSpellColor(SpellId spellId);
uint64_t GetExperienceRequiredForLevel(int level);

Pointi GameUI_PopupOffset() {
    auto *host = dynamic_cast<PopupHost *>(Gui::active());
    return host ? host->popupOffset() : Pointi(0, 0);
}

/**
 * @param size                          Size of a popup about what's under the mouse.
 * @return                              Where vanilla puts it, moved like the other popups: right of the mouse in the
 *                                      left half of the screen and left of it in the right half, near the top of the
 *                                      3D view.
 */
static Recti popupBesideMouse(Sizei size) {
    Pointi offset = GameUI_PopupOffset();
    int mouseX = mouse->position().x;
    int x = mouseX <= 320 + offset.x ? mouseX + 30 : mouseX - size.w - 30;
    return Recti(x, 40 + offset.y, size.w, size.h);
}

/**
 * @offset 0x4179BC
 */
static void CharacterUI_DrawTooltip(std::string_view title, std::string_view content) {
    int lucidaHeight = assets->pFontLucida->GetHeight();
    int height = assets->pFontSmallnum->CalcTextHeight(content, 384, 24) + 2 * lucidaHeight + 24;
    PopupBox box;
    box.addTitle(assets->pFontCreate.get(), {12, 12}, 356, colorTable.White, fmt::format("{::}{}\f00000", ui_character_tooltip_header_default_color.tag(), title));
    box.addText(assets->pFontSmallnum.get(), {13, 12 + lucidaHeight}, 355, colorTable.White, std::string(content));
    box.show(Recti(128 + GameUI_PopupOffset().x, mouse->position().y + 30, 384, std::max(64, height)));
}

//----- (004151D9) --------------------------------------------------------
void drawPopupArt(const Recti &area) {
    int uX = area.x;
    int uY = area.y;
    int uWidth = area.w;
    int uHeight = area.h;
    if (!parchment) return;

    render->SetUIClipRect(Recti(uX, uY, uWidth, uHeight));

    int parchment_width = parchment->width();
    int parchment_height = parchment->height();

    int uNumTiles = uWidth / parchment_width;
    if (uWidth % parchment_width) ++uNumTiles;
    int coord_y = uY;
    for (int j = 0; j <= uHeight / parchment_height; j++) {
        int coord_x = uX - parchment_width;
        for (int i = uNumTiles + 1; i; --i) {
            coord_x += parchment_width;
            render->DrawQuad2D(parchment, {coord_x, coord_y});
        }
        coord_y += parchment_height;
    }

    render->DrawQuad2D(messagebox_corner_x, {uX, uY});
    render->DrawQuad2D(messagebox_corner_y, {uX, uY + uHeight - messagebox_corner_y->height()});
    render->DrawQuad2D(messagebox_corner_z, {uX + uWidth - messagebox_corner_z->width(), uY});
    render->DrawQuad2D(messagebox_corner_w, {uX + uWidth - messagebox_corner_z->width(), uY + uHeight - messagebox_corner_y->height()});

    if (uWidth > messagebox_corner_x->width() + messagebox_corner_z->width()) {
        render->SetUIClipRect(Recti(uX + messagebox_corner_x->width(), uY,
                              uWidth - messagebox_corner_z->width() - messagebox_corner_x->width(),
                              uHeight));

        // horizontal borders
        for (int x = uX + messagebox_corner_x->width();
             x < uX + uWidth - messagebox_corner_x->width();
             x += messagebox_border_top->width()) {
            render->DrawQuad2D(messagebox_border_top, {x, uY});
            render->DrawQuad2D(messagebox_border_bottom, {x, uY + uHeight - messagebox_border_bottom->height()});
        }
    }

    // vertical borders
    if (uHeight > messagebox_corner_x->height() + messagebox_corner_y->height()) {
        render->SetUIClipRect(Recti(uX, uY + messagebox_corner_x->height(),
                              uWidth,
                              uHeight - messagebox_corner_y->height() - messagebox_corner_x->height()));

        for (int y = uY + messagebox_corner_x->height();
             y < uY + uHeight - messagebox_corner_y->height();
             y += messagebox_border_right->height()) {
            render->DrawQuad2D(messagebox_border_left, {uX, y});
            render->DrawQuad2D(messagebox_border_right, {uX + uWidth - messagebox_border_right->width() - 1, y});
        }
    }
    render->ResetUIClipRect();
}

RgbaImage composePopupFrame(Sizei size) {
    RgbaImageView top = messagebox_border_top->rgba();
    RgbaImageView bottom = messagebox_border_bottom->rgba();
    RgbaImageView left = messagebox_border_left->rgba();
    RgbaImageView right = messagebox_border_right->rgba();
    RgbaImageView topLeft = messagebox_corner_x->rgba();
    RgbaImageView bottomLeft = messagebox_corner_y->rgba();
    RgbaImageView topRight = messagebox_corner_z->rgba();
    RgbaImageView bottomRight = messagebox_corner_w->rgba();

    RgbaImage result = RgbaImage::solid(Color(), size);
    pasteImage(&result, mirrorTile(top, {size.w, top.height()}), {0, 0});
    pasteImage(&result, mirrorTile(bottom, {size.w, bottom.height()}), {0, size.h - bottom.height()});
    pasteImage(&result, mirrorTile(left, {left.width(), size.h}), {0, 0});
    pasteImage(&result, mirrorTile(right, {right.width(), size.h}), {size.w - right.width() - 1, 0}); // Like vanilla's.
    blendImage(&result, topLeft, {0, 0});
    blendImage(&result, bottomLeft, {0, size.h - bottomLeft.height()});
    blendImage(&result, topRight, {size.w - topRight.width(), 0});
    blendImage(&result, bottomRight, {size.w - topRight.width(), size.h - bottomRight.height()}); // Like vanilla's.
    return result;
}

//----- (0041D895) --------------------------------------------------------
void GameUI_DrawItemInfo(Item *inspect_item) {
    if (inspect_item->itemId == ITEM_NULL)
        return;

    std::shared_ptr<GraphicsImage> inspect_item_image = assets->getIcon(inspect_item->GetIconName());

    Recti iteminfo_window = popupBesideMouse({384, 180});
    int itemXspacing = 100 - inspect_item_image->width();
    int itemYspacing = 144 - inspect_item_image->height();
    if (itemXspacing > 0) itemXspacing = itemXspacing / 2;
    if (itemYspacing <= 0) {
        itemYspacing = 0;
    } else {
        itemYspacing = itemYspacing / 2;
    }

    // added so window is correct size with broken items
    iteminfo_window.h = inspect_item_image->height() + itemYspacing + 54;

    if (!pItemTable->items[inspect_item->itemId].identifyAndRepairDifficulty)
        inspect_item->SetIdentified();

    int GoldAmount = 0;
    if (inspect_item->isGold())
        GoldAmount = inspect_item->goldAmount;

    if (pParty->hasActiveCharacter()) {
        SpeechId speech = SPEECH_NONE;

        // try to identify
        if (!inspect_item->IsIdentified()) {
            if (pParty->activeCharacter().CanIdentify(*inspect_item) == 1)
                inspect_item->SetIdentified();
            speech = SPEECH_ID_ITEM_FAIL;
            if (!inspect_item->IsIdentified()) {
                engine->_statusBar->setEvent(LSTR_IDENTIFY_FAILED);
            } else {
                speech = SPEECH_ID_ITEM_STRONG;
                if (inspect_item->GetValue() < 100 * (pParty->activeCharacter().uLevel + 5))
                    speech = SPEECH_ID_ITEM_WEAK;
            }
        }
        inspect_item->UpdateTempBonus(pParty->GetPlayingTime());
        if (inspect_item->IsBroken()) {
            if (pParty->activeCharacter().CanRepair(*inspect_item) == 1)
                inspect_item->SetRepaired();
            if (!inspect_item->IsBroken()) { // Repair success outranks any identification speech, repair failure yields to it.
                speech = SPEECH_REPAIR_SUCCESS;
            } else {
                engine->_statusBar->setEvent(LSTR_REPAIR_FAILED);
                if (speech == SPEECH_NONE)
                    speech = SPEECH_REPAIR_FAIL;
            }
        }
        // TODO(pskelton): replace identifyOrRepairReactionPlayed with a check that the character is already reacting.
        if (speech != SPEECH_NONE && !identifyOrRepairReactionPlayed) {
            pParty->activeCharacter().playReaction(speech);
            identifyOrRepairReactionPlayed = true;
        }
    }

    GUIFont *arrus = assets->pFontArrus.get();
    GUIFont *comic = assets->pFontComic.get();
    PopupBox box;
    box.setClipped(true);

    if (inspect_item->IsBroken() || !inspect_item->IsIdentified()) {
        Picture &picture = box.addPicture(inspect_item_image, {itemXspacing, itemYspacing + 30});
        if (inspect_item->IsBroken())
            picture.setTint(colorTable.Red);
        std::string status = localization->str(inspect_item->IsBroken() ? LSTR_BROKEN_ITEM : LSTR_NOT_IDENTIFIED);
        int width = iteminfo_window.w - 24;
        int height = iteminfo_window.h - 12;
        box.addTitle(arrus, {0, 12}, width, colorTable.PaleCanary, inspect_item->GetDisplayName());
        box.addTitle(arrus, {100, height / 2 - arrus->CalcTextHeight(status, width, 0) / 2}, width - 100, colorTable.TorchRed, status);
        box.show(Recti(iteminfo_window.topLeft(), Sizei(iteminfo_window.w, std::max(iteminfo_window.h, 64))));
        return;
    }

    std::array<std::string, 3> text;

    text[0] = localization->format(
        LSTR_TYPE_S,
        pItemTable->items[inspect_item->itemId].unidentifiedName);

    switch (inspect_item->type()) {
        case ITEM_TYPE_SINGLE_HANDED:
        case ITEM_TYPE_TWO_HANDED: {
            text[1] = fmt::format("{}: +{}   {}: {}d{}",
                                  localization->str(LSTR_ATTACK),
                                  inspect_item->GetDamageMod(),
                                  localization->str(LSTR_DAMAGE),
                                  inspect_item->GetDamageDice(),
                                  inspect_item->GetDamageRoll());
            if (inspect_item->GetDamageMod())
                text[1] += fmt::format("+{}", inspect_item->GetDamageMod());
            break;
        }

        case ITEM_TYPE_BOW:
            text[1] = fmt::format("{}: +{}   {}: {}d{}",
                                  localization->str(LSTR_SHOOT),
                                  inspect_item->GetDamageMod(),
                                  localization->str(LSTR_DAMAGE),
                                  inspect_item->GetDamageDice(),
                                  inspect_item->GetDamageRoll());
            if (inspect_item->GetDamageMod())
                text[1] += fmt::format("+{}", inspect_item->GetDamageMod());
            break;

        case ITEM_TYPE_ARMOUR:
        case ITEM_TYPE_SHIELD:
        case ITEM_TYPE_HELMET:
        case ITEM_TYPE_BELT:
        case ITEM_TYPE_CLOAK:
        case ITEM_TYPE_GAUNTLETS:
        case ITEM_TYPE_BOOTS:
        case ITEM_TYPE_RING:
        case ITEM_TYPE_AMULET:
            if (inspect_item->GetDamageDice())
                text[1] = fmt::format("{}: +{}",
                                      localization->str(LSTR_ARMOR),
                                      inspect_item->GetDamageDice() + inspect_item->GetDamageMod());
            break;

        default:
            break;
    }

    if (!GoldAmount) {
        // this is CORRECT! do not move to switch!
        if (inspect_item->isPotion()) {
            if (inspect_item->potionPower)
                text[2] = fmt::format("{}: {}", localization->str(LSTR_POWER), inspect_item->potionPower);
        } else if (inspect_item->isReagent()) {
            text[2] = fmt::format("{}: {}", localization->str(LSTR_POWER), inspect_item->GetReagentPower());
        } else if (inspect_item->standardEnchantment) {
            text[2] = fmt::format("{}: {} +{}",
                                  localization->str(LSTR_SPECIAL),
                                  pItemTable->standardEnchantments[*inspect_item->standardEnchantment].attributeName,
                                  inspect_item->standardEnchantmentStrength);
        } else if (inspect_item->specialEnchantment != ITEM_ENCHANTMENT_NULL) {
            text[2] = fmt::format("{}: {}",
                                  localization->str(LSTR_SPECIAL),
                                  pItemTable->specialEnchantments[inspect_item->specialEnchantment].description);
        } else if (inspect_item->isWand()) {
            text[2] = fmt::sprintf(localization->str(LSTR_FMT_S_U_OUT_OF_U),
                                   localization->str(LSTR_CHARGES),
                                   inspect_item->numCharges,
                                   inspect_item->maxCharges);
        }
    }

    const std::string &description = pItemTable->items[inspect_item->itemId].description;
    std::string name = inspect_item->GetIdentifiedName();
    bool hasTempBonus = (inspect_item->flags & ITEM_TEMP_BONUS) &&
                        (inspect_item->specialEnchantment != ITEM_ENCHANTMENT_NULL || inspect_item->standardEnchantment);
    int width = iteminfo_window.w - 12;
    int textHeight = 3 * (arrus->GetHeight() + 8);
    for (const std::string &s : text)
        if (!s.empty())
            textHeight += comic->CalcTextHeight(s, width, 100) + 3;
    if (!description.empty())
        textHeight += assets->pFontSmallnum->CalcTextHeight(description, width, 100);
    iteminfo_window.h = std::max(inspect_item_image->height() + itemYspacing + 54, textHeight);
    if (hasTempBonus)
        iteminfo_window.h += comic->GetHeight();
    int nameShift = arrus->CalcTextHeight(name, width - 24, 0) >= arrus->GetHeight() ? arrus->GetHeight() : 0; // A name that wraps pushes the texts down a line.
    iteminfo_window.h += nameShift;
    int height = iteminfo_window.h - 12;

    box.addPicture(inspect_item_image, {itemXspacing, (height - inspect_item_image->height()) / 2});
    int y = nameShift + 35;
    for (const std::string &s : text) {
        if (!s.empty()) {
            box.addText(comic, {100, y}, width - 100, colorTable.White, s);
            y += comic->CalcTextHeight(s, width, 100) + 3;
        }
    }
    if (!description.empty())
        box.addText(assets->pFontSmallnum.get(), {100, y}, width - 100, colorTable.White, description);
    box.addTitle(arrus, {12, 12}, width - 24, colorTable.PaleCanary, name);

    if (GoldAmount) {
        box.addText(comic, {100, height - comic->GetHeight()}, width - 100, colorTable.White,
                    fmt::format("{}: {}", localization->str(LSTR_VALUE), GoldAmount));
    } else {
        if (hasTempBonus) {
            LongCivilDuration d = (inspect_item->enchantmentExpirationTime - pParty->GetPlayingTime()).toLongCivilDuration();

            std::string txt4 = "Duration:";
            bool formatting = false;

            // TODO(captainurist): check how other durations are formatted, this is not the only place that creates
            //                     a CivilDuration. Unify the code?

            formatting |= d.years != 0;
            if (formatting)
                txt4 += fmt::format(" {}:yr", d.years);

            formatting |= d.months != 0;
            if (formatting)
                txt4 += fmt::format(" {}:mo", d.months);

            formatting |= d.days != 0;
            if (formatting)
                txt4 += fmt::format(" {}:dy", d.days);

            formatting |= d.hours != 0;
            if (formatting)
                txt4 += fmt::format(" {}:hr", d.hours);

            formatting |= d.minutes != 0;
            if (formatting)
                txt4 += fmt::format(" {}:mn", d.minutes);

            box.addText(comic, {100, height - 2 * comic->GetHeight()}, width - 100, colorTable.White, txt4);
        }

        std::string txt2 = fmt::format("{}: {}", localization->str(LSTR_VALUE), inspect_item->GetValue());
        box.addText(comic, {100, height - comic->GetHeight()}, width - 100, colorTable.White, txt2);

        std::string txt3;
        if (inspect_item->flags & ITEM_STOLEN) {
            txt3 = localization->str(LSTR_STOLEN);
        } else if (inspect_item->flags & ITEM_HARDENED) {
            txt3 = localization->str(LSTR_HARDENED);
        }
        if (!txt3.empty()) {
            int x = comic->GetLineWidth(txt2) + 132;
            box.addText(comic, {x, height - comic->GetHeight()}, width - x, colorTable.Red, txt3);
        }
    }

    box.show(Recti(iteminfo_window.topLeft(), Sizei(iteminfo_window.w, std::max(iteminfo_window.h, 64))));
}

namespace {

/**
 * Portrait of a monster, 128 units square, on black and in a frame one unit outside it.
 */
class MonsterDoll : public Widget {
 public:
    /**
     * @param frame                     Frame of the monster's sprite.
     * @param yOffset                   Where the sprite's top is in the portrait.
     */
    MonsterDoll(SpriteFrame *frame, int yOffset) : _frame(frame), _yOffset(yOffset) {
        setMouseTransparent(true);
        box().setMinSize({128, 128});
        box().setMaxSize({128, 128});
    }

    virtual void paint() override {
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

 private:
    SpriteFrame *_frame = nullptr;
    int _yOffset = 0;
};

/**
 * Bar of a monster's hit points, with its end caps outside the widget. The bar is as long as the monster's full hit
 * points, from 25 to 200 units, and it's green, yellow or red by the share of them that the monster has left.
 *
 * @offset 0x41AF52
 */
class MonsterHealthBar : public Widget {
 public:
    explicit MonsterHealthBar(const Actor &actor) {
        setMouseTransparent(true);

        unsigned int length = std::clamp(actor.monsterInfo.hp, 25u, 200u);

        _bar = game_ui_monster_hp_green;
        if (actor.hp <= (0.34 * actor.monsterInfo.hp)) {
            _bar = game_ui_monster_hp_red;
        } else if (actor.hp <= (0.67 * actor.monsterInfo.hp)) {
            _bar = game_ui_monster_hp_yellow;
        }

        unsigned int filled = length;
        if (actor.hp < static_cast<int>(actor.monsterInfo.hp))
            filled = (length * actor.hp) / actor.monsterInfo.hp;
        _length = length;
        _filled = filled;

        box().setMinSize({_length, 20});
        box().setMaxSize({_length, 20});
    }

    [[nodiscard]] int length() const {
        return _length;
    }

    virtual void paint() override {
        Recti area = rect();
        render->SetUIClipRect(area);
        render->DrawQuad2D(game_ui_monster_hp_background, area.topLeft());
        render->SetUIClipRect(Recti(area.topLeft(), Sizei(_filled, area.h)));
        render->DrawQuad2D(_bar, area.topLeft() + Pointi(0, 2));
        render->ResetUIClipRect();
        render->DrawQuad2D(game_ui_monster_hp_border_left, area.topLeft() - Pointi(5, 0));
        render->DrawQuad2D(game_ui_monster_hp_border_right, area.topRight());
    }

 private:
    std::shared_ptr<GraphicsImage> _bar;
    int _length = 0;
    int _filled = 0;
};

} // namespace

/**
 * Shows the popup of a monster beside the mouse, with as much about it as the active character's Monster ID skill
 * tells. The character reacts to the monster once per right click.
 *
 * @param actorId                       Monster to show.
 */
static void showMonsterPopup(int actorId) {
    /// Geometry hardcoded constants
    const int X_LEFT_COLUMN = 12                            // "Effects" label
        , X_EFFECT_LIST = X_LEFT_COLUMN + 16                // Effects list
        , X_RIGHT_COLUMN = 150                              // Most right-side labels
        , X_RIGHT_INDENTED = X_RIGHT_COLUMN + 20            // Resistance labels & extended spells/specials
        , X_RIGHT_DEFAULT_SPELLS = X_RIGHT_COLUMN + 70      // Spells when "extended" is off
        , X_RIGHT_DATA = X_RIGHT_COLUMN + 91                // Numbers
        , X_POS_DOLL = X_LEFT_COLUMN + 1                    // 1px frame
        , Y_POS_DOLL = 52
        , SIZE_DOLL = 128
        , Y_EFFECT_LIST = Y_POS_DOLL + SIZE_DOLL            // Lower edge doll frame - add an empty line!
        , RIGHT_BOTTOM_MARGIN = 16;                         // Added to measured bottom and right edge of rendered text

    // TODO(captainurist): function-local static, the doll's animation state should live in the popup window.
    static Actor pMonsterInfoUI_Doll;
    MonsterInfo &monsterInfo = pActors[actorId].monsterInfo;

    /*------------------------------- Determine Detail Level -------------------------------*/
    // Debug option for full info
    bool monster_full_informations = engine->config->debug.FullMonsterID.value();
    bool normal_level = monster_full_informations;
    bool expert_level = monster_full_informations;
    bool master_level = monster_full_informations;
    bool grandmaster_level = monster_full_informations;
    bool for_effects = monster_full_informations;
    bool showCurrentHp = monster_full_informations || pParty->pPartyBuffs[PARTY_BUFF_DETECT_LIFE].Active();

    if (pParty->hasActiveCharacter()) {
        Mastery skill_mastery = MASTERY_NONE;
        CombinedSkillValue idMonsterSkill = pParty->activeCharacter().getActualSkillValue(SKILL_MONSTER_ID);
        int skill_points = idMonsterSkill.level();

        if (skill_points > 0) {
            skill_mastery = idMonsterSkill.mastery();
            if (skill_mastery == MASTERY_NOVICE) {
                if (skill_points + 10 >= monsterInfo.level)
                    normal_level = true;
            } else if (skill_mastery == MASTERY_EXPERT) {
                if (2 * skill_points + 10 >= monsterInfo.level) {
                    normal_level = true;
                    expert_level = true;
                }
            } else if (skill_mastery == MASTERY_MASTER) {
                if (3 * skill_points + 10 >= monsterInfo.level) {
                    normal_level = true;
                    expert_level = true;
                    master_level = true;
                    for_effects = true;
                }
            } else if (skill_mastery == MASTERY_GRANDMASTER) {
                normal_level = true;
                expert_level = true;
                master_level = true;
                grandmaster_level = true;
                for_effects = true;
            }
        }

        // Only play reaction once per right click.
        if (pActors[actorId].aiState != Dead && pActors[actorId].aiState != Dying &&
            !monsterIdReactionPlayed && skill_mastery != MASTERY_NONE) {
            SpeechId speech;
            if (normal_level || expert_level || master_level || grandmaster_level) {
                if (monsterInfo.level >= pParty->activeCharacter().uLevel - 5) {
                    speech = SPEECH_ID_MONSTER_STRONG;
                } else {
                    speech = SPEECH_ID_MONSTER_WEAK;
                }
            } else {
                speech = SPEECH_ID_MONSTER_FAIL;
            }
            pParty->activeCharacter().playReaction(speech);
            monsterIdReactionPlayed = true;
        }
    }

    /*------------------------------- Doll -------------------------------*/
    Duration actionLen;
    if (monsterInfo.id == pMonsterInfoUI_Doll.monsterInfo.id) {
        actionLen = pMonsterInfoUI_Doll.currentActionLength;
    } else {
        // copy actor info if different
        pMonsterInfoUI_Doll = pActors[actorId];
        pMonsterInfoUI_Doll.currentActionAnimation = ANIM_Bored;
        pMonsterInfoUI_Doll.currentActionTime = 0_ticks;
        actionLen = Duration::randomRealtimeSeconds(vrng, 1, 3);
        pMonsterInfoUI_Doll.currentActionLength = actionLen;
    }

    if (pMonsterInfoUI_Doll.currentActionTime > actionLen) {
        pMonsterInfoUI_Doll.currentActionTime = 0_ticks;
        if (pMonsterInfoUI_Doll.currentActionAnimation == ANIM_Bored ||
            pMonsterInfoUI_Doll.currentActionAnimation == ANIM_AtkMelee) {
            pMonsterInfoUI_Doll.currentActionAnimation = ANIM_Standing;
            pMonsterInfoUI_Doll.currentActionLength = Duration::randomRealtimeSeconds(vrng, 1, 2);
        } else {
            // rand();
            pMonsterInfoUI_Doll.currentActionAnimation = ANIM_Bored;
            if (!isPeasant(pMonsterInfoUI_Doll.monsterInfo.id) && vrng->random(30) < 100)
                pMonsterInfoUI_Doll.currentActionAnimation = ANIM_AtkMelee;
            pMonsterInfoUI_Doll.currentActionLength =
                    pSpriteFrameTable
                            ->pSpriteSFrames[pActors[actorId].spriteIds[pMonsterInfoUI_Doll.currentActionAnimation]]
                            .animationLength;
        }
    }

    SpriteFrame *dollFrame = pSpriteFrameTable->GetFrame(pActors[actorId].spriteIds[pMonsterInfoUI_Doll.currentActionAnimation],
                                                         pMonsterInfoUI_Doll.currentActionTime);
    int dollYOffset = monster_popup_y_offsets[monsterTypeForMonsterId(monsterInfo.id)] - 40;
    pMonsterInfoUI_Doll.currentActionTime += animTimer->dt();

    // Additionally show Attack2 if Attack1 is visible, and Special Attack (Break, Insanity...) if Spells are visible:
    bool extended = engine->config->settings.ExtendedMonsterInfo.value();

    struct PopupText {
        Pointi position;
        Color color;
        std::string text;
    };
    std::vector<PopupText> texts;
    auto addText = [&texts](int x, int y, Color color, std::string text) {
        texts.push_back({{x, y}, color, std::move(text)});
    };

    /*------------------------------- Left side -------------------------------*/
    GUIFont *font = assets->pFontSmallnum.get();
    int lineAdvance = assets->pFontSmallnum->GetHeight() - 3;
    int pTextHeight = Y_EFFECT_LIST + lineAdvance;  // Start effects below portrait
    addText(X_LEFT_COLUMN, pTextHeight, colorTable.Jonquil, localization->str(LSTR_EFFECTS));
    pTextHeight += lineAdvance;
    if (!for_effects) {
        addText(X_EFFECT_LIST, pTextHeight, colorTable.White, localization->str(LSTR_UNKNOWN_VALUE));
        pTextHeight += lineAdvance;
    } else {
        bool hasBuffs = false;
        for (ActorBuff buff : pActors[actorId].buffs.indices()) {
            if (pActors[actorId].buffs[buff].Active()) {
                hasBuffs = true;
                std::string text = localization->actorBuffName(buff);
                if (!text.empty()) {
                    addText(X_EFFECT_LIST, pTextHeight, GetSpellColor(spellForActorBuff(buff)), text);
                    pTextHeight += lineAdvance;
                }
            }
        }
        if (!hasBuffs) {
            addText(X_EFFECT_LIST, pTextHeight, colorTable.White, localization->str(LSTR_NONE));
            pTextHeight += lineAdvance;
        }
    }

    /*------------------------------- Right side -------------------------------*/
    int leftTextHeight = pTextHeight;
    pTextHeight = Y_POS_DOLL;
    int maxWidth = 0; // The max width of the info at X_RIGHT_DATA
    auto addData = [&](int y, std::string text) {
        maxWidth = std::max(maxWidth, font->GetLineWidth(text));
        addText(X_RIGHT_DATA, y, colorTable.White, std::move(text));
    };

    std::string hpStr, acStr;
    if (normal_level) {
        hpStr = fmt::format("{}", monsterInfo.hp);
        acStr = fmt::format("{}", monsterInfo.ac);
    } else {
        hpStr = acStr = localization->str(LSTR_UNKNOWN_VALUE);
    }
    if (showCurrentHp && extended)
        hpStr = fmt::format("{} / {}", pActors[actorId].hp, hpStr);
    addText(X_RIGHT_COLUMN, pTextHeight, colorTable.Jonquil, localization->str(LSTR_HIT_POINTS));
    addData(pTextHeight, hpStr);
    pTextHeight += lineAdvance;
    addText(X_RIGHT_COLUMN, pTextHeight, colorTable.Jonquil, localization->str(LSTR_ARMOR_CLASS));
    addData(pTextHeight, acStr);
    pTextHeight += 2 * lineAdvance;

    // TODO(captainurist): Display ranged attack as "Ranged attack". This currently doesn't fit in the table, we used to
    //                     just do attackStr + " R" but that's cryptic. Redo properly with dynamic alignment.

    std::string attackStr, damageStr;
    if (expert_level) {
        attackStr = displayNameForDamageType(monsterInfo.attack1Type, localization);
        if (monsterInfo.attack1DamageBonus) {
            damageStr = fmt::format("{}d{}+{}", monsterInfo.attack1DamageDiceRolls, monsterInfo.attack1DamageDiceSides, monsterInfo.attack1DamageBonus);
        } else {
            damageStr = fmt::format("{}d{}", monsterInfo.attack1DamageDiceRolls, monsterInfo.attack1DamageDiceSides);
        }
    } else {
        attackStr = damageStr = localization->str(LSTR_UNKNOWN_VALUE);
    }
    addText(X_RIGHT_COLUMN, pTextHeight, colorTable.Jonquil, localization->str(LSTR_ATTACK));
    addData(pTextHeight, attackStr);
    pTextHeight += lineAdvance;
    addText(X_RIGHT_COLUMN, pTextHeight, colorTable.Jonquil, localization->str(LSTR_DAMAGE));
    addData(pTextHeight, damageStr);
    if (expert_level && extended && monsterInfo.attack2Chance > 0 && (monsterInfo.attack2DamageDiceRolls > 0 || monsterInfo.attack2DamageBonus > 0)) {
        attackStr = displayNameForDamageType(monsterInfo.attack2Type, localization);
        if (monsterInfo.attack2DamageBonus) {
            damageStr = fmt::format("{}d{}+{}", monsterInfo.attack2DamageDiceRolls, monsterInfo.attack2DamageDiceSides, monsterInfo.attack2DamageBonus);
        } else {
            damageStr = fmt::format("{}d{}", monsterInfo.attack2DamageDiceRolls, monsterInfo.attack2DamageDiceSides);
        }
        pTextHeight += lineAdvance;
        addText(X_RIGHT_COLUMN, pTextHeight, colorTable.Jonquil, localization->str(LSTR_ATTACK));
        addData(pTextHeight, attackStr);
        pTextHeight += lineAdvance;
        addText(X_RIGHT_COLUMN, pTextHeight, colorTable.Jonquil, localization->str(LSTR_DAMAGE));
        addData(pTextHeight, damageStr);
    }
    if (master_level && extended && monsterInfo.specialAttackType != SPECIAL_ATTACK_NONE) {
        pTextHeight += lineAdvance;
        addText(X_RIGHT_INDENTED, pTextHeight, monsterSpecialAttackColors[monsterInfo.specialAttackType],
                localization->specialAttackName(monsterInfo.specialAttackType));
    }
    if (master_level && extended && monsterInfo.specialAbilityType != MONSTER_SPECIAL_ABILITY_NONE) {
        pTextHeight += lineAdvance;
        addText(X_RIGHT_INDENTED, pTextHeight, monsterSpecialAbilityColors[monsterInfo.specialAbilityType],
                localization->monsterSpecialAbilityName(monsterInfo.specialAbilityType));
    }
    pTextHeight += 2 * lineAdvance;

    std::string spellTitleStr = localization->str(LSTR_SPELL);
    std::string spell1Str, spell2Str, spell3Str; // 1 is in-line with spellTitleStr (only non-extended), 2 and 3 own lines
    int spellX = extended ? X_RIGHT_INDENTED : X_RIGHT_DEFAULT_SPELLS;
    if (master_level) {
        if (monsterInfo.spell1Id == SPELL_NONE && monsterInfo.spell2Id == SPELL_NONE) {
            spell1Str = localization->str(LSTR_NONE);
            spellX = X_RIGHT_DATA;
        }
        if (monsterInfo.spell1Id != SPELL_NONE && monsterInfo.spell2Id != SPELL_NONE)
            spellTitleStr = localization->str(LSTR_SPELLS);
        if (monsterInfo.spell1Id != SPELL_NONE) {
            if (extended) {
                spell2Str = fmt::format("{} {}", pSpellStats->pInfos[monsterInfo.spell1Id].pShortName, localization->skillValueShortString(monsterInfo.spell1SkillMastery));
            } else {
                spell1Str = pSpellStats->pInfos[monsterInfo.spell1Id].pShortName;
            }
        }
        if (monsterInfo.spell2Id != SPELL_NONE) {
            if (extended) {
                spell3Str = fmt::format("{} {}", pSpellStats->pInfos[monsterInfo.spell2Id].pShortName, localization->skillValueShortString(monsterInfo.spell2SkillMastery));
            } else {
                spell2Str = pSpellStats->pInfos[monsterInfo.spell2Id].pShortName;
            }
        }
    } else {
        spell1Str = localization->str(LSTR_UNKNOWN_VALUE);
        spellX = X_RIGHT_DATA;
    }
    addText(X_RIGHT_COLUMN, pTextHeight, colorTable.Jonquil, spellTitleStr);
    if (!spell1Str.empty())
        addText(spellX, pTextHeight, colorTable.White, spell1Str);
    if (!spell2Str.empty()) {
        pTextHeight += lineAdvance;
        addText(spellX, pTextHeight, colorTable.White, spell2Str);
    }
    if (!spell3Str.empty()) {
        pTextHeight += lineAdvance;
        addText(spellX, pTextHeight, colorTable.White, spell3Str);
    }
    pTextHeight += 2 * lineAdvance;

    std::array<std::string, 10> resTypes = {
        localization->spellSchoolName(MAGIC_SCHOOL_FIRE),
        localization->spellSchoolName(MAGIC_SCHOOL_AIR),
        localization->spellSchoolName(MAGIC_SCHOOL_WATER),
        localization->spellSchoolName(MAGIC_SCHOOL_EARTH),
        localization->spellSchoolName(MAGIC_SCHOOL_SPIRIT),
        localization->spellSchoolName(MAGIC_SCHOOL_MIND),
        localization->spellSchoolName(MAGIC_SCHOOL_BODY),
        localization->spellSchoolName(MAGIC_SCHOOL_LIGHT),
        localization->spellSchoolName(MAGIC_SCHOOL_DARK),
        localization->str(LSTR_PHYSICAL)
    };

    std::array<int, 10> resValues = {
        monsterInfo.resFire,
        monsterInfo.resAir,
        monsterInfo.resWater,
        monsterInfo.resEarth,
        monsterInfo.resSpirit,
        monsterInfo.resMind,
        monsterInfo.resBody,
        monsterInfo.resLight,
        monsterInfo.resDark,
        monsterInfo.resPhysical, // Physical & Dark were switched, was a bug?
    };

    addText(X_RIGHT_COLUMN, pTextHeight, colorTable.Jonquil, localization->str(LSTR_RESISTANCES));
    pTextHeight += lineAdvance;

    std::string resStr;
    for (int i = 0; i < 10; i++) {
        if (!grandmaster_level) {
            resStr = localization->str(LSTR_UNKNOWN_VALUE);
        } else if (resValues[i] == 200) {
            resStr = localization->str(LSTR_IMMUNE);
        } else if (resValues[i]) {
            if (extended) {
                resStr = fmt::format("{}", resValues[i]);
            } else {
                resStr = localization->str(LSTR_RESISTANT);
            }
        } else {
            resStr = localization->str(LSTR_NONE);
        }

        addText(X_RIGHT_INDENTED, pTextHeight, colorTable.Jonquil, resTypes[i]);
        addData(pTextHeight, resStr);
        pTextHeight += lineAdvance;
    }

    /*------------------------------- Bottom -------------------------------*/
    if (leftTextHeight > pTextHeight) pTextHeight = leftTextHeight;
    pTextHeight += lineAdvance;

    std::vector<PopupText> titles;

    // cast spell: Detect life
    if (showCurrentHp && !extended) {
        titles.push_back({{0, pTextHeight}, colorTable.White, fmt::format("{}: {}", localization->str(LSTR_CURRENT_HIT_POINTS), pActors[actorId].hp)});
        pTextHeight += lineAdvance;
    }

    // Debug - show actor AI state with full information
    if (monster_full_informations) {
        titles.push_back({{0, pTextHeight}, colorTable.White, fmt::format("ActorId: {}   AI State: {}", actorId, std::to_underlying(pActors[actorId].aiState))});
        pTextHeight += lineAdvance;
    }

    int width = X_RIGHT_DATA + maxWidth + RIGHT_BOTTOM_MARGIN;
    int height = pTextHeight + RIGHT_BOTTOM_MARGIN;

    PopupBox box;
    box.addWidget(std::make_unique<MonsterDoll>(dollFrame, dollYOffset), {X_POS_DOLL, Y_POS_DOLL});
    box.addTitle(assets->pFontComic.get(), {0, 12}, width, colorTable.PaleCanary, pActors[actorId].GetDisplayName());
    auto healthBar = std::make_unique<MonsterHealthBar>(pActors[actorId]);
    int healthBarX = (width - healthBar->length()) / 2;
    box.addWidget(std::move(healthBar), {healthBarX, 32});
    for (PopupText &text : texts)
        box.addText(font, text.position, width - text.position.x, text.color, std::move(text.text));
    for (PopupText &title : titles)
        box.addTitle(font, title.position, width, title.color, std::move(title.text));
    box.show(Recti(popupBesideMouse({320, 320}).topLeft(), Sizei(width, std::max(height, 64))));
}

/**
  * @offset 0x00417BB5
  *
  * @brief Generating message for skill description popup.
  *
  * @param uPlayerID                     Character identifier.
  * @param uPlayerSkillType              Skill type identifier.
  */
std::string CharacterUI_GetSkillDescText(int uPlayerID, Skill uPlayerSkillType) {
    size_t line_width = std::max({
        assets->pFontSmallnum->GetLineWidth(localization->str(LSTR_NORMAL)),
        assets->pFontSmallnum->GetLineWidth(localization->str(LSTR_EXPERT)),
        assets->pFontSmallnum->GetLineWidth(localization->str(LSTR_MASTER)),
        assets->pFontSmallnum->GetLineWidth(localization->str(LSTR_GRAND_1)),
        assets->pFontSmallnum->GetLineWidth(localization->str(LSTR_BONUS_2))
    });

    int base_skill = pParty->pCharacters[uPlayerID].getSkillValue(uPlayerSkillType).level();
    int actual_skill = pParty->pCharacters[uPlayerID].getActualSkillValue(uPlayerSkillType).level();

    std::string Description = localization->skillDescription(uPlayerSkillType);
    if (!localization->skillDescriptionNormal(uPlayerSkillType).empty()) {
        Description = fmt::format("{}\n\n", Description);

        for (Mastery mastery : allSkillMasteries()) {
            Description += fmt::format(
                "{::}{}\t{:03}:\t{:03}{}\t000\n",
                GetSkillColor(pParty->pCharacters[uPlayerID].classType, uPlayerSkillType, mastery).tag(),
                localization->masteryName(mastery),
                line_width + 3,
                line_width + 10,
                localization->skillDescription(uPlayerSkillType, mastery)
            );
        }
    }

    if (base_skill != actual_skill)
        Description += fmt::format("{::}\n{}\t{:03}:\t{:03}+{}\n", colorTable.White.tag(), localization->str(LSTR_BONUS_2), line_width + 3, line_width + 10, actual_skill - base_skill);

    return Description;
}

void CharacterUI_SkillsTab_ShowHint() {
    Pointi mousePos = GameUI_LegacyPoint(mouse->position());
    int pX = mousePos.x;
    int pY = mousePos.y;

    if (pX < 24 || pX > 455 || pY < 18 || pY > 36) {
        for (Button *button : pGUIWindow_CurrentMenu->widgetButtons()) {
            if (button->message() == UIMSG_SkillUp && button->hitRect().contains(mouse->position())) {
                Skill skill = static_cast<Skill>(button->param());
                std::string pSkillDescText = CharacterUI_GetSkillDescText(pParty->activeCharacterIndex(), skill);
                CharacterUI_DrawTooltip(localization->skillName(skill), pSkillDescText);
                return;
            }
        }
    } else {
        CharacterUI_DrawTooltip(localization->str(LSTR_SKILL_POINTS), localization->skillPointsDescription());
    }
}

//----- (00418083) --------------------------------------------------------
void CharacterUI_StatsTab_ShowHint() {
    int pStringNum;         // edi@1
    Color pTextColor;  // eax@15
    std::string pHourWord;  // ecx@17
    std::string pDayWord;   // eax@20

    pStringNum = characterRecord()->statAt(mouse->position());
    if (pStringNum < 0)
        pStringNum = 26; // Anywhere off the stats shows the class description.

    switch (pStringNum) {
        case 0:  // Attributes
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
            CharacterUI_DrawTooltip(
                localization->attributeName(static_cast<Attribute>(pStringNum)),
                localization->attributeDescription(static_cast<Attribute>(pStringNum)));
            break;
        case 7:  // Health Points
            CharacterUI_DrawTooltip(localization->str(LSTR_HIT_POINTS), localization->hpDescription());
            break;
        case 8:  // Spell Points
            CharacterUI_DrawTooltip(localization->str(LSTR_SPELL_POINTS), localization->spDescription());
            break;
        case 9:  // Armour class
            CharacterUI_DrawTooltip(localization->str(LSTR_ARMOR_CLASS), localization->armourClassDescription());
            break;
        case 10:  // Character Condition
        {
            std::string str = std::string(localization->characterConditionDescription()) + "\n";

            for (Condition condition : conditionImportancyTable()) {
                if (pParty->activeCharacter().conditions.has(condition)) {
                    str += " \n";
                    Duration condition_time = pParty->GetPlayingTime() - pParty->activeCharacter().conditions.get(condition);
                    CivilDuration d = condition_time.toCivilDuration();
                    pTextColor = GetConditionDrawColor(condition);
                    str += fmt::format("{::}{}\f00000 - ", pTextColor.tag(), localization->characterConditionName(condition));
                    if (d.hours && d.hours <= 1) {
                        pHourWord = localization->str(LSTR_HOUR);
                    } else {
                        pHourWord = localization->str(LSTR_HOURS);
                    }
                    if (d.days && d.days <= 1) {
                        pDayWord = localization->str(LSTR_DAY_CAPITALIZED);
                    } else {
                        pDayWord = localization->str(LSTR_DAYS);
                    }
                    str += fmt::format("{} {}, {} {}", d.days, pDayWord, d.hours, pHourWord);
                }
            }

            if (!str.empty())
                CharacterUI_DrawTooltip(localization->str(LSTR_CONDITION), str);
            break;
        }

        case 11:  // Fast Spell
            CharacterUI_DrawTooltip(localization->str(LSTR_QUICK_SPELL), localization->fastSpellDescription());
            break;

        case 12:  // Character Age
            CharacterUI_DrawTooltip(localization->str(LSTR_AGE), localization->ageDescription());
            break;

        case 13:  // Character Level
            CharacterUI_DrawTooltip(localization->str(LSTR_LEVEL), localization->levelDescription());
            break;

        case 14:  // Experience
        {
            int eligbleLevel = pParty->activeCharacter().uLevel;
            do {
                if (pParty->activeCharacter().experience < GetExperienceRequiredForLevel(eligbleLevel))
                    break;
                ++eligbleLevel;
            } while (eligbleLevel <= 10000);

            std::string str;
            if (eligbleLevel > pParty->activeCharacter().uLevel)
                str = localization->format(LSTR_YOU_ARE_ELIGIBLE_TO_TRAIN_TO_U, eligbleLevel);
            int nextLevelExp = GetExperienceRequiredForLevel(eligbleLevel) - pParty->activeCharacter().experience;
            str += "\n" + localization->format(LSTR_YOU_NEED_D_MORE_EXPERIENCE_TO_TRAIN_TO, nextLevelExp, eligbleLevel + 1);
            str = std::string(localization->expDescription()) + "\n \n" + str;

            CharacterUI_DrawTooltip(localization->str(LSTR_EXPERIENCE), str);
            break;
        }

        case 15:  // Attack Bonus
        {
            Duration meleerecov = pParty->activeCharacter().GetAttackRecoveryTime(false);
            // TODO(captainurist): fmt can throw
            // TODO(captainurist): write it out in game seconds?
            std::string description = fmt::sprintf(localization->str(LSTR_FMT_RECOVERY_TIME_D), meleerecov.ticks());
            description = fmt::format("{}\n\n{}", localization->meleeAttackDescription(), description);
            CharacterUI_DrawTooltip(localization->str(LSTR_ATTACK_BONUS), description);
            break;
        }
        case 16:  // Attack Damage
            CharacterUI_DrawTooltip(localization->str(LSTR_ATTACK_DAMAGE), localization->meleeDamageDescription());
            break;

        case 17:  // Missle Bonus
        {
            bool hasBow = !!pParty->activeCharacter().inventory.entry(ITEM_SLOT_BOW);
            InventoryConstEntry weapon = pParty->activeCharacter().inventory.entry(ITEM_SLOT_MAIN_HAND);
            bool hasBlaster = weapon && weapon->skill() == SKILL_BLASTER;
            // TODO(captainurist): fmt can throw
            std::string description;
            if (hasBow || hasBlaster) {
                // Blaster takes precendence in the event both are equipped
                Duration missRecov = pParty->activeCharacter().GetAttackRecoveryTime(!hasBlaster);
                description = fmt::sprintf(localization->str(LSTR_FMT_RECOVERY_TIME_D), missRecov.ticks()); // NOLINT: this is not ::sprintf.
            } else {
                description = localization->str(LSTR_RECOVERY_TIME_NA);
            }
            description = fmt::format("{}\n\n{}", localization->rangedAttackDescription(), description);
            CharacterUI_DrawTooltip(localization->str(LSTR_SHOOT_BONUS), description);
            break;
        }
        case 18:  // Missle Damage
            CharacterUI_DrawTooltip(localization->str(LSTR_SHOOT_DAMAGE), localization->rangedDamageDescription());
            break;

        case 19:  // Fire Resistance
            CharacterUI_DrawTooltip(localization->str(LSTR_FIRE), localization->fireResistanceDescription());
            break;

        case 20:  // Air Resistance
            CharacterUI_DrawTooltip(localization->str(LSTR_AIR), localization->airResistanceDescription());
            break;

        case 21:  // Water Resistance
            CharacterUI_DrawTooltip(localization->str(LSTR_WATER), localization->waterResistanceDescription());
            break;

        case 22:  // Earth Resistance
            CharacterUI_DrawTooltip(localization->str(LSTR_EARTH), localization->earthResistanceDescription());
            break;

        case 23:  // Mind Resistance
            CharacterUI_DrawTooltip(localization->str(LSTR_MIND), localization->mindResistanceDescription());
            break;

        case 24:  // Body Resistance
            CharacterUI_DrawTooltip(localization->str(LSTR_BODY), localization->bodyResistanceDescription());
            break;

        case 25:  // Skill Points
            CharacterUI_DrawTooltip(localization->str(LSTR_SKILL_POINTS), localization->skillPointsDescription());
            break;

        case 26:  // Class description
            CharacterUI_DrawTooltip(localization->expand(localization->className(pParty->activeCharacter().classType)),
                                    localization->classDescription(pParty->activeCharacter().classType));
            break;

        default:
            break;
    }
}

/**
 * Shows the popup that describes a spell, with the skill of its school and its cost at a mastery.
 *
 * @param spell                         Spell to describe.
 * @param y                             Top of the popup.
 * @param skill                         Skill of the spell's school.
 * @param mastery                       Mastery that the spell's cost is shown for.
 */
static void showSpellPopup(SpellId spell, int y, Skill skill, Mastery mastery) {
    SpellInfo &info = pSpellStats->pInfos[spell];

    int maxLineWidth = std::max({
        assets->pFontSmallnum->GetLineWidth(localization->str(LSTR_NORMAL)),
        assets->pFontSmallnum->GetLineWidth(localization->str(LSTR_EXPERT)),
        assets->pFontSmallnum->GetLineWidth(localization->str(LSTR_MASTER)),
        assets->pFontSmallnum->GetLineWidth(localization->str(LSTR_GRAND_1))
    });

    std::string str = fmt::format(
        "{}\n\n{}\t{:03}:\t{:03}{}\t000\n{}\t{:03}:\t{:03}{}\t000\n{}\t{:03}:\t{:03}{}\t000\n{}\t{:03}:\t{:03}{}",
        info.pDescription,
        localization->str(LSTR_NORMAL), maxLineWidth + 3, maxLineWidth + 10, info.pBasicSkillDesc,
        localization->str(LSTR_EXPERT), maxLineWidth + 3, maxLineWidth + 10, info.pExpertSkillDesc,
        localization->str(LSTR_MASTER), maxLineWidth + 3, maxLineWidth + 10, info.pMasterSkillDesc,
        localization->str(LSTR_GRAND_1), maxLineWidth + 3, maxLineWidth + 10, info.pGrandmasterSkillDesc
    );

    Recti popup(90 + GameUI_PopupOffset().x, y, LEGACY_VIEWPORT.w, std::max(68 + assets->pFontSmallnum->CalcTextHeight(str, 328, 0), 150));
    int width = popup.w - 12;
    int height = popup.h - 12;
    GUIFont *comic = assets->pFontComic.get();
    PopupBox box;
    box.addTitle(assets->pFontArrus.get(), {120, 12}, width - 120, colorTable.PaleCanary, info.name);
    box.addText(assets->pFontSmallnum.get(), {120, 44}, width - 120, colorTable.White, std::move(str));
    box.addTitle(comic, {12, 75}, 96, colorTable.White, localization->skillName(skill));
    box.addTitle(comic, {12, height - comic->GetHeight() - 16}, 96, colorTable.White,
                 fmt::format("{}\n{}", localization->str(LSTR_SP_COST), pSpellDatas[spell].mana_per_skill[mastery]));
    box.show(popup);
}

//----- (00410B28) --------------------------------------------------------
void DrawSpellDescriptionPopup(SpellId spell_id) {
    Pointi pt = mouse->position();
    Pointi offset = GameUI_PopupOffset();
    int y = pt.y <= 250 + offset.y ? pt.y + 30 : 30 + offset.y;

    Skill skill = skillForMagicSchool(pParty->activeCharacter().lastOpenedSpellbookPage);
    Mastery skill_mastery = pParty->activeCharacter().getSkillValue(skill).mastery();
    if (skill_mastery == Mastery::MASTERY_NONE) {
        if (engine->config->debug.AllMagic.value()) {
            skill_mastery = Mastery::MASTERY_GRANDMASTER;
        } else {
            assert(false && "Character doesnt have this magic skill!");
        }
    }

    showSpellPopup(spell_id, y, skill, skill_mastery);
}

/**
 * @offset 0x41D73D
 */
static void drawBuffPopupWindow() {
    int stringCount;

    static constexpr IndexedArray<Color, PARTY_BUFF_FIRST, PARTY_BUFF_LAST> spellTooltipColors = {
        {PARTY_BUFF_RESIST_AIR,             colorTable.Anakiwa},
        {PARTY_BUFF_RESIST_BODY,            colorTable.FlushOrange},
        {PARTY_BUFF_DAY_OF_GODS,            colorTable.PaleCanary},
        {PARTY_BUFF_DETECT_LIFE,            colorTable.Mercury},
        {PARTY_BUFF_RESIST_EARTH,           colorTable.Gray},
        {PARTY_BUFF_FEATHER_FALL,           colorTable.Anakiwa},
        {PARTY_BUFF_RESIST_FIRE,            colorTable.DarkOrange},
        {PARTY_BUFF_FLY,                    colorTable.Anakiwa},
        {PARTY_BUFF_HASTE,                  colorTable.DarkOrange},
        {PARTY_BUFF_HEROISM,                colorTable.Mercury},
        {PARTY_BUFF_IMMOLATION,             colorTable.DarkOrange},
        {PARTY_BUFF_INVISIBILITY,           colorTable.Anakiwa},
        {PARTY_BUFF_RESIST_MIND,            colorTable.PurplePink},
        {PARTY_BUFF_PROTECTION_FROM_MAGIC,  colorTable.FlushOrange},
        {PARTY_BUFF_SHIELD,                 colorTable.Anakiwa},
        {PARTY_BUFF_STONE_SKIN,             colorTable.Gray},
        {PARTY_BUFF_TORCHLIGHT,             colorTable.DarkOrange},
        {PARTY_BUFF_RESIST_WATER,           colorTable.AzureRadiance},
        {PARTY_BUFF_WATER_WALK,             colorTable.AzureRadiance},
        {PARTY_BUFF_WIZARD_EYE,             colorTable.Anakiwa}
    };

    Recti frameRect(Pointi(38, 60) + GameUI_PopupOffset(), Sizei(400, 0));

    stringCount = 0;
    for (SpellBuff &spellBuff : pParty->pPartyBuffs)
        stringCount += (spellBuff.Active()) ? 1 : 0;

    frameRect.h = assets->pFontArrus->GetHeight() + 72;
    frameRect.h += (stringCount - 1) * assets->pFontArrus->GetHeight();
    GUIFont *comic = assets->pFontComic.get();
    PopupBox box;
    box.addTitle(assets->pFontArrus.get(), {0, 12}, frameRect.w, colorTable.White, localization->str(LSTR_ACTIVE_PARTY_SPELLS));
    if (!stringCount)
        box.addTitle(comic, {0, 40}, frameRect.w, colorTable.White, localization->str(LSTR_NONE));

    stringCount = 0;
    for (PartyBuff i : pParty->pPartyBuffs.indices()) {
        if (pParty->pPartyBuffs[i].Active()) {
            Duration remaingTime = pParty->pPartyBuffs[i].GetExpireTime() - pParty->GetPlayingTime();
            int yPos = stringCount * comic->GetHeight() + 40;
            box.addText(comic, {52, yPos}, frameRect.w - 52, spellTooltipColors[i], localization->partyBuffName(i));
            box.addText(comic, {32, yPos}, frameRect.w - 32, colorTable.White, "\r020" + MakeDateTimeString(remaingTime));
            stringCount++;
            if (i == PARTY_BUFF_PROTECTION_FROM_MAGIC && engine->config->gameplay.ShowProtectionMagicPower.value()) {
                yPos = stringCount * comic->GetHeight() + 40;
                box.addText(comic, {32, yPos}, frameRect.w - 32, colorTable.White, "\r020" + localization->format(LSTR_REMAINING_POWER, pParty->pPartyBuffs[i].power));
                stringCount++;
            }
        }
    }
    box.show(Recti(frameRect.topLeft(), Sizei(frameRect.w, std::max(frameRect.h, 64))));
}

/**
 * @offset 0x4B1523
 */
void showSpellbookInfo(ItemId spellbook) {
    assert(isSpellbook(spellbook));
    SpellId spell = spellForSpellbook(spellbook);

    Pointi cursorPos = EngineIocContainer::ResolveMouse()->position();
    Pointi offset = GameUI_PopupOffset();
    int popupVertPos = 30 + offset.y;
    if (cursorPos.y <= 320 + offset.y)
        popupVertPos = cursorPos.y + 30;

    showSpellPopup(spell, popupVertPos, skillForSpell(spell), MASTERY_NOVICE);
}

//----- new function
void ShowPopupShopSkills() {
    GUIWindow_HouseDialogue *dialogue = window_SpeakInHouse->dialogue();
    if (!dialogue || dialogue->pNumPresenceButton == 0)
        return;

    for (Button *button : dialogue->options().buttons()) {
        if (!button->isVisible() || !button->hitRect().contains(mouse->position()))
            continue;
        DialogueId topic = static_cast<DialogueId>(button->param());
        if (IsSkillLearningDialogue(topic)) {
            Skill skill_id = GetLearningDialogueSkill(topic);
            if (skillMaxMasteryPerClass[pParty->activeCharacter().classType][skill_id] != MASTERY_NONE &&
                !pParty->activeCharacter().pActiveSkills[skill_id]) {
                // is this skill visible
                std::string pSkillDescText = CharacterUI_GetSkillDescText(pParty->activeCharacterIndex(), skill_id);
                CharacterUI_DrawTooltip(localization->skillName(skill_id), pSkillDescText);
                return;
            }
        }
    }
}

//----- (0041D3B7) --------------------------------------------------------
void GameUI_CharacterQuickRecord_Draw(Recti window, int characterIndex) {
    Character *player = &pParty->pCharacters[characterIndex];

    int numActivePlayerBuffs = 0;
    for (const SpellBuff &buff : player->pCharacterBuffs)
        if (buff.Active())
            ++numActivePlayerBuffs;

    window.h = ((assets->pFontArrus->GetHeight() + 162) + ((numActivePlayerBuffs - 1) * assets->pFontArrus->GetHeight()));

    std::shared_ptr<GraphicsImage> face;
    if (player->IsEradicated()) {
        face = game_ui_player_face_eradicated;
    } else if (player->IsDead()) {
        face = game_ui_player_face_dead;
    } else {
        int faceTextureIndex = 1;
        if (player->portrait == PORTRAIT_TALK) {
            faceTextureIndex = player->talkAnimation.currentFrameIndex();
        } else {
            faceTextureIndex = pPortraitFrameTable->animationFrameIndex(pPortraitFrameTable->animationId(player->portrait),
                                                                        animTimer->time());
        }
        player->portraitImageIndex = faceTextureIndex - 1;
        face = game_ui_player_faces[characterIndex][faceTextureIndex - 1];
    }

    GUIFont *arrus = assets->pFontArrus.get();
    GUIFont *comic = assets->pFontComic.get();
    PopupBox box;
    box.addPicture(face, {24, 24});

    // TODO(captainurist): do a 2nd rewrite here
    auto str =
        fmt::format("{::}{}\f00000\n", ui_character_header_text_color.tag(), NameAndTitle(player->name, player->classType))
        + fmt::format("{} : {::}{}\f00000 / {}\n",
                      localization->str(LSTR_HIT_POINTS),
                      UI_GetHealthManaAndOtherQualitiesStringColor(player->health, player->GetMaxHealth()).tag(),
                      player->health, player->GetMaxHealth())
        + fmt::format("{} : {::}{}\f00000 / {}\n",
                      localization->str(LSTR_SPELL_POINTS),
                      UI_GetHealthManaAndOtherQualitiesStringColor(player->mana, player->GetMaxMana()).tag(),
                      player->mana, player->GetMaxMana())
        + fmt::format("{}: {::}{}\f00000\n",
                     localization->str(LSTR_CONDITION),
                     GetConditionDrawColor(player->GetMajorConditionIdx()).tag(),
                     localization->characterConditionName(player->GetMajorConditionIdx()));

    std::string spellName;
    if (player->uQuickSpell != SPELL_NONE) {
        spellName = pSpellStats->pInfos[player->uQuickSpell].pShortName;
    } else {
        spellName = localization->str(LSTR_NONE);
    }

    str += fmt::format("{}: {}", localization->str(LSTR_QUICK_SPELL), spellName);

    box.addText(arrus, {120, 22}, window.w - 120, colorTable.White, str);

    int buffCount = 0;
    for (CharacterBuff i : player->pCharacterBuffs.indices()) {
        SpellBuff *buff = &player->pCharacterBuffs[i];
        if (buff->Active()) {
            int y = buffCount++ * comic->GetHeight() + 134;
            box.addText(comic, {52, y}, window.w - 52, ui_game_character_record_playerbuff_colors[i], localization->characterBuffName(i));
            box.addText(comic, {32, y}, window.w - 32, colorTable.White, "\r020" + MakeDateTimeString(buff->GetExpireTime() - pParty->GetPlayingTime()));
        }
    }

    auto active_spells = localization->format(
        LSTR_ACTIVE_SPELLS_S,
        buffCount == 0 ? localization->str(LSTR_NONE) : "");
    box.addText(arrus, {14, 114}, window.w - 14, colorTable.White, active_spells);
    box.show(Recti(window.topLeft(), Sizei(window.w, std::max(window.h, 64))));
}

void GameUI_DrawNPCPopup(int _this) {  // PopupWindowForBenefitAndJoinText
    if (!isHirelingsBlockedOnMap(engine->_currentLoadedMapId)) {
        FlatHirelings buf;
        buf.Prepare();

        if (_this + pParty->hirelingScrollPosition < buf.Size()) {
            NPCData *pNPC = getNPCData(-1 - pParty->hirelingScrollPosition - _this);
            std::string pText;

            if (pNPC) {
                // TODO(captainurist): we need a saner check for baby dragon, comparing pointers here is questionable.
                if (pNPC == &pNPCStats->pNPCData[57]) {
                    pText = pNPCTopics[512].pText; // Baby dragon text.
                } else if (pNPC->profession != NPC_PROFESSION_NONE) {
                    pText = pNPCStats->pProfessions[pNPC->profession].pBenefits;
                    if (pText.empty())
                        pText = pNPCStats->pProfessions[pNPC->profession].pJoinText;
                }

                GUIFont *arrus = assets->pFontArrus.get();
                int textWidth = 276;
                int height = std::max(arrus->CalcTextHeight(pText, textWidth, 0) + 2 * arrus->GetHeight() + 24, 130);
                PopupBox box;
                box.addPicture(assets->getIcon(fmt::format("NPC{:03}", pNPC->portraitId)), {22, 36});
                box.addTitle(arrus, {0, 12}, 400, colorTable.PaleCanary, NameAndTitle(pNPC));
                box.addText(arrus, {100, 36}, textWidth, colorTable.White, BuildDialogueString(pText, 0, pNPC));
                box.show(Recti(Pointi(38, 60) + GameUI_PopupOffset(), Sizei(400, height)));
            }
        }
    }
}

//----- (00416D62) --------------------------------------------------------
void UI_OnMouseRightClick(Pointi mousePos) {
    unsigned int pX = mousePos.x;
    unsigned int pY = mousePos.y;

    switch (current_screen_type) {
        case SCREEN_CASTING: {
            Inventory_ItemPopupAndAlchemy();
            break;
        }
        case SCREEN_CHEST: {
            if (!pParty->activeCharacter().CanAct()) {
                Recti popup_window = popupBesideMouse({384, 180});
                showMessageBox(popup_window, localization->format(
                    LSTR_S_IS_IN_NO_CONDITION_TO_S,
                    pParty->activeCharacter().name,
                    localization->str(LSTR_IDENTIFY_ITEMS)));
            } else {
                // this could be put into a chest function

                Pointi cell = mapToInventoryGrid(pGUIWindow_CurrentChest->inventoryGrid().mousePoint(), Pointi(0, 0));
                InventoryEntry entry = vChests[pGUIWindow_CurrentChest->chestId()].inventory.entry(cell);
                if (entry)
                    GameUI_DrawItemInfo(entry.get());
            }
            break;
        }

        case SCREEN_GAME: {
            if (GetCurrentMenuID() > MENU_MAIN) break;

            Pointi legacy = GameUI_LegacyPoint(Pointi(pX, pY));
            if ((signed int)pY > pViewport.y + pViewport.h - 1) {
                int characterIndex = legacy.x / 118;
                if (legacy.x >= 0 && characterIndex < 4) // portaits zone
                    GameUI_CharacterQuickRecord_Draw(Recti(Pointi(38, 60) + GameUI_PopupOffset(), Sizei(400, 200)), characterIndex);
            } else if ((int)pX > pViewport.x + pViewport.w - 1) {
                if (legacy.x < 0)
                    break;
                pX = legacy.x;
                pY = legacy.y;
                if (pY >= 130) {
                    if (pX >= 476 && pX <= 636 && pY >= 240 && pY <= 300) {  // buff_tooltip zone
                        drawBuffPopupWindow();
                    } else if ((int)pX < 485 || (int)pX > 548 ||
                               (int)pY < 156 || (int)pY > 229) {  // NPC zone
                        if (!((signed int)pX < 566 || (signed int)pX > 629 ||
                              (signed int)pY < 156 || (signed int)pY > 229)) {
                            GameUI_DrawNPCPopup(1);  // NPC 2
                        }
                    } else {
                        GameUI_DrawNPCPopup(0);  // NPC 1
                    }
                } else {  // minimap zone
                    Recti popupRect(Pointi(130, 140) + GameUI_PopupOffset(), Sizei(256, 64));
                    showMessageBox(popupRect, GameUI_GetMinimapHintText());
                }
            } else {  // game zone
                // if ( render->pRenderD3D )

                Pid pointedObject = engine->PickMouseForInfo().pid;
                /*else
                pointedObject = render->pActiveZBuffer[pX + pSRZBufferLineOffsets[pY]];*/
                if (pointedObject.type() == OBJECT_Actor) {
                    render->BeginScene2D();
                    showMonsterPopup(pointedObject.id());
                }
                if (pointedObject.type() == OBJECT_Sprite && !(pObjectTable->pObjects[pSpriteObjects[pointedObject.id()].uObjectDescID].uFlags & OBJECT_DESC_UNPICKABLE))
                    GameUI_DrawItemInfo(&pSpriteObjects[pointedObject.id()].containing_item);
            }
            break;
        }
        case SCREEN_BOOKS: {
            Pointi legacy = GameUI_LegacyPoint(mousePos); // The map book's hint works in vanilla coordinates.
            if (pGUIWindow_CurrentMenu->eWindowType != WINDOW_MAPS_BOOK || !LEGACY_VIEWPORT.contains(legacy))
                break;

            auto hint = GetMapBookHintText(legacy.x, legacy.y);
            if (!hint.empty()) {
                Recti popupRect(pX + 5, pY + 5, assets->pFontArrus->GetLineWidth(hint) + 32, 64);
                showMessageBox(popupRect, hint);
            }
            break;
        }
        case SCREEN_CHARACTERS:
        case SCREEN_SHOP_INVENTORY:
        case SCREEN_CHEST_INVENTORY: {
            Pointi legacy = GameUI_LegacyPoint(Pointi(pX, pY));
            if (legacy.x < 0)
                break;
            pX = legacy.x;
            pY = legacy.y;
            if ((signed int)pX > 467 && current_screen_type != SCREEN_SHOP_INVENTORY) {
                Inventory_ItemPopupAndAlchemy();
            } else if ((signed int)pY >= 345) {
                break;
            } else if (current_character_screen_window ==
                     WINDOW_CHARACTER_STATS) {  // 2DEvent -
                                                    // CharacerScreenStats
                CharacterUI_StatsTab_ShowHint();
            } else if (current_character_screen_window ==
                     WINDOW_CHARACTER_SKILLS) {  // 2DEvent -
                                                     // CharacerScreenSkills
                CharacterUI_SkillsTab_ShowHint();
            } else if (
                current_character_screen_window ==
                WINDOW_CHARACTER_INVENTORY) {  // 2DEvent -
                                                   // CharacerScreenInventory
                Inventory_ItemPopupAndAlchemy();
            }
            break;
        }
        case SCREEN_SPELL_BOOK: {
            auto *book = dynamic_cast<GUIWindow_Spellbook *>(pGUIWindow_CurrentMenu.get());
            SpellId spell = book && pParty->hasActiveCharacter() ? book->hoveredSpell() : SPELL_NONE;
            if (spell != SPELL_NONE)
                DrawSpellDescriptionPopup(spell);
            break;
        }
        case SCREEN_HOUSE: {
            window_SpeakInHouse->showItemPopup();
            ShowPopupShopSkills();
            break;
        }
        case SCREEN_PARTY_CREATION: {
            std::string sHint;
            std::string pStr;
            for (Button *pButton : pGUIWindow_CurrentMenu->widgetButtons()) {
                if (pButton->isVisible() && pButton->hitRect().contains(Pointi(pX, pY))) {
                    switch (pButton->message()) {
                        case UIMSG_0:  // stats info
                            sHint = localization->attributeDescription(static_cast<Attribute>(pButton->param() % 7));
                            pStr = localization->attributeName(static_cast<Attribute>(pButton->param() % 7));
                            break;
                        case UIMSG_PlayerCreationClickPlus:  // Plus button info
                            pStr = localization->str(LSTR_ADD);
                            sHint = localization->str(LSTR_ADDS_A_POINT_FROM_THE_HIGHLIGHTED_SKILL);
                            break;
                        case UIMSG_PlayerCreationClickMinus:  // Minus button
                                                              // info
                            pStr = localization->str(LSTR_SUBTRACT);
                            sHint = localization->str(LSTR_SUBTRACTS_A_POINT_FROM_THE_HIGHLIGHTED);
                            break;
                        case UIMSG_PlayerCreationSelectActiveSkill:  // Available
                                                                     // skill
                                                                     // button
                                                                     // info
                            pStr = localization->skillName(
                                pParty->pCharacters
                                        [uPlayerCreationUI_SelectedCharacter]
                                    .GetSkillIdxByOrder(pButton->param() +
                                                        4));
                            sHint = localization->skillDescription(
                                pParty->pCharacters
                                        [uPlayerCreationUI_SelectedCharacter]
                                    .GetSkillIdxByOrder(pButton->param() +
                                                        4));
                            break;
                        case UIMSG_PlayerCreationSelectClass:  // Available
                                                               // Class Info
                            sHint = localization->classDescription(static_cast<Class>(pButton->param()));
                            pStr = localization->expand(localization->className(static_cast<Class>(pButton->param())));
                            break;
                        case UIMSG_PlayerCreationClickOK:  // OK Info
                            sHint = localization->str(
                                LSTR_CLICK_HERE_TO_ACCEPT_THIS_PARTY_AND);
                            pStr = localization->str(LSTR_OK_BUTTON);
                            break;
                        case UIMSG_PlayerCreationClickReset:  // Clear info
                            sHint = localization->str(
                                LSTR_CLEARS_ALL_PARTY_STATS_AND_SKILLS);
                            pStr = localization->str(LSTR_CLEAR_BUTTON);
                            break;
                        case UIMSG_PlayerCreation_SelectAttribute:  // Character
                                                                    // info
                            pStr = pParty->pCharacters[pButton->param()].name;
                            sHint = localization->classDescription(
                                pParty->pCharacters[pButton->param()].classType);
                            break;
                        default:
                            break;
                    }
                    if (pButton->message() > UIMSG_44 &&
                        pButton->message() <=
                            UIMSG_PlayerCreationRemoveDownSkill) {  // Sellected
                                                                    // skills info
                        pY = 0;
                        if (pParty->pCharacters[pButton->param()].GetSkillIdxByOrder(pButton->message() - UIMSG_48) != SKILL_INVALID) {
                            sHint = CharacterUI_GetSkillDescText(
                                pButton->param(),
                                pParty->pCharacters[pButton->param()]
                                    .GetSkillIdxByOrder(pButton->message() -
                                                        UIMSG_48));

                            pStr = localization->skillName(
                                pParty->pCharacters[pButton->param()]
                                    .GetSkillIdxByOrder(pButton->message() -
                                                        UIMSG_48));
                        }
                    }
                }
            }
            if (!sHint.empty()) {
                int lucidaHeight = assets->pFontLucida->GetHeight();
                int height = assets->pFontSmallnum->CalcTextHeight(sHint, 384, 24) + 2 * lucidaHeight + 24;
                PopupBox box;
                box.addTitle(assets->pFontCreate.get(), {12, 12}, 360, colorTable.White, fmt::format("{::}{}\f00000", colorTable.PaleCanary.tag(), pStr));
                box.addText(assets->pFontSmallnum.get(), {13, 12 + lucidaHeight}, 359, colorTable.White, sHint);
                box.show(Recti(GameUI_PopupOffset() + Pointi(128, 40), Sizei(384, std::max(64, height))));
            }
            break;
        }
        default:
            break;
    }
}

//----- (00416196) --------------------------------------------------------
void Inventory_ItemPopupAndAlchemy() {
    if (rightClickItemActionPerformed)
        return; // Forbid doing anything until the right click has been released.

    InventoryEntry entry;

    static const std::array<int, 6> ringsX = {0x1EA, 0x21A, 0x248, 0x1EA, 0x21A, 0x248};
    static const std::array<int, 6> ringsY = {0x0CA, 0x0CA, 0x0CA, 0x0FA, 0x0FA, 0x0FA};

    Pointi mousePos = GameUI_LegacyPoint(mouse->position()); // The code below works in vanilla coordinates.
    int pX = mousePos.x;
    int pY = mousePos.y;

    Pointi gridPos = mapToInventoryGrid(mousePos, Pointi(14, 17));

    if (pX <= 13 || pX >= 462) {   // items on the player ragdoll
        static const int glovex = 586;
        static const int glovey = 88;

        static const int amuletx = 493;
        static const int amulety = 91;

        static const int slotSize = 32;

        if (!ringscreenactive()) { // rings not displayed
            int item_pid = equipmentHitMap.query({pX, pY}, -1);
            entry = pParty->activeCharacter().inventory.entry(item_pid);
        } else {  // rings displayed
            ItemSlot pos = ITEM_SLOT_INVALID;
            Pointi legacyMouse = GameUI_LegacyPoint(mouse->position());

            if (legacyMouse.x < 490 || legacyMouse.x > 618)
                return;

            if (legacyMouse.y < 88 || legacyMouse.y > 282)
                return;

            if (legacyMouse.x >= amuletx && legacyMouse.x <= (amuletx + slotSize) &&
                legacyMouse.y >= amulety && legacyMouse.y <= (amulety + 2 * slotSize)) {
                pos = ITEM_SLOT_AMULET;
            }

            if (legacyMouse.x >= glovex && legacyMouse.x <= (glovex + slotSize) &&
                legacyMouse.y >= glovey && legacyMouse.y <= (glovey + 2 * slotSize)) {
                pos = ITEM_SLOT_GAUNTLETS;
            }

            for (int i = 0; i < 6; ++i) {
                if (legacyMouse.x >= ringsX[i] && legacyMouse.x <= (ringsX[i] + slotSize) &&
                    legacyMouse.y >= ringsY[i] && legacyMouse.y <= (ringsY[i] + slotSize)) {
                    pos = ringSlot(i);
                }
            }

            if (pos != ITEM_SLOT_INVALID)
                entry = pParty->activeCharacter().inventory.entry(pos);
        }
    } else {
        entry = pParty->activeCharacter().inventory.entry(gridPos);
    }

    if (!entry)  // no item
        return;

    // check character condition
    if (!pParty->activeCharacter().CanAct()) {
        std::string hint_reference = localization->format(LSTR_S_IS_IN_NO_CONDITION_TO_S, pParty->activeCharacter().name, localization->str(LSTR_IDENTIFY_ITEMS));

        Recti frameRect = popupBesideMouse({384, 180});
        showMessageBox(frameRect, hint_reference);
        return;
    }

    CombinedSkillValue alchemySkill = pParty->activeCharacter().getActualSkillValue(SKILL_ALCHEMY);

    if (pParty->pPickedItem.itemId == ITEM_POTION_BOTTLE) {
        GameUI_DrawItemInfo(entry.get());
        return;
    }

    if (isPotion(pParty->pPickedItem.itemId) && isPotion(entry->itemId)) { // potion mixing
        ItemId potionSrc1 = entry->itemId;
        ItemId potionSrc2 = pParty->pPickedItem.itemId;

        ItemId potionID;
        if (pParty->pPickedItem.itemId == ITEM_POTION_CATALYST || entry->itemId == ITEM_POTION_CATALYST) {
            potionID = ITEM_POTION_CATALYST;
        } else {
            potionID = pItemTable->potionCombination[potionSrc2][potionSrc1];
        }

        if (potionID == ITEM_NULL) {
            // Combining same potions
            GameUI_DrawItemInfo(entry.get());
            return;
        }

        int damage_level = 0;
        if (!isPotion(potionID)) {
            // In this case potionID represent damage level
            damage_level = std::to_underlying(potionID);
        } else {
            // potionID >= ITEM_POTION_CURE_WOUNDS && potionID <= ITEM_POTION_CURE_WEAKNESS does not require skill
            if (potionID >= ITEM_POTION_CURE_DISEASE &&
                    potionID <= ITEM_POTION_AWAKEN &&
                    alchemySkill.mastery() == MASTERY_NONE) {
                damage_level = 1;
            }
            if (potionID >= ITEM_POTION_HASTE &&
                    potionID <= ITEM_POTION_CURE_INSANITY &&
                    alchemySkill.mastery() <= MASTERY_NOVICE) {
                damage_level = 2;
            }
            if (potionID >= ITEM_POTION_MIGHT_BOOST &&
                    potionID <= ITEM_POTION_BODY_RESISTANCE &&
                    alchemySkill.mastery() <= MASTERY_EXPERT) {
                damage_level = 3;
            }
            if (potionID >= ITEM_POTION_STONE_TO_FLESH && alchemySkill.mastery() <= MASTERY_MASTER)
                damage_level = 4;
        }

        if (damage_level > 0) {
            pParty->activeCharacter().inventory.take(entry);

            if (damage_level == 1) {
                pParty->activeCharacter().receiveDamage(grng->random(11) + 10, DAMAGE_FIRE);
            } else if (damage_level == 2) {
                pParty->activeCharacter().receiveDamage(grng->random(71) + 30, DAMAGE_FIRE);
                pParty->activeCharacter().ItemsPotionDmgBreak(1);  // break 1
            } else if (damage_level == 3) {
                pParty->activeCharacter().receiveDamage(grng->random(201) + 50, DAMAGE_FIRE);
                pParty->activeCharacter().ItemsPotionDmgBreak(5);  // break 5
            } else if (damage_level >= 4) {
                pParty->activeCharacter().SetCondition(CONDITION_ERADICATED, 0);
                pParty->activeCharacter().ItemsPotionDmgBreak(0);  // break everything
            }

            pAudioPlayer->playUISound(SOUND_fireBall);
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 0, 0);

            Vec3f pos = pParty->pos + Vec3f(0, 0, pParty->eyeLevel) + Vec3f::fromPolar(64, pParty->_viewYaw, pParty->_viewPitch);
            SpriteObject::dropItemAt(SPRITE_SPELL_FIRE_FIREBALL_IMPACT, pos, 0);
            if (pParty->activeCharacter().CanAct())
                pParty->activeCharacter().playReaction(SPEECH_POTION_EXPLODE);
            engine->_statusBar->setEvent(LSTR_OOOPS);
            pParty->takeHoldingItem();
            rightClickItemActionPerformed = true;
            return;
        } else {  // if ( damage_level == 0 )
            if (entry->itemId == ITEM_POTION_CATALYST && pParty->pPickedItem.itemId == ITEM_POTION_CATALYST) {
                // Both potions are catalyst: power is maximum of two
                entry->potionPower = std::max(entry->potionPower, pParty->pPickedItem.potionPower);
            } else if (entry->itemId == ITEM_POTION_CATALYST || pParty->pPickedItem.itemId == ITEM_POTION_CATALYST) {
                // One of the potion is catalyst: power of potion is replaced by power of catalyst
                if (entry->itemId == ITEM_POTION_CATALYST) {
                    entry->itemId = pParty->pPickedItem.itemId;
                } else {
                    entry->potionPower = pParty->pPickedItem.potionPower;
                }
            } else {
                entry->itemId = potionID;
                entry->potionPower = (pParty->pPickedItem.potionPower + entry->potionPower) / 2;
                // Can be zero even for valid potion combination when resulting potion is of lower grade than it's components
                // Example: "Cure Paralysis(white) + Cure Wounds(red) = Cure Wounds(red)"
                if (pItemTable->potionNotes[potionSrc1][potionSrc2] != 0)
                    pParty->activeCharacter().giveAutonote(pItemTable->potionNotes[potionSrc1][potionSrc2]);
            }
            if (!(pItemTable->items[entry->itemId].identifyAndRepairDifficulty))
                entry->flags |= ITEM_IDENTIFIED;
            pParty->activeCharacter().playReaction(SPEECH_POTION_SUCCESS);
            pParty->takeHoldingItem();
            rightClickItemActionPerformed = true;
            InventoryEntry bottle = pParty->activeCharacter().inventory.tryAdd(Item(ITEM_POTION_BOTTLE));
            if (bottle) {
                bottle->flags = ITEM_IDENTIFIED;
            } else {
                // Can't fit bottle in inventory - place it in hand
                Item bottle;
                bottle.itemId = ITEM_POTION_BOTTLE;
                bottle.flags = ITEM_IDENTIFIED;
                pParty->setHoldingItem(bottle);
            }
            return;
        }
    }

    if (pParty->pPickedItem.itemId == ITEM_POTION_RECHARGE_ITEM) {
        if (entry->isWand()) { // can recharge only wands
            int maxChargesDecreasePercent = 70 - pParty->pPickedItem.potionPower;
            if (maxChargesDecreasePercent < 0)
                maxChargesDecreasePercent = 0;

            float invMaxChargesDecrease = (100 - maxChargesDecreasePercent) * 0.01;
            int newCharges = entry->maxCharges * invMaxChargesDecrease;

            // Disallow if wand will lose charges
            if (newCharges <= entry->numCharges) {
                engine->_statusBar->setEvent(LSTR_WAND_ALREADY_CHARGED);
                pAudioPlayer->playUISound(SOUND_spellfail0201);
            } else {
                entry->maxCharges = entry->numCharges = newCharges;
                // Effect and sound was not present previously
                entry->flags |= ITEM_AURA_EFFECT_GREEN;
                ItemEnchantmentTimer = Duration::fromRealtimeSeconds(2);
                pAudioPlayer->playSpellSound(SPELL_WATER_RECHARGE_ITEM, false, SOUND_MODE_UI);
            }

            pParty->takeHoldingItem();
            rightClickItemActionPerformed = true;
            return;
        }
        GameUI_DrawItemInfo(entry.get());
        return;
    }

    if (pParty->pPickedItem.itemId == ITEM_POTION_HARDEN_ITEM) {
        if (entry->IsBroken() || isArtifact(entry->itemId)) {
            // Sound error and stop right click item actions until button is released
            pAudioPlayer->playUISound(SOUND_error);
            rightClickItemActionPerformed = true;
            return;
        }
        if (entry->isWeapon() || entry->isPassiveEquipment() || entry->isWand()) {
            entry->flags |= ITEM_AURA_EFFECT_RED | ITEM_HARDENED;

            // Sound was missing previously
            pAudioPlayer->playSpellSound(SPELL_WATER_ENCHANT_ITEM, false, SOUND_MODE_UI);

            ItemEnchantmentTimer = Duration::fromRealtimeSeconds(2);
            pParty->takeHoldingItem();
            rightClickItemActionPerformed = true;
            return;
        }
        GameUI_DrawItemInfo(entry.get());
        return;
    }

    if (isEnchantingPotion(pParty->pPickedItem.itemId)) {
        if (entry->IsBroken() || isArtifact(entry->itemId) || entry->isPassiveEquipment() || entry->isWand() || isAncientWeapon(entry->itemId)) {
            // Sound error and stop right click item actions until button is released
            pAudioPlayer->playUISound(SOUND_error);
            rightClickItemActionPerformed = true;
            return;
        }
        if (entry->isWeapon()) {
            if (entry->specialEnchantment != ITEM_ENCHANTMENT_NULL || entry->standardEnchantment) {
                // Sound error and stop right click item actions until button is released
                pAudioPlayer->playUISound(SOUND_error);
                rightClickItemActionPerformed = true;
                return;
            }

            Duration effectTime = Duration::fromMinutes(30 * pParty->pPickedItem.potionPower);
            entry->UpdateTempBonus(pParty->GetPlayingTime());
            entry->specialEnchantment = potionEnchantment(pParty->pPickedItem.itemId);
            entry->enchantmentExpirationTime = pParty->GetPlayingTime() + effectTime;
            // Sound was missing previously
            entry->flags |= ITEM_TEMP_BONUS | ITEM_AURA_EFFECT_RED;
            pAudioPlayer->playSpellSound(SPELL_WATER_ENCHANT_ITEM, false, SOUND_MODE_UI);

            ItemEnchantmentTimer = Duration::fromRealtimeSeconds(2);
            pParty->takeHoldingItem();
            rightClickItemActionPerformed = true;
            return;
        }
        GameUI_DrawItemInfo(entry.get());
        return;
    }

    if (isReagent(pParty->pPickedItem.itemId) && entry->itemId == ITEM_POTION_BOTTLE) {
        entry->potionPower = alchemySkill.level() + pParty->pPickedItem.GetReagentPower();
        switch (pParty->pPickedItem.itemId) {
            case ITEM_REAGENT_WIDOWSWEEP_BERRIES:
            case ITEM_REAGENT_CRUSHED_ROSE_PETALS:
            case ITEM_REAGENT_VIAL_OF_TROLL_BLOOD:
            case ITEM_REAGENT_RUBY:
            case ITEM_REAGENT_DRAGONS_EYE:
                entry->itemId = ITEM_POTION_CURE_WOUNDS;
                break;

            case ITEM_REAGENT_PHIRNA_ROOT:
            case ITEM_REAGENT_METEORITE_FRAGMENT:
            case ITEM_REAGENT_HARPY_FEATHER:
            case ITEM_REAGENT_MOONSTONE:
            case ITEM_REAGENT_ELVISH_TOADSTOOL:
                entry->itemId = ITEM_POTION_MAGIC;
                break;

            case ITEM_REAGENT_POPPYSNAPS:
            case ITEM_REAGENT_FAE_DUST:
            case ITEM_REAGENT_SULFUR:
            case ITEM_REAGENT_GARNET:
            case ITEM_REAGENT_VIAL_OF_DEVIL_ICHOR:
                entry->itemId = ITEM_POTION_CURE_WEAKNESS;
                break;

            case ITEM_REAGENT_MUSHROOM:
            case ITEM_REAGENT_OBSIDIAN:
            case ITEM_REAGENT_VIAL_OF_OOZE_ENDOPLASM:
            case ITEM_REAGENT_MERCURY:
            case ITEM_REAGENT_PHILOSOPHERS_STONE:
                entry->itemId = ITEM_POTION_CATALYST;
                break;
            default:
                break;
        }

        pParty->activeCharacter().playReaction(SPEECH_POTION_SUCCESS);
        pParty->takeHoldingItem();
        rightClickItemActionPerformed = true;
        return;
    }

    GameUI_DrawItemInfo(entry.get());
}

//----- (0045828B) --------------------------------------------------------
Color GetSpellColor(SpellId spellId) {
    if (spellId == SPELL_NONE)
        return colorTable.White;

    switch (magicSchoolForSpell(spellId)) {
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

//----- (004B46F8) --------------------------------------------------------
uint64_t GetExperienceRequiredForLevel(int level) {
    int effectiveLevel = 0;
    for (int i = 0; i < level; ++i)
        effectiveLevel += i + 1;
    return 1000ULL * effectiveLevel;
}
