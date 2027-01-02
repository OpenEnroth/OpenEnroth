#include "ItemPopup.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Item.h"
#include "Engine/Objects/ItemEnums.h"
#include "Engine/Party.h"
#include "Engine/Tables/ItemTable.h"

#include "GUI/GUIFont.h"
#include "GUI/Toolkit/ImageWidget.h"

#include "Library/Color/ColorTable.h"

#include "MessagePopup.h"

static constexpr int WIDTH = 384;
static constexpr int PICTURE_CELL = 88; // Smallest width and height of the cell that the picture is centered in.

/**
 * @param label                         What the numbers are, like "Attack".
 * @param item                          A weapon.
 * @return                              Its attack bonus and damage.
 */
static std::string weaponText(LstrId label, const Item &item) {
    std::string result = fmt::format("{}: +{}   {}: {}d{}", localization->str(label), item.GetDamageMod(),
                                     localization->str(LSTR_DAMAGE), item.GetDamageDice(), item.GetDamageRoll());
    if (item.GetDamageMod())
        result += fmt::format("+{}", item.GetDamageMod());
    return result;
}

/**
 * @param item                          Item to describe.
 * @return                              What it does as a weapon or as armor, or empty.
 */
static std::string combatText(const Item &item) {
    switch (item.type()) {
    case ITEM_TYPE_SINGLE_HANDED:
    case ITEM_TYPE_TWO_HANDED:
        return weaponText(LSTR_ATTACK, item);
    case ITEM_TYPE_BOW:
        return weaponText(LSTR_SHOOT, item);
    case ITEM_TYPE_ARMOUR:
    case ITEM_TYPE_SHIELD:
    case ITEM_TYPE_HELMET:
    case ITEM_TYPE_BELT:
    case ITEM_TYPE_CLOAK:
    case ITEM_TYPE_GAUNTLETS:
    case ITEM_TYPE_BOOTS:
    case ITEM_TYPE_RING:
    case ITEM_TYPE_AMULET:
        if (item.GetDamageDice())
            return fmt::format("{}: +{}", localization->str(LSTR_ARMOR), item.GetDamageDice() + item.GetDamageMod());
        return {};
    default:
        return {};
    }
}

/**
 * @param item                          Item to describe.
 * @return                              Its power, enchantment or charges, or empty.
 */
static std::string magicText(const Item &item) {
    if (item.isGold())
        return {};
    if (item.isPotion())
        return item.potionPower ? fmt::format("{}: {}", localization->str(LSTR_POWER), item.potionPower) : std::string();
    if (item.isReagent())
        return fmt::format("{}: {}", localization->str(LSTR_POWER), item.GetReagentPower());
    if (item.standardEnchantment) {
        return fmt::format("{}: {} +{}", localization->str(LSTR_SPECIAL),
                           pItemTable->standardEnchantments[*item.standardEnchantment].attributeName, item.standardEnchantmentStrength);
    }
    if (item.specialEnchantment != ITEM_ENCHANTMENT_NULL)
        return fmt::format("{}: {}", localization->str(LSTR_SPECIAL), pItemTable->specialEnchantments[item.specialEnchantment].description);
    if (item.isWand())
        return fmt::sprintf(localization->str(LSTR_FMT_S_U_OUT_OF_U), localization->str(LSTR_CHARGES), item.numCharges, item.maxCharges); // NOLINT: this is not ::sprintf.
    return {};
}

/**
 * @param duration                      Time that an enchantment has left.
 * @return                              The time from its largest unit that isn't zero down to minutes.
 */
static std::string enchantmentTimeText(Duration duration) {
    LongCivilDuration d = duration.toLongCivilDuration();

    // TODO(captainurist): check how other durations are formatted, this is not the only place that creates a
    //                     CivilDuration. Unify the code?
    std::string result = "Duration:";
    bool isStarted = false;
    for (auto [value, unit] : {std::pair(d.years, "yr"), std::pair(d.months, "mo"), std::pair(d.days, "dy"),
                               std::pair(d.hours, "hr"), std::pair(d.minutes, "mn")}) {
        isStarted |= value != 0;
        if (isStarted)
            result += fmt::format(" {}:{}", value, unit);
    }
    return result;
}

//----- (0041D895) --------------------------------------------------------
ItemPopup::ItemPopup(const Item &item) : Popup(POPUP_BESIDE_MOUSE) {
    setFixedWidth(WIDTH);
    grid()->setColumnMinimumWidth(0, PICTURE_CELL);
    grid()->setColumnStretch(1, 1);
    grid()->setRowSpacing(3);

    GUIFont *arrus = assets->pFontArrus.get();
    addChild(makeTitle(arrus, colorTable.PaleCanary, item.GetDisplayName()), 0, 0, 1, 2);
    if (item.IsBroken() || !item.IsIdentified()) {
        grid()->setRowMinimumHeight(1, PICTURE_CELL);
        addChild(makeTitle(arrus, colorTable.TorchRed, localization->str(item.IsBroken() ? LSTR_BROKEN_ITEM : LSTR_NOT_IDENTIFIED)), 1, 1);
    } else {
        addDetails(item);
    }

    ImageWidget *picture = make<ImageWidget>(assets->getIcon(item.GetIconName()));
    if (item.IsBroken())
        picture->setTint(colorTable.Red);
    addChild(picture, 1, 0, grid()->rowCount() - 1, 1);
    setAlignment(picture, CELL_CENTER, CELL_CENTER);
}

ItemPopup::~ItemPopup() = default;

void ItemPopup::addDetails(const Item &item) {
    GUIFont *comic = assets->pFontComic.get();
    int row = 1;
    auto addLine = [&](std::string text) { addChild(makeText(comic, colorTable.White, std::move(text)), row++, 1); };

    addLine(localization->format(LSTR_TYPE_S, pItemTable->items[item.itemId].unidentifiedName));
    for (std::string text : {combatText(item), magicText(item)})
        if (!text.empty())
            addLine(std::move(text));
    if (const std::string &description = pItemTable->items[item.itemId].description; !description.empty())
        addChild(makeText(assets->pFontSmallnum.get(), colorTable.White, description), row++, 1);
    grid()->setRowMinimumHeight(row, 12);
    grid()->setRowStretch(row++, 1);

    bool isEnchanted = item.specialEnchantment != ITEM_ENCHANTMENT_NULL || item.standardEnchantment;
    if ((item.flags & ITEM_TEMP_BONUS) && isEnchanted)
        addLine(enchantmentTimeText(item.enchantmentExpirationTime - pParty->GetPlayingTime()));

    int valueRow = row;
    addLine(fmt::format("{}: {}", localization->str(LSTR_VALUE), item.isGold() ? item.goldAmount : item.GetValue()));
    if (!item.isGold() && (item.flags & (ITEM_STOLEN | ITEM_HARDENED))) {
        Label *mark = makeLabel(comic, colorTable.Red, localization->str((item.flags & ITEM_STOLEN) ? LSTR_STOLEN : LSTR_HARDENED));
        addChild(mark, valueRow, 1);
        setAlignment(mark, CELL_END, CELL_FILL);
    }
}

std::optional<PopupSubject> itemSubject(Item *item) {
    if (item->itemId == ITEM_NULL)
        return std::nullopt;
    int characterId = pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : -1; // Another character inspects the item too.
    return PopupSubject{fmt::format("{} for character {}", fmt::ptr(item), characterId), [item] {
        pParty->inspectItem(item);
        return std::make_unique<ItemPopup>(*item);
    }};
}

std::optional<PopupSubject> inventoryItemSubject(Item *item) {
    if (item->itemId == ITEM_NULL || !pParty->hasActiveCharacter() || pParty->activeCharacter().CanAct())
        return itemSubject(item);
    return PopupSubject{fmt::format("{} unidentified by character {}", fmt::ptr(item), pParty->activeCharacterIndex()), [] {
        auto popup = std::make_unique<MessagePopup>(POPUP_BESIDE_MOUSE);
        popup->setText(localization->format(LSTR_S_IS_IN_NO_CONDITION_TO_S, pParty->activeCharacter().name, localization->str(LSTR_IDENTIFY_ITEMS)), WIDTH);
        return popup;
    }};
}
