#include "PaperdollWidget.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

#include "Engine/Alchemy.h"
#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Objects/ItemEnumFunctions.h"
#include "Engine/Party.h"
#include "Engine/Tables/ItemTable.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/ItemGrid.h"
#include "GUI/UI/Popups/ItemPopup.h"

#include "Io/Mouse.h"

#include "Utility/IndexedArray.h"
#include "Utility/MapAccess.h"

static void CharacterUI_DrawItem(const ArtScale &art, int x, int y, Item *item, int id, Ptr<GraphicsImage> item_texture = nullptr, HitMap<int> *hitMap = nullptr);

static std::shared_ptr<GraphicsImage> ui_character_inventory_magnification_glass;
static std::shared_ptr<GraphicsImage> ui_character_inventory_paperdoll_background;
static std::shared_ptr<GraphicsImage> ui_character_inventory_paperdoll_rings_background;
static std::array<std::shared_ptr<GraphicsImage>, 16> paperdoll_dbrds;

static std::shared_ptr<GraphicsImage> paperdoll_drhs[4];
static std::shared_ptr<GraphicsImage> paperdoll_dlhus[4];
static std::shared_ptr<GraphicsImage> paperdoll_dlhs[4];
static std::shared_ptr<GraphicsImage> paperdoll_dbods[5];
static IndexedArray<std::array<std::array<std::shared_ptr<GraphicsImage>, 3>, 17>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_armor_texture;  // 0x511294
// int paperdoll_array_51132C[165];
static std::shared_ptr<GraphicsImage> paperdoll_dlaus[5];
static std::shared_ptr<GraphicsImage> paperdoll_dlads[4];
static std::array<std::shared_ptr<GraphicsImage>, 25> paperdoll_flying_feet; // 005115E0
static IndexedArray<std::array<std::shared_ptr<GraphicsImage>, 6>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_boots_texture;   // 511638
static IndexedArray<std::array<std::shared_ptr<GraphicsImage>, 10>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_cloak_collar_texture;
static IndexedArray<std::array<std::shared_ptr<GraphicsImage>, 10>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_cloak_texture;
static IndexedArray<std::array<std::shared_ptr<GraphicsImage>, 16>, BODY_TYPE_HUMAN_MALE, BODY_TYPE_HUMAN_FEMALE> paperdoll_helm_texture;   // 511698
static IndexedArray<std::array<std::shared_ptr<GraphicsImage>, 7>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_belt_texture;   // 511718

const IndexedArray<std::array<std::array<int, 2>, 16>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_Weapon = {  // 4E4C30
    {BODY_TYPE_HUMAN_MALE, {{
        {128, 205}, {30, 144}, {88, 85}, {0, 0}, {0, 0}, {0, 0}, {17, 104}, {0, 0},
        {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {131, 201}, {38, 158}, {98, 87}, {0, 0}, {0, 0}, {0, 0}, {21, 100}, {0, 0},
        {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {131, 216}, {29, 186}, {88, 119}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
        {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {123, 216}, {35, 184}, {98, 119}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
        {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
    }}},
};

const IndexedArray<std::array<std::array<int, 2>, 7>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_Boot = {  // 4E5490
    {BODY_TYPE_HUMAN_MALE, {{
        {0x0E, 0x11D}, {0x0D, 0x11D}, {0x0C, 0x10A}, {0x0A, 0xFF}, {0x0D, 0xF9}, {0x0C, 0x10E}, {0x0D, 0x137},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0x14, 0x125}, {0x13, 0x122}, {0x15, 0x120}, {0x15, 0x114}, {0x13, 0x10A}, {0x11, 0x116}, {0x11, 0x13E},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0x1D, 0x121}, {0x1C, 0x11F}, {0x1B, 0x11B}, {0x1C, 0x117}, {0x16, 0x116}, {0x1B, 0x11B}, {0x1B, 0x137},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0x1F, 0x127}, {0x1F, 0x122}, {0x1B, 0x11B}, {0x1D, 0x117}, {0x1D, 0x116}, {0x1B, 0x11F}, {0x1D, 0x137},
    }}},
};
const std::unordered_map<ItemId, int> paperdoll_boots_indexByType = {
    {ITEM_LEATHER_BOOTS, 0},
    {ITEM_STEEL_PLATED_BOOTS, 1},
    {ITEM_RANGER_BOOTS, 2},
    {ITEM_KNIGHTS_BOOTS, 3},
    {ITEM_PALADIN_BOOTS, 4},
    {ITEM_ARTIFACT_SEVEN_LEAGUE_BOOTS, 5},
    {ITEM_ARTIFACT_HERMES_SANDALS, 6},
};
const std::unordered_map<int, ItemId> paperdoll_boots_typeByIndex = inverted(paperdoll_boots_indexByType);

const IndexedArray<std::array<std::array<int, 2>, 10>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_Cloak = {  // 4E5570
    {BODY_TYPE_HUMAN_MALE, {{
        {0x11, 0x68}, {0x0F, 0x68}, {0x14, 0x71}, {0x19, 0x6B}, {0x21, 0x6F}, {0x05, 0x68}, {0x05, 0x68}, {0x14, 0x71},
        {0x03, 0x6B}, {0x0F, 0x6F},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0x15, 0x64}, {0xB, 0x6B}, {0x0E, 0x67}, {0x15, 0x6B}, {0x1B, 0x6F}, {0x03, 0x6B}, {0, 0x6B}, {0xE, 0x67},
        {0, 0x6B}, {0x3, 0x6F},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0x10, 0x8A}, {0x9, 0x8B}, {0x18, 0x98}, {0x25, 0x91}, {0x29, 0x90}, {0x08, 0x8A}, {0x9, 0x8B}, {0x18, 0x98},
        {0x3, 0x91}, {0x3, 0x90},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0x14, 0x92}, {0x10, 0x92}, {0x15, 0x98}, {0x1F, 0x91}, {0x22, 0x90}, {0x08, 0x92}, {0x0C, 0x92}, {0x15, 0x98},
        {0x03, 0x91}, {0x03, 0x90},
    }}},
};
const std::unordered_map<ItemId, int> paperdoll_cloak_indexByType = {
    {ITEM_LEATHER_CLOAK, 0},
    {ITEM_HUNTSMANS_CLOAK, 1},
    {ITEM_RANGERS_CLOAK, 2},
    {ITEM_ELEGANT_CLOAK, 3},
    {ITEM_GLORIOUS_CLOAK, 4},
    {ITEM_RELIC_TWILIGHT, 5},
    {ITEM_ARTIFACT_CLOAK_OF_THE_SHEEP, 6},
    {ITEM_SPECIAL_SUN_CLOAK, 7},
    {ITEM_SPECIAL_MOON_CLOAK, 8},
    {ITEM_SPECIAL_VAMPIRES_CAPE, 9}
};
const std::unordered_map<int, ItemId> paperdoll_cloak_typeByIndex = inverted(paperdoll_cloak_indexByType);

const IndexedArray<std::array<std::array<int, 2>, 10>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_CloakCollar = {  // 4E56B0
    {BODY_TYPE_HUMAN_MALE, {{
        {0, 0}, {0x34, 0x64}, {0x21, 0x69}, {0x1D, 0x67}, {0x20, 0x67}, {0x21, 0x68}, {0x34, 0x64}, {0x21, 0x69},
        {0x1D, 0x67}, {0x1F, 0x67},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0, 0}, {0x35, 0x66}, {0x29, 0x68}, {0x1F, 0x68}, {0x1F, 0x6A}, {0x21, 0x6A}, {0x2B, 0x66}, {0x26, 0x68},
        {0x1F, 0x68}, {0x1F, 0x6A},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0, 0}, {0x30, 0x87}, {0x1E, 0x86}, {0x1B, 0x86}, {0x1C, 0x8A}, {0x21, 0x87}, {0x30, 0x87}, {0x1E, 0x86},
        {0x1B, 0x86}, {0x1C, 0x8A},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0, 0}, {0x38, 0x8A}, {0x24, 0x8B}, {0x1D, 0x8B}, {0x21, 0x8C}, {0x27, 0x8A}, {0x34, 0x8A}, {0x24, 0x8B},
        {0x25, 0x8B}, {0x21, 0x8C},
    }}},
};
// int dword_4E56B4;
const IndexedArray<std::array<std::array<int, 2>, 7>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_Belt = {  // 4E57F0
    {BODY_TYPE_HUMAN_MALE, {{
        {0x3A, 0xB6}, {0x37, 0xB2}, {0x34, 0xB9}, {0x3A, 0xB9}, {0x37, 0xB7}, {0x38, 0xAC}, {0x37, 0xB7},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0x3E, 0xAD}, {0x3A, 0xAC}, {0x37, 0xB0}, {0x3A, 0xB1}, {0x39, 0xB0}, {0x3C, 0xA5}, {0x39, 0xB0},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0x3B, 0xD5}, {0x37, 0xD2}, {0x31, 0xD5}, {0x39, 0xD6}, {0x37, 0xD8}, {0x37, 0xD1}, {0x37, 0xD8},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0x42, 0xD2}, {0x3F, 0xD0}, {0x3B, 0xD7}, {0x3C, 0xD5}, {0x3B, 0xD6}, {0x3E, 0xCF}, {0x36, 0xD6},
    }}},
};
const std::unordered_map<ItemId, int> paperdoll_belt_indexByType = {
    {ITEM_LEATHER_BELT, 0},
    {ITEM_FINE_BELT, 1},
    {ITEM_STRONG_BELT, 2},
    {ITEM_SILVER_BELT, 3},
    {ITEM_GILDED_BELT, 4},
    {ITEM_RELIC_TITANS_BELT, 5},
    {ITEM_ARTIFACT_HEROS_BELT, 6}
};
const std::unordered_map<int, ItemId> paperdoll_belt_typeByIndex = inverted(paperdoll_belt_indexByType);

const IndexedArray<std::array<std::array<int, 2>, 16>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_Helm = {  // 4E58D0
    {BODY_TYPE_HUMAN_MALE, {{
        {0x3E, 0x1F}, {0x41, 0x2C}, {0x37, 0x2F}, {0x31, 0x32}, {0x37, 0x2A}, {0x39, 0x28}, {0x36, 0x34}, {0x41, 0x38},
        {0x40, 0x31}, {0x40, 0x21}, {0x40, 0x31}, {0x3C, 0x33}, {0x3D, 0x24}, {0x3A, 0x1A}, {0x37, 0x2A}, {0x41, 0x48},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0x41, 0x1E}, {0x42, 0x2B}, {0x37, 0x2F}, {0x34, 0x30}, {0x39, 0x29}, {0x3A, 0x26}, {0x36, 0x34}, {0x41, 0x37},
        {0x42, 0x32}, {0x40, 0x21}, {0x40, 0x31}, {0x40, 0x2F}, {0x3E, 0x22}, {0x3B, 0x1A}, {0x39, 0x29}, {0x42, 0x47},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0x3F, 0x47}, {0x41, 0x56}, {0x37, 0x59}, {0x32, 0x5E}, {0x37, 0x58}, {0x39, 0x54}, {0x34, 0x61}, {0x40, 0x61},
        {0x41, 0x5D}, {0x3E, 0x4F}, {0x3E, 0x5B}, {0x3D, 0x5B}, {0x3F, 0x4C}, {0x3B, 0x45}, {0x37, 0x58}, {0x41, 0x74},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0x45, 0x45}, {0x46, 0x54}, {0x3A, 0x55}, {0x38, 0x58}, {0x3C, 0x54}, {0x3F, 0x52}, {0x39, 0x5B}, {0x45, 0x5C},
        {0x47, 0x5C}, {0x44, 0x4B}, {0x44, 0x57}, {0x43, 0x55}, {0x44, 0x4A}, {0x3E, 0x45}, {0x3C, 0x54}, {0x47, 0x70},
    }}},
};
const std::unordered_map<ItemId, int> paperdoll_helm_indexByType = {
    {ITEM_HORNED_HELM, 0},
    {ITEM_CONSCRIPTS_HELM, 1},
    {ITEM_FULL_HELM, 2},
    {ITEM_PHYNAXIAN_HELM, 3},
    {ITEM_MOGRED_HELM, 4},
    {ITEM_PEASANT_HAT, 5},
    {ITEM_TRAVELLERS_HAT, 6},
    {ITEM_FANCY_HAT, 7},
    {ITEM_CROWN, 8},
    {ITEM_NOBLE_CROWN, 9},
    {ITEM_REGAL_CROWN, 10},
    {ITEM_RELIC_TALEDONS_HELM, 11},
    {ITEM_RELIC_SCHOLARS_CAP, 12},
    {ITEM_RELIC_PHYNAXIAN_CROWN, 13},
    {ITEM_ARTIFACT_MINDS_EYE, 14},
    {ITEM_SPECIAL_SHADOWS_MASK, 15}
};
const std::unordered_map<int, ItemId> paperdoll_helm_typeByIndex = inverted(paperdoll_helm_indexByType);

const int pPaperdoll_Beards[4] = {  // 4E5AD0
    52,
    130,
    56,
    136,
};
const IndexedArray<std::array<int, 2>, BODY_TYPE_FIRST, BODY_TYPE_LAST> pPaperdoll_LeftHand = {  // 4E5AE0
    {BODY_TYPE_HUMAN_MALE, {0x67, 0x6A}},
    {BODY_TYPE_HUMAN_FEMALE, {0x65, 0x6C}},
    {BODY_TYPE_DWARF_MALE, {0x74, 0x8D}},
    {BODY_TYPE_DWARF_FEMALE, {0x74, 0x93}},
};
const IndexedArray<std::array<int, 2>, BODY_TYPE_FIRST, BODY_TYPE_LAST> pPaperdoll_SecondLeftHand = {  // 4E5B00
    {BODY_TYPE_HUMAN_MALE, {0x1A, 0x6B}},
    {BODY_TYPE_HUMAN_FEMALE, {0x28, 0x6D}},
    {BODY_TYPE_DWARF_MALE, {0x19, 0x8D}},
    {BODY_TYPE_DWARF_FEMALE, {0x20, 0x92}},
};
const IndexedArray<std::array<int, 2>, BODY_TYPE_FIRST, BODY_TYPE_LAST> pPaperdoll_RightHand = {  // 4E5B20
    {BODY_TYPE_HUMAN_MALE, {0x1E, 0x90}},
    {BODY_TYPE_HUMAN_FEMALE, {0x22, 0x9E}},
    {BODY_TYPE_DWARF_MALE, {0x19, 0xBA}},
    {BODY_TYPE_DWARF_FEMALE, {0x1F, 0xB8}},
};
const IndexedArray<std::array<int, 2>, BODY_TYPE_FIRST, BODY_TYPE_LAST> pPaperdollLeftEmptyHand = {  // 4E5B40
    {BODY_TYPE_HUMAN_MALE, {0x80, 0xCD}},
    {BODY_TYPE_HUMAN_FEMALE, {0x83, 0xC9}},
    {BODY_TYPE_DWARF_MALE, {0x83, 0xD8}},
    {BODY_TYPE_DWARF_FEMALE, {0x7B, 0xD8}},
};

static constexpr int pPaperdoll_BodyX = 14; // From the paperdoll's left edge. 004E4C28 holds 481, from the screen's.
static constexpr int pPaperdoll_BodyY = 0; // 004E4C2C

static constexpr std::array<Pointi, 6> RING_CELLS = {{{23, 202}, {71, 202}, {117, 202}, {23, 250}, {71, 250}, {117, 250}}}; // On the close-up of the hands.
static constexpr Pointi AMULET_CELL = {26, 91}; // Two cells tall.
static constexpr Pointi GAUNTLETS_CELL = {119, 88}; // Two cells tall.
const IndexedArray<std::array<std::array<int, 2>, 17>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_Armor_Coord = {  // 4E4E30
    {BODY_TYPE_HUMAN_MALE, {{
        {0x2C, 0x67}, {0x30, 0x69}, {0x2D, 0x67}, {0x2C, 0x64}, {0x14, 0x66}, {0x22, 0x67}, {0x20, 0x66}, {0x25, 0x66},
        {0x12, 0x66}, {0x0A, 0x66}, {0x13, 0x64}, {0x0E, 0x64}, {0x0A, 0x63}, {0x14, 0x66}, {0x0A, 0x63}, {0x0A, 0x66},
        {0x25, 0x66},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0x32, 0x68}, {0x32, 0x69}, {0x35, 0x69}, {0x33, 0x68}, {0x24, 0x67}, {0x30, 0x69}, {0x33, 0x68}, {0x31, 0x69},
        {0x19, 0x69}, {0x19, 0x6A}, {0x16, 0x66}, {0x16, 0x65}, {0x0F, 0x6B}, {0x24, 0x67}, {0x0F, 0x6B}, {0x19, 0x6A},
        {0x31, 0x69},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0x2A, 0x8C}, {0x29, 0x8C}, {0x2A, 0x89}, {0x29, 0x86}, {0x12, 0x87}, {0x2D, 0x89}, {0x2A, 0x88}, {0x25, 0x87},
        {0x12, 0x8B}, {0x12, 0x8B}, {0x11, 0x8A}, {0x15, 0x87}, {0x09, 0x89}, {0x12, 0x87}, {0x09, 0x89}, {0x12, 0x8B},
        {0x25, 0x87},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0x33, 0x90}, {0x32, 0x90}, {0x34, 0x91}, {0x32, 0x8E}, {0x21, 0x8B}, {0x31, 0x8B}, {0x33, 0x8E}, {0x2F, 0x8F},
        {0x16, 0x8D}, {0x18, 0x8C}, {0x19, 0x8C}, {0x1B, 0x8E}, {0x0C, 0x8C}, {0x21, 0x8B}, {0x0C, 0x8C}, {0x18, 0x8C},
        {0x2F, 0x8F},
    }}},
};
const std::unordered_map<ItemId, int> paperdoll_armor_indexByType = {
    {ITEM_LEATHER_ARMOR, 0},
    {ITEM_STUDDED_LEATHER, 1},
    {ITEM_OFFICERS_LEATHER, 2},
    {ITEM_REGNAN_LEATHER, 3},
    {ITEM_ROYAL_LEATHER, 4},
    {ITEM_CHAIN_MAIL, 5},
    {ITEM_STEEL_CHAIN_MAIL, 6},
    {ITEM_FINE_CHAIN_MAIL, 7},
    {ITEM_RESPLENDENT_CHAIN_MAIL, 8},
    {ITEM_GOLDEN_CHAIN_MAIL, 9},
    {ITEM_PLATE_ARMOR, 10},
    {ITEM_SPLENDID_PLATE_ARMOR, 11},
    {ITEM_NOBLE_PLATE_ARMOR, 12},
    {ITEM_RELIC_HARECKS_LEATHER, 13},
    {ITEM_ARTIFACT_YORUBA, 14},
    {ITEM_ARTIFACT_GOVERNORS_ARMOR, 15},
    {ITEM_ARTIFACT_ELVEN_CHAINMAIL, 16}
};
const std::unordered_map<int, ItemId> paperdoll_armor_typeByIndex = inverted(paperdoll_armor_indexByType);

const IndexedArray<std::array<std::array<int, 2>, 17>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_shoulder_coord = {  // 4E5050
    {BODY_TYPE_HUMAN_MALE, {{
        {0x64, 0x67}, {0x61, 0x67}, {0x65, 0x68}, {0x6E, 0x74}, {0x6C, 0x68}, {0x61, 0x67}, {0x66, 0x68}, {0x6C, 0x6A},
        {0x6E, 0x6D}, {0x67, 0x69}, {0x70, 0x67}, {0x6E, 0x6D}, {0x6C, 0x6F}, {0x6C, 0x68}, {0x6C, 0x6F}, {0x67, 0x69},
        {0x6C, 0x6A},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0x60, 0x6B}, {0x60, 0x6C}, {0x60, 0x6B}, {0x61, 0x6A}, {0x60, 0x69}, {0, 0}, {0x60, 0x6A}, {0x61, 0x69},
        {0x63, 0x6A}, {0x64, 0x6A}, {0x61, 0x66}, {0x66, 0x67}, {0x64, 0x6C}, {0x60, 0x69}, {0x64, 0x6C}, {0x64, 0x6A},
        {0x61, 0x69},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0x6D, 0x8C}, {0x75, 0x8C}, {0, 0}, {0x72, 0x8D}, {0x6A, 0x89}, {0, 0}, {0x73, 0x8C}, {0x69, 0x8C},
        {0x6E, 0x8D}, {0x71, 0x8D}, {0x70, 0x8D}, {0x72, 0x8D}, {0x74, 0x8E}, {0x6A, 0x89}, {0x74, 0x8E}, {0x71, 0x8D},
        {0x69, 0x8C},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0x72, 0x91}, {0x72, 0x91}, {0, 0}, {0x6E, 0x92}, {0x6F, 0x91}, {0, 0}, {0, 0}, {0x6E, 0x91},
        {0x71, 0x90}, {0x72, 0x8D}, {0x72, 0x90}, {0x73, 0x93}, {0x73, 0x90}, {0x6F, 0x91}, {0x73, 0x90}, {0x72, 0x8D},
        {0x6E, 0x91},
    }}},
};
const IndexedArray<std::array<std::array<int, 2>, 17>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_shoulder_second_coord = {  // dword_4E5270
    {BODY_TYPE_HUMAN_MALE, {{
        {0, 0}, {0x61, 0x67}, {0, 0}, {0x64, 0x69}, {0x64, 0x68}, {0, 0}, {0, 0}, {0x5E, 0x66},
        {0x5F, 0x69}, {0x55, 0x69}, {0x5F, 0x67}, {0x5F, 0x68}, {0x32, 0x69}, {0x64, 0x68}, {0x32, 0x69}, {0x55, 0x69},
        {0x5E, 0x66},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0, 0}, {0, 0}, {0, 0}, {0x60, 0x6C}, {0x5E, 0x69}, {0, 0}, {0, 0}, {0x5D, 0x6A},
        {0x5B, 0x6A}, {0x5B, 0x6A}, {0x59, 0x69}, {0x56, 0x68}, {0x38, 0x6E}, {0x5E, 0x69}, {0x38, 0x6E}, {0x5B, 0x6A},
        {0x5D, 0x6A},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0, 0}, {0, 0}, {0, 0}, {0x72, 0x8D}, {0x62, 0x89}, {0, 0}, {0, 0}, {0x69, 0x8C},
        {0x5E, 0x8D}, {0x61, 0x8D}, {0x5F, 0x8D}, {0x60, 0x8D}, {0x2E, 0x8C}, {0x62, 0x89}, {0x2E, 0x8C}, {0x61, 0x8D},
        {0x69, 0x8C},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0, 0}, {0, 0}, {0, 0}, {0x72, 0x91}, {0x67, 0x8F}, {0, 0}, {0, 0}, {0, 0},
        {0x64, 0x93}, {0x65, 0x8C}, {0x65, 0x91}, {0x67, 0x91}, {0x36, 0x90}, {0x67, 0x8F}, {0x36, 0x90}, {0x65, 0x8C},
        {0x6E, 0x91},
    }}},
};

static constexpr std::array<const char *, 25> dlad_texnames_by_face = {
    "pc01lad", "pc02lad", "pc03lad", "pc04lad", "pc05lad", "pc06lad", "pc07lad",
    "pc08lad", "pc09lad", "pc10lad", "pc11lad", "pc12lad", "pc13lad", "pc14lad",
    "pc15lad", "pc16lad", "pc17lad", "pc18lad", "pc19lad", "pc20lad", "pc21lad",
    "pc22lad", "pc23lad", "pc24lad", "pc25lad"};
static constexpr std::array<const char *, 25> dlau_texnames_by_face = {
    "pc01lau", "pc02lau", "pc03lau", "pc04lau", "pc05lau", "pc06lau", "pc07lau",
    "pc08lau", "pc09lau", "pc10lau", "pc11lau", "pc12lau", "pc13lau", "pc14lau",
    "pc15lau", "pc16lau", "pc17lau", "pc18lau", "pc19lau", "pc20lau", "pc21lau",
    "pc22lau", "pc23lau", "pc24lau", "pc25lau"};
static constexpr std::array<const char *, 25> dbod_texnames_by_face = {
    "pc01bod", "pc02bod", "pc03bod", "pc04bod", "pc05bod", "pc06bod", "pc07bod",
    "pc08bod", "pc09bod", "pc10bod", "pc11bod", "pc12bod", "pc13bod", "pc14bod",
    "pc15bod", "pc16bod", "pc17bod", "pc18bod", "pc19bod", "pc20bod", "pc21bod",
    "pc22bod", "pc23bod", "pc24bod", "pc25bod"};
static constexpr std::array<const char *, 25> drh_texnames_by_face = {
    "pc01rh", "pc02rh", "pc03rh", "pc04rh", "pc05rh", "pc06rh", "pc07rh",
    "pc08rh", "pc09rh", "pc10rh", "pc11rh", "pc12rh", "pc13rh", "pc14rh",
    "pc15rh", "pc16rh", "pc17rh", "pc18rh", "pc19rh", "pc20rh", "pc21rh",
    "pc22rh", "pc23rh", "pc24rh", "pc25rh"};
static constexpr std::array<const char *, 25> dlh_texnames_by_face = {
    "pc01lh", "pc02lh", "pc03lh", "pc04lh", "pc05lh", "pc06lh", "pc07lh",
    "pc08lh", "pc09lh", "pc10lh", "pc11lh", "pc12lh", "pc13lh", "pc14lh",
    "pc15lh", "pc16lh", "pc17lh", "pc18lh", "pc19lh", "pc20lh", "pc21lh",
    "pc22lh", "pc23lh", "pc24lh", "pc25lh"};
static constexpr std::array<const char *, 25> dlhu_texnames_by_face = {
    "pc01lhu", "pc02lhu", "pc03lhu", "pc04lhu", "pc05lhu", "pc06lhu", "pc07lhu",
    "pc08lhu", "pc09lhu", "pc10lhu", "pc11lhu", "pc12lhu", "pc13lhu", "pc14lhu",
    "pc15lhu", "pc16lhu", "pc17lhu", "pc18lhu", "pc19lhu", "pc20lhu", "pc21lhu",
    "pc22lhu", "pc23lhu", "pc24lhu", "pc25lhu"};

//----- (0043CC7C) --------------------------------------------------------
/**
 * Draws a paperdoll's doll and its equipment.
 *
 * @param player                        Character whose paperdoll it is.
 * @param art                           Where the paperdoll goes.
 * @param ringViewShown                 Whether the ring view goes over the doll, which then has no magnifying glass.
 * @param hitMap                        Hit map to add the drawn items to, or null.
 */
static void CharacterUI_DrawPaperdoll(Character *player, const ArtScale &art, bool ringViewShown, HitMap<int> *hitMap) {
    int index;
    int item_X;
    int item_Y;

    bool isDwarf = player->GetRace() == RACE_DWARF;
    BodyType bodyType = player->bodyType();

    int uPlayerID = pParty->getCharacterIdInParty(player);

    render->ResetUIClipRect();
    // The picture's first column would cover the page to its left.
    Sizei backgroundSize = ui_character_inventory_paperdoll_background->size();
    render->DrawQuad2D(ui_character_inventory_paperdoll_background, Recti(1, 0, backgroundSize.w - 1, backgroundSize.h), art.rect(Recti(1, 0, backgroundSize.w - 1, backgroundSize.h)));

    InventoryEntry itemMainHand = player->inventory.entry(ITEM_SLOT_MAIN_HAND);
    InventoryEntry itemOffHand = player->inventory.entry(ITEM_SLOT_OFF_HAND);
    bool bTwoHandedGrip = itemMainHand && (itemMainHand->type() == ITEM_TYPE_TWO_HANDED || itemMainHand->skill() == SKILL_SPEAR && !itemOffHand);

    // Aqua-Lung
    if (player->hasUnderwaterSuitEquipped()) {
        // TODO(captainurist): need to also z-draw arms and wrists.
        render->DrawQuad2D(paperdoll_dbods[uPlayerID], art.rect(Pointi(pPaperdoll_BodyX, pPaperdoll_BodyY), paperdoll_dbods[uPlayerID]->size()));
        if (hitMap)
            hitMap->add({pPaperdoll_BodyX, pPaperdoll_BodyY}, paperdoll_dbods[uPlayerID], player->inventory.entry(ITEM_SLOT_ARMOUR).index());

        // hands aren't in two handed grip pose
        if (!bTwoHandedGrip) {
            item_X = pPaperdoll_BodyX + pPaperdoll_LeftHand[bodyType][0];
            item_Y = pPaperdoll_BodyY + pPaperdoll_LeftHand[bodyType][1];

            render->DrawQuad2D(paperdoll_dlads[uPlayerID], art.rect(Pointi(item_X, item_Y), paperdoll_dlads[uPlayerID]->size()));
        }

        // main hand's item
        if (itemMainHand) {
            item_X = pPaperdoll_BodyX + paperdoll_Weapon[bodyType][1][0] - pItemTable->items[itemMainHand->itemId].paperdollAnchorOffset.x;
            item_Y = pPaperdoll_BodyY + paperdoll_Weapon[bodyType][1][1] - pItemTable->items[itemMainHand->itemId].paperdollAnchorOffset.y;

            std::shared_ptr<GraphicsImage> texture;
            if (itemMainHand->itemId == ITEM_BLASTER)
                texture = assets->getIcon("item64v1");

            CharacterUI_DrawItem(art, item_X, item_Y, itemMainHand.get(), itemMainHand.index(), texture, hitMap);
        }
    } else {
        // bow
        if (InventoryEntry bow = player->inventory.entry(ITEM_SLOT_BOW)) {
            item_X = pPaperdoll_BodyX + paperdoll_Weapon[bodyType][2][0] - pItemTable->items[bow->itemId].paperdollAnchorOffset.x;
            item_Y = pPaperdoll_BodyY + paperdoll_Weapon[bodyType][2][1] - pItemTable->items[bow->itemId].paperdollAnchorOffset.y;

            CharacterUI_DrawItem(art, item_X, item_Y, bow.get(), bow.index(), nullptr, hitMap);
        }

        // cloak
        if (InventoryEntry cloak = player->inventory.entry(ITEM_SLOT_CLOAK)) {
            index = valueOr(paperdoll_cloak_indexByType, cloak->itemId, -1);
            if (index != -1) {
                item_X = pPaperdoll_BodyX + paperdoll_Cloak[bodyType][index][0];
                item_Y = pPaperdoll_BodyY + paperdoll_Cloak[bodyType][index][1];

                std::shared_ptr<GraphicsImage> texture = paperdoll_cloak_texture[bodyType][index];
                CharacterUI_DrawItem(art, item_X, item_Y, cloak.get(), cloak.index(), texture, hitMap);
            }
        }

        // paperdoll
        render->DrawQuad2D(paperdoll_dbods[uPlayerID], art.rect(Pointi(pPaperdoll_BodyX, pPaperdoll_BodyY), paperdoll_dbods[uPlayerID]->size()));

        // armor
        if (InventoryEntry armor = player->inventory.entry(ITEM_SLOT_ARMOUR)) {
            index = valueOr(paperdoll_armor_indexByType, armor->itemId, -1);
            if (index != -1) {
                item_X = pPaperdoll_BodyX + paperdoll_Armor_Coord[bodyType][index][0];
                item_Y = pPaperdoll_BodyY + paperdoll_Armor_Coord[bodyType][index][1];

                std::shared_ptr<GraphicsImage> texture = paperdoll_armor_texture[bodyType][index][0];
                CharacterUI_DrawItem(art, item_X, item_Y, armor.get(), armor.index(), texture, hitMap);
            }
        }

        // boots
        if (InventoryEntry boots = player->inventory.entry(ITEM_SLOT_BOOTS)) {
            index = valueOr(paperdoll_boots_indexByType, boots->itemId, -1);
            if (index != -1) {
                item_X = pPaperdoll_BodyX + paperdoll_Boot[bodyType][index][0];
                item_Y = pPaperdoll_BodyY + paperdoll_Boot[bodyType][index][1];

                std::shared_ptr<GraphicsImage> texture;
                if (boots->itemId == ITEM_ARTIFACT_HERMES_SANDALS) {
                    texture = paperdoll_flying_feet[player->uCurrentFace];
                } else {
                    texture = paperdoll_boots_texture[bodyType][index];
                }

                CharacterUI_DrawItem(art, item_X, item_Y, boots.get(), boots.index(), texture, hitMap);
            }
        }

        // offhand depending on grip
        if (!bTwoHandedGrip) {
            item_X = pPaperdoll_BodyX + pPaperdoll_LeftHand[bodyType][0];
            item_Y = pPaperdoll_BodyY + pPaperdoll_LeftHand[bodyType][1];
            render->DrawQuad2D(paperdoll_dlads[uPlayerID], art.rect(Pointi(item_X, item_Y), paperdoll_dlads[uPlayerID]->size()));
        } else {
            item_X = pPaperdoll_BodyX + pPaperdoll_SecondLeftHand[bodyType][0];
            item_Y = pPaperdoll_BodyY + pPaperdoll_SecondLeftHand[bodyType][1];
            render->DrawQuad2D(paperdoll_dlaus[uPlayerID], art.rect(Pointi(item_X, item_Y), paperdoll_dlaus[uPlayerID]->size()));
        }

        // belt
        if (InventoryEntry belt = player->inventory.entry(ITEM_SLOT_BELT)) {
            index = valueOr(paperdoll_belt_indexByType, belt->itemId, -1);
            if (index != -1) {
                item_X = pPaperdoll_BodyX + paperdoll_Belt[bodyType][index][0];
                item_Y = pPaperdoll_BodyY + paperdoll_Belt[bodyType][index][1];
                std::shared_ptr<GraphicsImage> texture;
                if (index == 5) { // Titan's Belt has dwarf textures.
                    texture = paperdoll_belt_texture[bodyType][index];
                } else {
                    texture = paperdoll_belt_texture[humanBodyType(bodyType)][index];
                }

                CharacterUI_DrawItem(art, item_X, item_Y, belt.get(), belt.index(), texture, hitMap);
            }
        }

        // armor's shoulders
        if (InventoryEntry armor = player->inventory.entry(ITEM_SLOT_ARMOUR)) {
            index = valueOr(paperdoll_armor_indexByType, armor->itemId, -1);
            if (index != -1) {
                std::shared_ptr<GraphicsImage> texture;
                // Some armors doesn't have sleeves so use normal one for two-handed or none if it also unavailable
                if (bTwoHandedGrip && paperdoll_shoulder_second_coord[bodyType][index][0]) {
                    item_X = pPaperdoll_BodyX + paperdoll_shoulder_second_coord[bodyType][index][0];
                    item_Y = pPaperdoll_BodyY + paperdoll_shoulder_second_coord[bodyType][index][1];

                    texture = paperdoll_armor_texture[bodyType][index][2];
                } else if (paperdoll_shoulder_coord[bodyType][index][0]) {
                    item_X = pPaperdoll_BodyX + paperdoll_shoulder_coord[bodyType][index][0];
                    item_Y = pPaperdoll_BodyY + paperdoll_shoulder_coord[bodyType][index][1];

                    texture = paperdoll_armor_texture[bodyType][index][1];
                }

                if (texture)
                    CharacterUI_DrawItem(art, item_X, item_Y, armor.get(), armor.index(), texture, hitMap);
            }
        }

        // cloak's collar
        if (InventoryEntry cloak = player->inventory.entry(ITEM_SLOT_CLOAK)) {
            index = valueOr(paperdoll_cloak_indexByType, cloak->itemId, -1);
            if (index != -1) {
                // leather cloak has no collar
                if (paperdoll_CloakCollar[bodyType][index][0]) {
                    item_X = pPaperdoll_BodyX + paperdoll_CloakCollar[bodyType][index][0];
                    item_Y = pPaperdoll_BodyY + paperdoll_CloakCollar[bodyType][index][1];

                    std::shared_ptr<GraphicsImage> texture = paperdoll_cloak_collar_texture[bodyType][index];
                    CharacterUI_DrawItem(art, item_X, item_Y, cloak.get(), cloak.index(), texture, hitMap);
                }
            }
        }

        // beard
        if ((player->uCurrentFace == 12 || player->uCurrentFace == 13) && paperdoll_dbrds[player->uCurrentFace]) {
            item_X = pPaperdoll_BodyX + pPaperdoll_Beards[2 * player->uCurrentFace - 24];
            item_Y = pPaperdoll_BodyY + pPaperdoll_Beards[2 * player->uCurrentFace - 23];

            render->DrawQuad2D(paperdoll_dbrds[player->uCurrentFace], art.rect(Pointi(item_X, item_Y), paperdoll_dbrds[player->uCurrentFace]->size()));
        }

        // helm
        if (InventoryEntry helm = player->inventory.entry(ITEM_SLOT_HELMET)) {
            index = valueOr(paperdoll_helm_indexByType, helm->itemId, -1);
            if (index != -1) {
                item_X = pPaperdoll_BodyX + paperdoll_Helm[bodyType][index][0];
                item_Y = pPaperdoll_BodyY + paperdoll_Helm[bodyType][index][1];

                std::shared_ptr<GraphicsImage> texture;
                if (!isDwarf || helm->itemId != ITEM_PHYNAXIAN_HELM) {
                    texture = paperdoll_helm_texture[humanBodyType(bodyType)][index];
                } else {
                    texture = paperdoll_dbrds[11];
                }

                CharacterUI_DrawItem(art, item_X, item_Y, helm.get(), helm.index(), texture, hitMap);
            }
        }

        // main hand's item
        if (itemMainHand) {
            item_X = pPaperdoll_BodyX + paperdoll_Weapon[bodyType][1][0] - pItemTable->items[itemMainHand->itemId].paperdollAnchorOffset.x;
            item_Y = pPaperdoll_BodyY + paperdoll_Weapon[bodyType][1][1] - pItemTable->items[itemMainHand->itemId].paperdollAnchorOffset.y;

            std::shared_ptr<GraphicsImage> texture;
            if (itemMainHand->itemId == ITEM_BLASTER)
                texture = assets->getIcon("item64v1");

            CharacterUI_DrawItem(art, item_X, item_Y, itemMainHand.get(), itemMainHand.index(), texture, hitMap);
        }

        // offhand's item
        if (itemOffHand) {
            item_X = pPaperdoll_BodyX + paperdoll_Weapon[bodyType][0][0] - pItemTable->items[itemOffHand->itemId].paperdollAnchorOffset.x;
            item_Y = pPaperdoll_BodyY + paperdoll_Weapon[bodyType][0][1] - pItemTable->items[itemOffHand->itemId].paperdollAnchorOffset.y;

            /*
             * MM6 artifacts.
             * These cases should never execute in MM7 as we have spell books in these positions.
             * Also MM6 doesn't have variable size paperdoll's so cordinates need to account pPaperdoll_BodyX/Y.
             */
            if (itemOffHand->skill() == SKILL_DAGGER || itemOffHand->skill() == SKILL_SWORD) {
                switch (itemOffHand->itemId) {
                    case ITEM_SPELLBOOK_TORCH_LIGHT: // Mordred
                        item_X = 129;
                        item_Y = 86;
                        assert(false);
                        break;
                    case ITEM_SPELLBOOK_FIRE_AURA: // Excalibur
                        item_X = 129;
                        item_Y = 28;
                        assert(false);
                        break;
                    case ITEM_SPELLBOOK_JUMP: // Hades
                        item_X = 128;
                        item_Y = 33;
                        assert(false);
                        break;
                    default:
                        break;
                }
            }

            CharacterUI_DrawItem(art, item_X, item_Y, itemOffHand.get(), itemOffHand.index(), nullptr, hitMap);
        }
    }

    // mainhand's wrist
    {
        item_X = pPaperdoll_BodyX + pPaperdoll_RightHand[bodyType][0];
        item_Y = pPaperdoll_BodyY + pPaperdoll_RightHand[bodyType][1];

        render->DrawQuad2D(paperdoll_drhs[uPlayerID], art.rect(Pointi(item_X, item_Y), paperdoll_drhs[uPlayerID]->size()));
    }

    // offhand's wrist
    if (bTwoHandedGrip) {
        item_X = pPaperdoll_BodyX + pPaperdoll_SecondLeftHand[bodyType][0];
        item_Y = pPaperdoll_BodyY + pPaperdoll_SecondLeftHand[bodyType][1];

        render->DrawQuad2D(paperdoll_dlhus[uPlayerID], art.rect(Pointi(item_X, item_Y), paperdoll_dlhus[uPlayerID]->size()));
    } else if (!itemOffHand || itemOffHand && !itemOffHand->isShield()) {
        item_X = pPaperdoll_BodyX + pPaperdollLeftEmptyHand[bodyType][0];
        item_Y = pPaperdoll_BodyY + pPaperdollLeftEmptyHand[bodyType][1];
        render->DrawQuad2D(paperdoll_dlhs[uPlayerID], art.rect(Pointi(item_X, item_Y), paperdoll_dlhs[uPlayerID]->size()));
    }

    // magnifying glass
    if (!ringViewShown)
        render->DrawQuad2D(ui_character_inventory_magnification_glass, art.rect(Pointi(136, 299), ui_character_inventory_magnification_glass->size()));
}

static void CharacterUI_DrawItem(const ArtScale &art, int x, int y, Item *item, int id, Ptr<GraphicsImage> item_texture, HitMap<int> *hitMap) {
    if (!item_texture)
        item_texture = assets->getIcon(item->GetIconName());

    // TODO(captainurist): after my changes id==0 is a valid item id
    drawInventoryItem(art.translated({x, y}), item, item_texture, engine->config->gameplay.ShowUndentifiedItem.value() || id);

    if (hitMap)
        hitMap->add({x, y}, item_texture, id);
}

//----- (0043E825) --------------------------------------------------------
/**
 * Draws the close-up of a character's hands over the paperdoll, with the rings, the amulet and the gauntlets.
 *
 * @param player                        Character whose paperdoll it is.
 * @param art                           Where the paperdoll goes.
 */
static void drawRingView(Character *player, const ArtScale &art) {
    render->DrawQuad2D(ui_character_inventory_paperdoll_rings_background, art.rect(Pointi(6, 0), ui_character_inventory_paperdoll_rings_background->size()));

    for (int i = 0; i < 6; ++i)
        if (InventoryEntry entry = player->inventory.entry(ringSlot(i)))
            CharacterUI_DrawItem(art, RING_CELLS[i].x, RING_CELLS[i].y, entry.get(), entry.index());
    if (InventoryEntry entry = player->inventory.entry(ITEM_SLOT_AMULET))
        CharacterUI_DrawItem(art, AMULET_CELL.x, AMULET_CELL.y, entry.get(), entry.index());
    if (InventoryEntry entry = player->inventory.entry(ITEM_SLOT_GAUNTLETS))
        CharacterUI_DrawItem(art, GAUNTLETS_CELL.x, GAUNTLETS_CELL.y, entry.get(), entry.index());
}

PaperdollWidget::PaperdollWidget() {
    setTransparentForMouseEvents(true);
    _clickArea.clicked().connect(this, [this] {
        Pointi point = mousePoint();
        _leftClicked.emit(point, slotAt(point), _ringViewShown);
    });
}

PaperdollWidget::~PaperdollWidget() = default;

void PaperdollWidget::addTo(CanvasWidget *columnWindow, CanvasWidget *columnTop, std::string_view clickId) {
    assert(ui_character_inventory_paperdoll_background);
    Sizei size = ui_character_inventory_paperdoll_background->size();
    setFixedSize(size);
    columnWindow->addChild(this, {-1, 0}); // The doll's background starts a pixel left of the column.
    _clickArea.setId(std::string(clickId));
    _clickArea.setFixedSize({164, 345});
    columnTop->addChild(&_clickArea, {8, 0});
}

Pointi PaperdollWidget::mousePoint() const {
    return art().toArt(mouse->position());
}

InventoryEntry PaperdollWidget::entryAt(Pointi point) const {
    ItemSlot slot = slotAt(art().toArt(point));
    return slot != ITEM_SLOT_INVALID ? _character->inventory.entry(slot) : InventoryEntry();
}

std::optional<PopupSubject> PaperdollWidget::ClickArea::popupSubjectAt(Pointi point) {
    InventoryEntry entry = _paperdoll->entryAt(point);
    return entry ? inventoryItemSubject(entry.get()) : std::nullopt;
}

bool PaperdollWidget::ClickArea::mousePressEvent(const PlatformMouseEvent *event) {
    if (event->button != BUTTON_RIGHT)
        return Button::mousePressEvent(event);
    InventoryEntry entry = _paperdoll->entryAt(event->pos);
    return entry && useHeldItemOn(entry);
}

ItemSlot PaperdollWidget::slotAt(Pointi point) const {
    if (!_character)
        return ITEM_SLOT_INVALID;
    if (!_ringViewShown) {
        InventoryConstEntry entry = std::as_const(_character->inventory).entry(_hitMap.query(point, -1));
        return entry ? entry.slot() : ITEM_SLOT_INVALID;
    }

    auto inCell = [&](Pointi cell, int rows) { return Recti(cell, Sizei(33, 32 * rows + 1)).contains(point); }; // Vanilla's cells were closed intervals.
    ItemSlot result = ITEM_SLOT_INVALID;
    if (inCell(AMULET_CELL, 2))
        result = ITEM_SLOT_AMULET;
    if (inCell(GAUNTLETS_CELL, 2))
        result = ITEM_SLOT_GAUNTLETS;
    for (int i = 0; i < 6; ++i)
        if (inCell(RING_CELLS[i], 1))
            result = ringSlot(i);
    return result;
}

bool PaperdollWidget::isOverOffHand(Pointi point) {
    return point.x >= 93;
}

void PaperdollWidget::paint(Renderer *renderer) {
    if (!_character)
        return;
    _hitMap.clear();
    CharacterUI_DrawPaperdoll(_character, art(), _ringViewShown, _ringViewShown ? nullptr : &_hitMap);
    if (_ringViewShown)
        drawRingView(_character, art());
}

//----- (0043BCA7) --------------------------------------------------------
void CharacterUI_LoadPaperdollTextures() {
    ui_character_inventory_magnification_glass = assets->getIcon("MAGNIF-B");
    ui_character_inventory_paperdoll_background = assets->getIcon("BACKDOLL");
    ui_character_inventory_paperdoll_rings_background = assets->getIcon("BACKHAND");

    for (int i = 0; i < pParty->pCharacters.size(); ++i) {
        if (pParty->pCharacters[i].hasUnderwaterSuitEquipped()) {
            WetsuitOn(i);
        } else {
            WetsuitOff(i);
        }
    }

    auto loadTexture = [&](const auto &map, int itemIndex, BodyType bodyType, int shoulderIndex) {
        std::string name = GetItemTextureFilename(*valuePtr(map, itemIndex), std::to_underlying(bodyType), shoulderIndex);
        return assets->getIcon(name);
    };

    for (BodyType bodyType : {BODY_TYPE_HUMAN_MALE, BODY_TYPE_HUMAN_FEMALE}) {
        for (unsigned j : {0, 1, 2, 3, 4, 6}) // Belt
            paperdoll_belt_texture[bodyType][j] = loadTexture(paperdoll_belt_typeByIndex, j, bodyType, 0);

        // TODO(captainurist): MM7 ships distinct dwarf helm textures that are never loaded: item091v3, item240v3,
        //                     item344v3 and item344v4. And item092v3, loaded for dwarves below, is a copy of item092v1.
        //                     Check whether dwarves should use the dwarf variants.
        for (unsigned j = 0; j < 16; ++j)  // Helm
            paperdoll_helm_texture[bodyType][j] = loadTexture(paperdoll_helm_typeByIndex, j, bodyType, 0);

        if (IsDwarfPresentInParty(true))
            paperdoll_dbrds[11] = assets->getIcon("item092v3");
    }

    for (BodyType bodyType : allBodyTypes()) {
        if (isBodyTypeInParty(bodyType)) {
            paperdoll_belt_texture[bodyType][5] = loadTexture(paperdoll_belt_typeByIndex, 5, bodyType, 0);  // Titan's Belt

            for (int armorIndex = 0; armorIndex < 17; ++armorIndex) {
                paperdoll_armor_texture[bodyType][armorIndex][0] = loadTexture(paperdoll_armor_typeByIndex, armorIndex, bodyType, 0);  // armor
                paperdoll_armor_texture[bodyType][armorIndex][1] = loadTexture(paperdoll_armor_typeByIndex, armorIndex, bodyType, 1);  // shoulder 1
                paperdoll_armor_texture[bodyType][armorIndex][2] = loadTexture(paperdoll_armor_typeByIndex, armorIndex, bodyType, 2);  // shoulder 2
            }

            for (int bootsIndex = 0; bootsIndex < 6; ++bootsIndex)
                paperdoll_boots_texture[bodyType][bootsIndex] = loadTexture(paperdoll_boots_typeByIndex, bootsIndex, bodyType, 0);

            for (int cloakIndex = 0; cloakIndex < 10; ++cloakIndex) {
                paperdoll_cloak_texture[bodyType][cloakIndex] = loadTexture(paperdoll_cloak_typeByIndex, cloakIndex, bodyType, 0);
                paperdoll_cloak_collar_texture[bodyType][cloakIndex] = loadTexture(paperdoll_cloak_typeByIndex, cloakIndex, bodyType, 1);
            }
        }
    }
}

void WetsuitOn(int characterIndex) {
    Character *player = &pParty->pCharacters[characterIndex];
    int texture_num = std::to_underlying(player->bodyType());
    paperdoll_dbods[characterIndex] = assets->getIcon(fmt::format("pc23v{}Bod", texture_num));  // Body texture
    paperdoll_dlads[characterIndex] = assets->getIcon(fmt::format("pc23v{}lad", texture_num));  // Left Hand
    paperdoll_dlaus[characterIndex] = assets->getIcon(fmt::format("pc23v{}lau", texture_num));  // Left Hand2
    paperdoll_drhs[characterIndex] = assets->getIcon(fmt::format("pc23v{}rh", texture_num));  // Right Hand
    paperdoll_dlhs[characterIndex] = assets->getIcon(fmt::format("pc23v{}lh", texture_num));  // Left Palm
    paperdoll_dlhus[characterIndex] = assets->getIcon(fmt::format("pc23v{}lhu", texture_num));  // Left Fist

    if (player->uCurrentFace == 12 || player->uCurrentFace == 13)
        paperdoll_dbrds[player->uCurrentFace] = nullptr;
    paperdoll_flying_feet[player->uCurrentFace] = nullptr;
}

void WetsuitOff(int characterIndex) {
    Character *player = &pParty->pCharacters[characterIndex];

    paperdoll_dbods[characterIndex] = assets->getIcon(dbod_texnames_by_face[player->uCurrentFace]);
    paperdoll_dlads[characterIndex] = assets->getIcon(dlad_texnames_by_face[player->uCurrentFace]);
    paperdoll_dlaus[characterIndex] = assets->getIcon(dlau_texnames_by_face[player->uCurrentFace]);
    paperdoll_drhs[characterIndex] = assets->getIcon(drh_texnames_by_face[player->uCurrentFace]);
    paperdoll_dlhs[characterIndex] = assets->getIcon(dlh_texnames_by_face[player->uCurrentFace]);
    paperdoll_dlhus[characterIndex] = assets->getIcon(dlhu_texnames_by_face[player->uCurrentFace]);

    if (player->uCurrentFace == 12 || player->uCurrentFace == 13)
        paperdoll_dbrds[player->uCurrentFace] = assets->getIcon(fmt::format("pc{:02}brd", player->uCurrentFace + 1));

    paperdoll_flying_feet[player->uCurrentFace] = assets->getIcon(fmt::format("item281pc{:02}", player->uCurrentFace + 1));
}
