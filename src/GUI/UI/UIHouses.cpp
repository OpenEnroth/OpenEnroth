#include "UIHouses.h"

#include <cassert>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <vector>
#include <utility>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Data/AwardEnums.h"
#include "Engine/Data/HouseEnumFunctions.h"
#include "Engine/Graphics/Camera.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Commands.h"
#include "Engine/Localization.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Party.h"
#include "Engine/PartyPlacement.h"
#include "Engine/PriceCalculator.h"
#include "Engine/SaveLoad.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/TransitionTable.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIFont.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UICharacter.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIGameOver.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/NPCTopics.h"
#include "GUI/UI/Houses/MagicGuild.h"
#include "GUI/UI/Houses/Bank.h"
#include "GUI/UI/Houses/Jail.h"
#include "GUI/UI/Houses/Tavern.h"
#include "GUI/UI/Houses/Temple.h"
#include "GUI/UI/Houses/Training.h"
#include "GUI/UI/Houses/Transport.h"
#include "GUI/UI/Houses/MercenaryGuild.h"
#include "GUI/UI/Houses/TownHall.h"
#include "GUI/UI/Houses/Shops.h"

#include "Io/KeyboardInputHandler.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

#include "Utility/Math/TrigLut.h"

#include "Library/Signals/DeferredCalls.h"

std::shared_ptr<GraphicsImage> _591428_endcap;

std::vector<HouseNpcDesc> houseNpcs;
int currentHouseNpc;

std::array<const HouseAnimDescr, 196> pAnimatedRooms = { {  // 0x4E5F70
    { "", 0x4, 0x1F4, HOUSE_TYPE_INVALID, 0, 0 },
    { "Human Armor01", 0x20, 0x2C0, HOUSE_TYPE_ARMOR_SHOP, 58, 0 },
    { "Necromancer Armor01", 0x20, 0x2D7, HOUSE_TYPE_ARMOR_SHOP, 70, 0 },
    { "Dwarven Armor01", 0x20, 0x2EE, HOUSE_TYPE_ARMOR_SHOP, 5, 0 },
    { "Wizard Armor", 0x20, 0x3BD, HOUSE_TYPE_ARMOR_SHOP, 19, 0 },
    { "Warlock Armor", 0x20, 0x2D6, HOUSE_TYPE_ARMOR_SHOP, 35, 0 },
    { "Elf Armor", 0x20, 0x2BC, HOUSE_TYPE_ARMOR_SHOP, 79, 0 },
    { "Human Alchemisht01", 0xE, 0x2BE, HOUSE_TYPE_ALCHEMY_SHOP, 95, 0 },
    { "Necromancer Alchemist01", 0xE, 0x2D6, HOUSE_TYPE_ALCHEMY_SHOP, 69, 0 },
    { "Dwarven Achemist01", 0xE, 0x387, HOUSE_TYPE_ALCHEMY_SHOP, 4, 0 },
    { "Wizard Alchemist", 0xE, 0x232, HOUSE_TYPE_ALCHEMY_SHOP, 25, 0 },
    { "Warlock Alchemist", 0xE, 0x2BE, HOUSE_TYPE_ALCHEMY_SHOP, 42, 0 },
    { "Elf Alchemist", 0xE, 0x38A, HOUSE_TYPE_ALCHEMY_SHOP, 84, 0 },
    { "Human Bank01", 0x6, 0x384, HOUSE_TYPE_BANK, 52, 0 },
    { "Necromancer Bank01", 0x6, 0x2D8, HOUSE_TYPE_BANK, 71, 0 },
    { "Dwarven Bank", 0x6, 0x2F3, HOUSE_TYPE_BANK, 6, 0 },
    { "Wizard Bank", 0x6, 0x3BA, HOUSE_TYPE_BANK, 20, 0 },
    { "Warlock Bank", 0x6, 0x39F, HOUSE_TYPE_BANK, 36, 0 },
    { "Elf Bank", 0x6, 0x2BC, HOUSE_TYPE_BANK, 80, 0 }, // Vanilla MM7 has 71, the Evil Bank lines.
    { "Boat01", 0xF, 0x4C, HOUSE_TYPE_BOAT, 53, 3 },
    { "Boat01d", 0xF, 0x4C, HOUSE_TYPE_BOAT, 53, 3 }, // this movie doesn't exist
    { "Human Magic Shop01", 0xA, 0x2C8, HOUSE_TYPE_MAGIC_SHOP, 54, 0 },
    { "Necromancer Magic Shop01", 0xE, 0x2DC, HOUSE_TYPE_MAGIC_SHOP, 66, 0 },
    { "Dwarven Magic Shop01", 0x2A, 0x2EF, HOUSE_TYPE_MAGIC_SHOP, 91, 0 },
    { "Wizard Magic Shop", 0x1E, 0x2DF, HOUSE_TYPE_MAGIC_SHOP, 15, 0 },
    { "Warlock Magic Shop", 0x7, 0x3B9, HOUSE_TYPE_MAGIC_SHOP, 31, 0 },
    { "Elf Magic Shop", 0x24, 0x2CC, HOUSE_TYPE_MAGIC_SHOP, 82, 0 },
    { "Human Stables01", 0x21, 0x31, HOUSE_TYPE_STABLE, 48, 3 },
    { "Necromancer Stables", 0x21, 0x2DD, HOUSE_TYPE_STABLE, 67, 3 },
    { "", 0x21, 0x2F0, HOUSE_TYPE_STABLE, 91, 3 },
    { "Wizard Stables", 0x21, 0x3BA, HOUSE_TYPE_STABLE, 16, 3 },
    { "Warlock Stables", 0x21, 0x181, HOUSE_TYPE_STABLE, 32, 3 },  // movie exist but unused in MM7 as Nighon doesn't have stables
    { "Elf Stables", 0x21, 0x195, HOUSE_TYPE_STABLE, 77, 3 },
    { "Human Tavern01", 0xD, 0x2C2, HOUSE_TYPE_TAVERN, 49, 0 },
    { "Necromancer Tavern 01", 0xD, 0x3B0, HOUSE_TYPE_TAVERN, 57, 0 },
    { "Dwarven Tavern01", 0xD, 0x2FE, HOUSE_TYPE_TAVERN, 94, 0 },
    { "Wizard Tavern", 0xD, 0x3BB, HOUSE_TYPE_TAVERN, 17, 0 },
    { "Warlock Tavern", 0xD, 0x3A8, HOUSE_TYPE_TAVERN, 33, 0 },
    { "Elf Tavern", 0xD, 0x2CD, HOUSE_TYPE_TAVERN, 78, 0 },
    { "Human Temple01", 0x24, 0x2DB, HOUSE_TYPE_TEMPLE, 50, 3 },
    { "Necromancer Temple", 0x24, 0x2DF, HOUSE_TYPE_TEMPLE, 60, 3 },
    { "Dwarven Temple01", 0x24, 0x2F1, HOUSE_TYPE_TEMPLE, 86, 3 },
    { "Wizard Temple", 0x24, 0x2E0, HOUSE_TYPE_TEMPLE, 10, 3 },
    { "Warlock Temple", 0x24, 0x3A4, HOUSE_TYPE_TEMPLE, 27, 3 },
    { "Elf Temple", 0x24, 0x2CE, HOUSE_TYPE_TEMPLE, 72, 3 },
    { "Human Town Hall", 0x10, 0x39C, HOUSE_TYPE_TOWN_HALL, 14, 0 },
    { "Necromancer Town Hall01", 0x10, 0x3A4, HOUSE_TYPE_TOWN_HALL, 61, 0 },
    { "Dwarven Town Hall", 0x10, 0x2DB, HOUSE_TYPE_TOWN_HALL, 88, 0 }, // this movie doesn't exist, stone city doesn't have town hall
    { "Wizard Town Hall", 0x10, 0x3BD, HOUSE_TYPE_TOWN_HALL, 11, 0 },
    { "Warlock Town Hall", 0x10, 0x2DB, HOUSE_TYPE_TOWN_HALL, 28, 0 },
    { "Elf Town Hall", 0x10, 0x27A, HOUSE_TYPE_TOWN_HALL, 73, 0 },
    { "Human Training Ground01", 0x18, 0x2C7, HOUSE_TYPE_TRAINING_GROUND, 44, 0 },
    { "Necromancer Training Ground", 0x18, 0x3AD, HOUSE_TYPE_TRAINING_GROUND, 62, 0 },
    { "Dwarven Training Ground", 0x18, 0x2F2, HOUSE_TYPE_TRAINING_GROUND, 89, 0 },
    { "Wizard Training Ground", 0x18, 0x3A3, HOUSE_TYPE_TRAINING_GROUND, 12, 0 },
    { "Warlock Training Ground", 0x18, 0x3A6, HOUSE_TYPE_TRAINING_GROUND, 29, 0 },
    { "Elf Training Ground", 0x18, 0x19F, HOUSE_TYPE_TRAINING_GROUND, 74, 0 },
    { "Human Weapon Smith01", 0x16, 0x2C1, HOUSE_TYPE_WEAPON_SHOP, 45, 4 },
    { "Necromancer Weapon Smith01", 0x16, 0x2D9, HOUSE_TYPE_WEAPON_SHOP, 63, 4 },
    { "Dwarven Weapon Smith01", 0x16, 0x2EE, HOUSE_TYPE_WEAPON_SHOP, 85, 4 }, // Vanilla MM7 has 82, the Elf Magic Shop's. The sound table loader moves the dwarf smith's lines to the free room 85.
    { "Wizard Weapon Smith", 0x16, 0x2D5, HOUSE_TYPE_WEAPON_SHOP, 13, 4 },
    { "Warlock Weapon Smith", 0x16, 0x2D7, HOUSE_TYPE_WEAPON_SHOP, 23, 4 },
    { "Elf Weapon Smith", 0x16, 0x2CA, HOUSE_TYPE_WEAPON_SHOP, 75, 4 },
    { "Air Guild", 0x1D, 0xA4, HOUSE_TYPE_AIR_GUILD, 1, 3 },
    { "Body Guild", 0x19, 0x3BF, HOUSE_TYPE_BODY_GUILD, 2, 0 },
    { "Dark Guild", 0x19, 0x2D1, HOUSE_TYPE_DARK_GUILD, 3, 0 },
    { "Earth Guild", 0x19, 0x2CB, HOUSE_TYPE_EARTH_GUILD, 83, 0 },
    { "Fire Guild", 0x1C, 0x2BF, HOUSE_TYPE_FIRE_GUILD, 56, 0 },
    { "Light Guild", 0x1C, 0x2D5, HOUSE_TYPE_LIGHT_GUILD, 46, 0 },
    { "Mind Guild", 0x1C, 0xE5, HOUSE_TYPE_MIND_GUILD, 40, 0 },
    { "Spirit Guild", 0x1C, 0x2D2, HOUSE_TYPE_SPIRIT_GUILD, 41, 0 },
    { "Water Guild", 0x1B, 0x2D3, HOUSE_TYPE_WATER_GUILD, 24, 0 },
    { "Lord and Judge Out01", 1, 0, HOUSE_TYPE_HOUSE, 39, 0 },
    { "Human Poor House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Human Poor House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Human Poor House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Human Medium House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Human Medium House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Human Medium House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Human Rich House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Human Rich House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Human Rich House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Elven Poor House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Elven Poor House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Elven Poor House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Elven Medium House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Elven Medium House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Elven Medium House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Elven Rich House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Elven Rich House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Elven Rich House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Dwarven Poor House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Dwarven Poor House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Dwarven Poor House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Dwarven Medium House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Dwarven Medium House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Dwarven Medium House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Dwarven Rich House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Dwarven Rich House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Dwarven Rich House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Wizard Poor House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Wizard Poor House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Wizard Poor House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Wizard Medium House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Wizard Medium House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Wizard Medium House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Wizard Rich House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Wizard Rich House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Wizard Rich House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Necromancer Poor House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Necromancer Poor House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Necromancer Poor House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Necromancer Medium House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Necromancer Medium House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Necromancer Medium House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Necromancer Rich House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Necromancer Rich House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Necromancer Rich House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Warlock Poor House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Warlock Poor House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Warlock Poor House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Warlock Medium House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Warlock Medium House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Warlock Medium House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Warlock Rich House 1", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Warlock Rich House 2", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Warlock Rich House 3", 8, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Out01 Temple of the Moon", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out01 Dragon Cave", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out02 Castle Harmondy", 0x24, 0, HOUSE_TYPE_CASTLE, 0, 0 },
    { "Out02 White Cliff Cave", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out03 Erathian Sewer", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out03 Fort Riverstride", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out03 Castle Gryphonheart", 0x24, 0, HOUSE_TYPE_CASTLE, 0, 0 },
    { "Out04 Elf Castle", 0x24, 0, HOUSE_TYPE_CASTLE, 0, 0 },
    { "Out04 Tularean Caves", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out04 Clanker's Laboratory", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out05 Hall of the Pit", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out05 Watchtower 6", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out06 School of Sorcery", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out06 Red Dwarf Mines", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out07 Castle Lambent", 0x24, 0, HOUSE_TYPE_CASTLE, 0, 0 },
    { "Out07 Walls of Mist", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out07 Temple of the Light", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out08 Evil Entrance", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out08 Breeding Zone", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out08 Temple of the Dark", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out09 Grand Temple of the Moon", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out09 Grand Temple of the Sun", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out10 Thunderfist Mountain", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out10 The Maze", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out10 Connecting Tunnel Cave #1", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out11 Stone City", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out12 Colony Zod", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out12 Connecting Tunnel Cave #1", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out13 Mercenary Guild", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out13 Tidewater Caverns", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out13 Wine Cellar", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out14 Titan's Stronghold", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out14 Temple of Baa", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out14 Hall under the Hill", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Out15 The Linclon", 0x24, 0, HOUSE_TYPE_DUNGEON, 0, 0 },
    { "Jail", 0x24, 0, HOUSE_TYPE_JAIL, 0, 0 },
    { "Harmondale Throne Room", 0x24, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Gryphonheart Throne Room", 0x24, 0, HOUSE_TYPE_THRONE_ROOM, 0, 0 },
    { "Elf Castle Throne Room", 0x24, 0, HOUSE_TYPE_THRONE_ROOM, 0, 0 },
    { "Wizard Castle Throne Room", 0x24, 0, HOUSE_TYPE_THRONE_ROOM, 0, 0 },
    { "Necromancer Castle Throne Rooms", 0x24, 0, HOUSE_TYPE_THRONE_ROOM, 0, 0 },
    { "Master Thief", 0x24, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Dwarven King", 0x24, 0, HOUSE_TYPE_THRONE_ROOM, 0, 0 },
    { "Arms Master", 0x24, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Warlock", 0x24, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Lord Markam", 0x24, 0, HOUSE_TYPE_THRONE_ROOM, 0, 0 },
    { "Arbiter Neutral Town", 0x24, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Arbiter Good Town", 0x24, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Arbiter Evil Town", 0x24, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Necromancer Throne Room Empty", 0x24, 0, HOUSE_TYPE_THRONE_ROOM, 0, 0 },
    { "", 0x24, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "", 0x24, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "", 0x24, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "", 0x24, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Boat01", 0xF, 0, HOUSE_TYPE_HOUSE, 53, 3 },
    { "", 0x24, 0, HOUSE_TYPE_BOAT, 0, 0 },
    { "", 0x24, 0, HOUSE_TYPE_BOAT, 0, 0 },
    { "", 0x24, 0, HOUSE_TYPE_BOAT, 0, 0 },
    { "", 0x24, 0, HOUSE_TYPE_HOUSE, 0, 0 },
    { "Arbiter Room Neutral", 0x24, 0, HOUSE_TYPE_HOUSE, 0, 0 }, // this movie doesn't exist
    { "Out02 Castle Harmondy Abandoned", 0x24, 0, HOUSE_TYPE_CASTLE, 0, 0 },
    { "Human Temple02", 0x24, 0x3AB, HOUSE_TYPE_TEMPLE, 27, 0 },
    { "Player Castle Good", 0x24, 0, HOUSE_TYPE_CASTLE, 0, 0 },
    { "Player Castle Bad", 0x24, 0, HOUSE_TYPE_CASTLE, 0, 0 }
} };

const IndexedArray<int, HOUSE_TYPE_WEAPON_SHOP, HOUSE_TYPE_DARK_GUILD> itemAmountInShop = {{
    {HOUSE_TYPE_WEAPON_SHOP,   6},
    {HOUSE_TYPE_ARMOR_SHOP,    8},
    {HOUSE_TYPE_MAGIC_SHOP,   12},
    {HOUSE_TYPE_ALCHEMY_SHOP, 12},
    {HOUSE_TYPE_FIRE_GUILD,   12},
    {HOUSE_TYPE_AIR_GUILD,    12},
    {HOUSE_TYPE_WATER_GUILD,  12},
    {HOUSE_TYPE_EARTH_GUILD,  12},
    {HOUSE_TYPE_SPIRIT_GUILD, 12},
    {HOUSE_TYPE_MIND_GUILD,   12},
    {HOUSE_TYPE_BODY_GUILD,   12},
    {HOUSE_TYPE_LIGHT_GUILD,  12},
    {HOUSE_TYPE_DARK_GUILD,   12}
}};

static constexpr IndexedArray<const char *, HOUSE_TYPE_WEAPON_SHOP, HOUSE_TYPE_MIRRORED_PATH_GUILD> shopBackgroundNames = {{
    {HOUSE_TYPE_WEAPON_SHOP,           "WEPNTABL"},
    {HOUSE_TYPE_ARMOR_SHOP,            "ARMORY"},
    {HOUSE_TYPE_MAGIC_SHOP,            "MAGSHELF"},
    {HOUSE_TYPE_ALCHEMY_SHOP,          "MAGSHELF"},
    {HOUSE_TYPE_FIRE_GUILD,            "MAGSHELF"},
    {HOUSE_TYPE_AIR_GUILD,             "MAGSHELF"},
    {HOUSE_TYPE_WATER_GUILD,           "MAGSHELF"},
    {HOUSE_TYPE_EARTH_GUILD,           "MAGSHELF"},
    {HOUSE_TYPE_SPIRIT_GUILD,          "MAGSHELF"},
    {HOUSE_TYPE_MIND_GUILD,            "MAGSHELF"},
    {HOUSE_TYPE_BODY_GUILD,            "MAGSHELF"},
    {HOUSE_TYPE_LIGHT_GUILD,           "MAGSHELF"},
    {HOUSE_TYPE_DARK_GUILD,            "MAGSHELF"},
    {HOUSE_TYPE_ELEMENTAL_GUILD,       "MAGSHELF"},
    {HOUSE_TYPE_SELF_GUILD,            "MAGSHELF"},
    {HOUSE_TYPE_MIRRORED_PATH_GUILD,   "MAGSHELF"}
}};

static void showGameOverWindow() {
    pGameOverWindow = std::make_unique<GUIWindow_GameOver>();
    uGameState = GAME_STATE_FINAL_WINDOW;
}

bool enterHouse(HouseId uHouseID) {
    engine->_statusBar->clearAll();
    deferredCalls().clearInput();

    if (uHouseID == HOUSE_THRONEROOM_WIN_GOOD || uHouseID == HOUSE_THRONEROOM_WIN_EVIL) {
        postCommand(&showGameOverWindow, DEFERRED_CALL_INPUT);
        return false;
    }

    current_npc_text.clear();

    int openHours = houseTable[uHouseID].uOpenTime;
    int closeHours = houseTable[uHouseID].uCloseTime;
    Time currentTime = pParty->GetPlayingTime();
    Time currentTimeDays = Time::fromDays(currentTime.toDays());
    bool isOpened = false;
    Time openTime = currentTimeDays + Duration::fromHours(openHours);
    Time closeTime = currentTimeDays + Duration::fromHours(closeHours);

    if (closeHours > openHours) {
        // Store opens during the day.
        isOpened = (currentTime >= openTime) && (currentTime <= closeTime);
    } else {
        // Store opens at night.
        isOpened = (currentTime <= closeTime) || (currentTime >= openTime);
    }

    if (!isOpened) {
        CivilTime openCivilTime = openTime.toCivilTime();
        CivilTime closeCivilTime = closeTime.toCivilTime();

        engine->_statusBar->setEvent(LSTR_THIS_PLACE_IS_OPEN_FROM_DS_TO_DS,
                                     openCivilTime.hourAmPm,
                                     localization->amPm(openCivilTime.isPm),
                                     closeCivilTime.hourAmPm,
                                     localization->amPm(closeCivilTime.isPm));
        if (pParty->hasActiveCharacter())
            pParty->activeCharacter().playReaction(SPEECH_STORE_CLOSED);

        return false;
    }

    if (isShop(uHouseID)) {
        if (!(pParty->PartyTimes.shopBanTimes[uHouseID]) || (pParty->PartyTimes.shopBanTimes[uHouseID] <= pParty->GetPlayingTime())) {
            pParty->PartyTimes.shopBanTimes[uHouseID] = Time();
        } else {
            engine->_statusBar->setEvent(LSTR_YOUVE_BEEN_BANNED_FROM_THIS_SHOP);
            return false;
        }
    }

    uCurrentHouse_Animation = houseTable[uHouseID].uAnimationID;
    if (pAnimatedRooms[uCurrentHouse_Animation].uBuildingType == HOUSE_TYPE_THRONE_ROOM && pParty->uFine) {  // going to jail
        uHouseID = HOUSE_JAIL;
        uCurrentHouse_Animation = houseTable[uHouseID].uAnimationID;
        restAndHeal(Duration::fromYears(1));
        ++pParty->uNumPrisonTerms;
        pParty->uFine = 0;
        for (Character &player : pParty->pCharacters) {
            player.timeToRecovery = 0_ticks;
            player.uNumDivineInterventionCastsThisDay = 0;
            player.giveAward(AWARD_PRISON_TERMS);
        }
    }

    currentHouseNpc = -1;

    prepareHouse(uHouseID);

    if (houseNpcs.size() == 1)
        currentHouseNpc = 0;
    pMediaPlayer->OpenHouseMovie(pAnimatedRooms[uCurrentHouse_Animation].video_name);
    if (isMagicGuild(uHouseID)) {
        // TODO(pskelton): check this behaviour
        if (!pParty->hasActiveCharacter()) // avoid nzi
            pParty->setActiveToFirstCanAct();

        if (!pParty->activeCharacter()._achievedAwardsBits[membershipAwardForGuild(uHouseID)]) {
            playHouseSound(uHouseID, HOUSE_SOUND_MAGIC_GUILD_MEMBERS_ONLY);
            return true;
        }
    } else if ((isStable(uHouseID) || isBoat(uHouseID)) && !isTravelAvailable(uHouseID)) {
        return true;
    }
    playHouseSound(uHouseID, HOUSE_SOUND_GENERAL_GREETING);
    return true;
}

void prepareHouse(HouseId house) {
    houseNpcs.clear();

    // Default proprietor of non-simple houses
    int proprietorId = pAnimatedRooms[houseTable[house].uAnimationID].house_npc_id;
    if (proprietorId) {
        HouseNpcDesc desc;
        desc.type = HOUSE_PROPRIETOR;
        desc.label = localization->format(LSTR_CONVERSE_WITH_S, houseTable[house].pProprieterName);
        desc.icon = assets->getIcon(fmt::format("npc{:03}", proprietorId));

        houseNpcs.push_back(desc);
    }

    // NPCs of this house
    for (int i = 1; i < pNPCStats->uNumNewNPCs; ++i) {
        if (pNPCStats->pNPCData[i].house == house) {
            if (!(pNPCStats->pNPCData[i].flags & NPC_HIRED)) {
                HouseNpcDesc desc;
                desc.type = HOUSE_NPC;
                desc.label = localization->format(LSTR_CONVERSE_WITH_S, pNPCStats->pNPCData[i].name);
                desc.icon = assets->getIcon(fmt::format("npc{:03}", pNPCStats->pNPCData[i].portraitId));
                desc.npc = &pNPCStats->pNPCData[i];

                houseNpcs.push_back(desc);
                if (!(pNPCStats->pNPCData[i].flags & NPC_GREETED_SECOND)) {
                    if (pNPCStats->pNPCData[i].flags & NPC_GREETED_FIRST) {
                        pNPCStats->pNPCData[i].flags &= ~NPC_GREETED_FIRST;
                        pNPCStats->pNPCData[i].flags |= NPC_GREETED_SECOND;
                    } else {
                        pNPCStats->pNPCData[i].flags |= NPC_GREETED_FIRST;
                    }
                }
            }
        }
    }

    // Dungeon entry (not present in MM7)
    if (houseTable[house].uExitPicID) {
        if (houseTable[house]._quest_bit == QBIT_INVALID || !pParty->_questBits[houseTable[house]._quest_bit]) {
            MapId id = houseTable[house].uExitMapID;

            HouseNpcDesc desc;
            desc.type = HOUSE_TRANSITION;
            desc.label = localization->format(LSTR_ENTER_S, pMapTable->pInfos[id].name);
            desc.icon = assets->getIcon(pHouse_ExitPictures[static_cast<int>(id)]);
            desc.targetMapID = id;

            houseNpcs.push_back(desc);
        }
    }
}

/**
 * TODO(Nik-RE-dev): untested until houses NPC can join the party
 *
 * @offset 0x4B40E6
 */
void NPCHireableDialogPrepare() {
    NPCData *npc = houseNpcs[currentHouseNpc].npc;

    std::vector<DialogueId> topics;
    if (!pNPCStats->pProfessions[npc->profession].pBenefits.empty())
        topics.push_back(DIALOGUE_PROFESSION_DETAILS);
    topics.push_back(DIALOGUE_HIRE_FIRE);
    window_SpeakInHouse->openDialogue();
    window_SpeakInHouse->initializeNPCDialogueButtons(topics);
    window_SpeakInHouse->setCurrentDialogue(DIALOGUE_OTHER);
}

static void selectHouseNPCDialogueOption(DialogueId topic) {
    NPCData *pCurrentNPCInfo = houseNpcs[currentHouseNpc].npc;
    topic = selectableNPCTopic(topic, pCurrentNPCInfo);

    if (topic >= DIALOGUE_SCRIPTED_LINE_1 && topic <= DIALOGUE_SCRIPTED_LINE_6) {
        DialogueId newTopic = handleScriptedNPCTopicSelection(topic, pCurrentNPCInfo, window_SpeakInHouse.get());

        if (newTopic != DIALOGUE_MAIN) {
            window_SpeakInHouse->setCurrentDialogue(DIALOGUE_OTHER);
            window_SpeakInHouse->reinitDialogueWindow();
            window_SpeakInHouse->initializeNPCDialogueButtons(listNPCDialogueOptions(newTopic));
        }
        BackToHouseMenu();
        return;
    }

    if (topic == DIALOGUE_13_hiring_related) {
        current_npc_text = BuildDialogueString(pNPCStats->pProfessions[pCurrentNPCInfo->profession].pJoinText,
                                               pParty->activeCharacterIndex(), pCurrentNPCInfo);
        NPCHireableDialogPrepare();
        dialogue_show_profession_details = false;
        BackToHouseMenu();
        return;
    }

    selectSpecialNPCTopicSelection(topic, pCurrentNPCInfo, window_SpeakInHouse.get());

    if (topic != DIALOGUE_HIRE_FIRE) {
        if (topic == DIALOGUE_PROFESSION_DETAILS) {
            if (dialogue_show_profession_details) {
                current_npc_text = BuildDialogueString(pNPCStats->pProfessions[pCurrentNPCInfo->profession].pBenefits,
                                                       pParty->activeCharacterIndex(), pCurrentNPCInfo);
            } else {
                current_npc_text = BuildDialogueString(pNPCStats->pProfessions[pCurrentNPCInfo->profession].pJoinText,
                                                       pParty->activeCharacterIndex(), pCurrentNPCInfo);
            }
        }
        BackToHouseMenu();
        return;
    }

    if (!pCurrentNPCInfo->Hired()) {
        current_npc_text = BuildDialogueString(pNPCStats->pProfessions[pCurrentNPCInfo->profession].pJoinText,
                                               pParty->activeCharacterIndex(), pCurrentNPCInfo);
        BackToHouseMenu();
        return;
    }

    prepareHouse(window_SpeakInHouse->houseId());
    BackToHouseMenu();
}

/**
 * Picks whom the party talks to in the house, and shows their topics, or for a way into another map, the question
 * whether to go.
 *
 * @param npc                           Index in `houseNpcs` of whom to talk to.
 * @offset 0x4B4224
 */
static void pickHouseSpeaker(int npc) {
    currentHouseNpc = npc;
    if (houseNpcs[npc].type == HOUSE_TRANSITION) {
        pDialogueWindow = std::make_unique<GUIWindow_HouseTransition>(houseNpcs[npc].label);
    } else {
        window_SpeakInHouse->setCurrentDialogue(DIALOGUE_MAIN);
        window_SpeakInHouse->reinitDialogueWindow();
        if (houseNpcs[npc].type == HOUSE_PROPRIETOR) {
            window_SpeakInHouse->initializeProprietorDialogue();
        } else {
            window_SpeakInHouse->initializeNPCDialogue(npc);
        }
    }
}

void GUIWindow_House::selectProprietorDialogueOption(DialogueId option) {
    if (!_dialogue->options().isEnabled())
        return;

    pParty->placeHeldItemInInventoryOrDrop();

    houseDialogueOptionSelected(option);
    reinitDialogueWindow();
    initializeProprietorDialogue();
}

bool houseDialogueGoBack() {
    deferredCalls().clearInput();
    current_npc_text.clear();
    pParty->placeHeldItemInInventoryOrDrop();

    if (currentHouseNpc == -1)
        return false;

    if (window_SpeakInHouse->currentDialogue() == DIALOGUE_OTHER) {
        pickHouseSpeaker(currentHouseNpc);
        BackToHouseMenu();
        return true;
    }

    if (window_SpeakInHouse->currentDialogue() == DIALOGUE_NULL ||
        window_SpeakInHouse->currentDialogue() == DIALOGUE_MAIN) {
        currentHouseNpc = -1;
        window_SpeakInHouse->updateDialogueOnEscape();
        // we are in the middle of the update windows loop, so we need to delay closing the dialogue window until the end of the frame
        if (pDialogueWindow) {
            pDialogueWindow->defer([] { pDialogueWindow = nullptr; }, DEFERRED_CALL_INPUT);
        }

        if (houseNpcs.size() == 1)
            return false;

        BackToHouseMenu();
        return true;
    }

    window_SpeakInHouse->updateDialogueOnEscape();
    window_SpeakInHouse->reinitDialogueWindow();
    window_SpeakInHouse->initializeProprietorDialogue();

    return true;
}

void houseDialogueGoBackToTop() {
    while (houseDialogueGoBack()) {}
}

static bool isTransitionPicked() {
    return currentHouseNpc != -1 && houseNpcs[currentHouseNpc].type == HOUSE_TRANSITION;
}

static bool isProprietorPicked() {
    return currentHouseNpc != -1 && houseNpcs[currentHouseNpc].type == HOUSE_PROPRIETOR;
}

static void confirmHouseTransition() {
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    autoSave();
    MapDestination destination(houseNpcs[currentHouseNpc].targetMapID, MAP_START_POINT_PARTY);
    engineFlags |= ENGINE_SKIP_NEXT_WORLD_UPDATE;
    uGameState = GAME_STATE_CHANGE_LOCATION;
    // v53 = buildingTable_minus1_::30[26 * (unsigned
    // int)ptr_507BC0->ptr_1C];
    uint16_t v53 = std::to_underlying(houseTable[window_SpeakInHouse->houseId()]._quest_bit); // TODO(captainurist): what's going on here?
    if (v53 < 0) {
        int v54 = std::abs(v53) - 1;
        destination = MapDestination(houseNpcs[currentHouseNpc].targetMapID,
                                     PartyPlacement(Vec3f(teleportX[v54], teleportY[v54], teleportZ[v54]), teleportYaw[v54], 0, 0));
    }
    engine->_pendingTransition = destination;
    houseDialogueGoBack();
    GUIWindow_House *house = window_SpeakInHouse.get();
    house->defer([house] { house->escape(); }, DEFERRED_CALL_INPUT); // TODO(captainurist): MM6 data gets here. This Escape should play no click.
}

static void goBackInHouse() {
    back_to_game();
    deferredCalls().clearInput();
    PlayButtonClickSound();
    if (uGameState == GAME_STATE_CHANGE_LOCATION) {
        houseDialogueGoBackToTop();
    } else {
        if (houseDialogueGoBack())
            return;
    }
    window_SpeakInHouse->playHouseGoodbyeSpeech();
    pAudioPlayer->playHouseSound(SOUND_WoodDoorClosing, false);
    pMediaPlayer->Unload();

    onEscape();
}

void createHouseUI(HouseId houseId) {
    switch (houseTable[houseId].uType) {
      case HOUSE_TYPE_FIRE_GUILD:
      case HOUSE_TYPE_AIR_GUILD:
      case HOUSE_TYPE_WATER_GUILD:
      case HOUSE_TYPE_EARTH_GUILD:
      case HOUSE_TYPE_SPIRIT_GUILD:
      case HOUSE_TYPE_MIND_GUILD:
      case HOUSE_TYPE_BODY_GUILD:
      case HOUSE_TYPE_LIGHT_GUILD:
      case HOUSE_TYPE_DARK_GUILD:
      case HOUSE_TYPE_ELEMENTAL_GUILD:
      case HOUSE_TYPE_SELF_GUILD:
      case HOUSE_TYPE_MIRRORED_PATH_GUILD:
        window_SpeakInHouse = std::make_unique<GUIWindow_MagicGuild>(houseId);
        break;
      case HOUSE_TYPE_BANK:
        window_SpeakInHouse = std::make_unique<GUIWindow_Bank>(houseId);
        break;
      case HOUSE_TYPE_TEMPLE:
        window_SpeakInHouse = std::make_unique<GUIWindow_Temple>(houseId);
        break;
      case HOUSE_TYPE_TAVERN:
        window_SpeakInHouse = std::make_unique<GUIWindow_Tavern>(houseId);
        break;
      case HOUSE_TYPE_TRAINING_GROUND:
        window_SpeakInHouse = std::make_unique<GUIWindow_Training>(houseId);
        break;
      case HOUSE_TYPE_STABLE:
      case HOUSE_TYPE_BOAT:
        window_SpeakInHouse = std::make_unique<GUIWindow_Transport>(houseId);
        break;
      case HOUSE_TYPE_TOWN_HALL:
        window_SpeakInHouse = std::make_unique<GUIWindow_TownHall>(houseId);
        break;
      case HOUSE_TYPE_JAIL:
        window_SpeakInHouse = std::make_unique<GUIWindow_Jail>(houseId);
        break;
      case HOUSE_TYPE_MERCENARY_GUILD:
        window_SpeakInHouse = std::make_unique<GUIWindow_MercenaryGuild>(houseId);
        break;
      case HOUSE_TYPE_WEAPON_SHOP:
        window_SpeakInHouse = std::make_unique<GUIWindow_WeaponShop>(houseId);
        break;
      case HOUSE_TYPE_ARMOR_SHOP:
        window_SpeakInHouse = std::make_unique<GUIWindow_ArmorShop>(houseId);
        break;
      case HOUSE_TYPE_MAGIC_SHOP:
        window_SpeakInHouse = std::make_unique<GUIWindow_MagicShop>(houseId);
        break;
      case HOUSE_TYPE_ALCHEMY_SHOP:
        window_SpeakInHouse = std::make_unique<GUIWindow_AlchemyShop>(houseId);
        break;
      default:
        window_SpeakInHouse = std::make_unique<GUIWindow_House>(houseId);
        break;
    }

    if (houseNpcs.size() == 1)
        pickHouseSpeaker(0);
}

void BackToHouseMenu() {
    // Dead since #840, the crash this block caused in MM7 - id 165 is MM6's High Council but MM7's Master
    // Guild of Body in Erathia. It rebuilt house 165's window on a return to the menu with no movie playing.
    // Four things in it no longer compile, so MM6 will need more than flipping the #if.
#if 0
    if (window_SpeakInHouse && window_SpeakInHouse->houseId() == 165 &&
        !pMovie_Track) {
        GameOverNoSound = true;
        houseDialogueGoBack();
        window_SpeakInHouse->Release();
        pParty->uFlags &= 0xFFFFFFFD;
        if (enterHouse(HOUSE_BODY_GUILD_MASTER_ERATHIA)) {
            pAudioPlayer->playUISound(SOUND_Invalid);
            createHouseUI(HOUSE_BODY_GUILD_MASTER_ERATHIA);
        }
        GameOverNoSound = false;
    }
#endif
}

static SoundId houseSoundId(int roomSoundId, HouseSoundType type) {
    return SoundId(30000 + 100 * roomSoundId + std::to_underlying(type));
}

void playHouseSound(HouseId houseID, HouseSoundType type) {
    if (houseID != HOUSE_INVALID && pAnimatedRooms[houseTable[houseID].uAnimationID].uRoomSoundId) {
        int roomSoundId = pAnimatedRooms[houseTable[houseID].uAnimationID].uRoomSoundId;
        pAudioPlayer->playHouseSound(houseSoundId(roomSoundId, type), true);
    }
}

int64_t houseSoundLengthMs(HouseId houseId, HouseSoundType type) {
    int roomSoundId = pAnimatedRooms[houseTable[houseId].uAnimationID].uRoomSoundId;
    if (!roomSoundId)
        return 0;
    return static_cast<int64_t>(std::ceil(pAudioPlayer->getSoundLength(houseSoundId(roomSoundId, type)) * 1000));
}

void GUIWindow_House::houseNPCDialogue() {
    if (houseNpcs[currentHouseNpc].type == HOUSE_TRANSITION) {
        MapId id = houseNpcs[currentHouseNpc].targetMapID;
        _title.setText(pMapTable->pInfos[id].name);
        _title.setVisible(true);
        if (pTransitionStrings[std::to_underlying(id)].empty()) { // TODO(captainurist): this is a weird access into pTransitionStrings, investigate & add docs
            showColumnMessage(localization->format(LSTR_ENTER_S, pMapTable->pInfos[id].name), colorTable.White, COLUMN_MESSAGE_NOTICE, assets->pFontCreate.get());
            return;
        }
        showColumnMessage(pTransitionStrings[std::to_underlying(id)], colorTable.White, COLUMN_MESSAGE_NOTICE, assets->pFontCreate.get());
        return;
    }

    NPCData *pNPC = houseNpcs[currentHouseNpc].npc;
    showNpcHouseNameAndTitle(pNPC);
    showNpcHouseGreetingMessage(pNPC);
    showNpcHouseDialogueOptions(pNPC);
    showSpokenText(current_npc_text);
}

void GUIWindow_House::showNpcHouseNameAndTitle(NPCData *npcData) {
    _speakerName.setText(NameAndTitle(npcData));
    _speakerName.setVisible(true);
}

void GUIWindow_House::showNpcHouseGreetingMessage(NPCData *npcData) {
    if (houseNpcs[0].type != HOUSE_PROPRIETOR) {
        if (current_npc_text.length() == 0 && _currentDialogue == DIALOGUE_MAIN) {
            if (npcData->greetingIndex) {
                if (npcData->flags & NPC_GREETED_SECOND) {
                    showSpokenText(pNPCStats->pNPCGreetings[npcData->greetingIndex].pGreeting2);
                } else {
                    showSpokenText(pNPCStats->pNPCGreetings[npcData->greetingIndex].pGreeting1);
                }
            }
        }
    }
}

void GUIWindow_House::showNpcHouseDialogueOptions(NPCData *npcData) {
    if (!_dialogue)
        return;

    const DialogueOptionList &options = _dialogue->options();
    std::vector<std::string> optionsText;
    for (int i = 0; i < options.size(); ++i)
        optionsText.push_back(npcDialogueOptionString(options.topic(i), npcData));

    if (optionsText.size())
        showOptions(optionsText, colorTable.Sunflower);
}

void GUIWindow_House::reinitDialogueWindow() {
    openDialogue().sHint = "";
}

GUIWindow_HouseDialogue &GUIWindow_House::openDialogue() {
    if (!_dialogue) {
        auto dialogue = std::make_unique<GUIWindow_HouseDialogue>();
        _dialogue = dialogue.get();
        pDialogueWindow = std::move(dialogue);
        _dialogue->options().topicClicked().connect(this, [this](DialogueId topic) {
            assert(currentHouseNpc != -1);
            if (isProprietorPicked()) {
                selectProprietorDialogueOption(topic);
            } else {
                selectHouseNPCDialogueOption(topic); // The call can destroy this window.
            }
        });
    }
    _dialogue->clearTopics();
    return *_dialogue;
}

void GUIWindow_House::forgetDialogue(GUIWindow_HouseDialogue *dialogue) {
    if (_dialogue == dialogue)
        _dialogue = nullptr;
}

bool GUIWindow_House::checkIfPlayerCanInteract() {
    if (!pParty->hasActiveCharacter())  // to avoid access zeroeleement
        return false;

    // Do nothing if no current conversation exist
    if (!_dialogue || pParty->activeCharacter().CanAct())
        return true;

    std::string str = localization->format(LSTR_S_IS_IN_NO_CONDITION_TO_S, pParty->activeCharacter().name, localization->str(LSTR_DO_ANYTHING));
    showColumnMessage(str, ui_house_player_cant_interact_color);
    return false;
}

// TODO(Nik-RE-dev): maybe need to unify currentColor for all dialogue
void GUIWindow_House::showOptions(const std::vector<std::string> &optionsText, Color currentColor, int topOptionShift, DialogueOptionSpacing spacing) {
    if (!_dialogue)
        return;

    assert(optionsText.empty() || _dialogue->options().isEnabled());
    _dialogue->options().update(optionsText, {.color = colorTable.White, .currentColor = currentColor, .textAsHint = houseNpcs[currentHouseNpc].type == HOUSE_NPC},
                                spacing, topOptionShift);
}

bool GUIWindow_House::canPickTopic() const {
    return pParty->hasActiveCharacter() && pParty->activeCharacter().CanAct();
}

bool GUIWindow_House::isTopicOffered(DialogueId topic) const {
    if (!IsSkillLearningDialogue(topic))
        return true;
    if (!pParty->hasActiveCharacter())
        return false;
    const Character &character = pParty->activeCharacter();
    Skill skill = GetLearningDialogueSkill(topic);
    return skillMaxMasteryPerClass[character.classType][skill] != MASTERY_NONE && !character.pActiveSkills[skill];
}

void GUIWindow_House::updateTopics() {
    if (!_dialogue || currentHouseNpc == -1)
        return;

    bool proprietor = isProprietorPicked();
    DialogueOptionList &options = _dialogue->options();
    for (int i = 0; i < options.size(); i++) {
        DialogueId topic = options.topic(i);
        options.setOptionShown(i, proprietor ? isTopicOffered(topic) : !npcDialogueOptionString(topic, houseNpcs[currentHouseNpc].npc).empty());
    }

    bool shown = !proprietor || canPickTopic();
    if (shown != options.isEnabled())
        _dialogue->setTopicsShown(shown);
}

void GUIWindow_House::showColumnLine(int y, std::string_view text, Color color) {
    assert(_shownLines < _lines.size());
    Label &line = _lines[_shownLines++];
    line.setText(std::string(text));
    line.setColor(color);
    line.setVisible(true);
    columnBody().moveChild(&line, {16, y});
}

void GUIWindow_House::showColumnInput() {
    const std::string &text = keyboardInputHandler->GetTextInput();
    _input.setText(text);
    _input.setVisible(true);
    _cursor.setVisible(platform->tickCount() % 1000 > 500);
    columnBody().moveChild(&_cursor, {16 + (SIDE_TEXT_BOX_WIDTH + assets->pFontArrus->GetLineWidth(text)) / 2, 185}); // Right after the centered number.
}

void GUIWindow_House::showColumnMessage(std::string_view text, Color color, ColumnMessageBox box, GUIFont *font) {
    static constexpr IndexedArray<std::pair<int, int>, COLUMN_MESSAGE_NOTICE, COLUMN_MESSAGE_WHOLE_COLUMN> boxes = {
        {COLUMN_MESSAGE_NOTICE, {101, 212}},
        {COLUMN_MESSAGE_REPLY, {138, 174}},
        {COLUMN_MESSAGE_WHOLE_COLUMN, {18, 310}}
    };
    auto [top, height] = boxes[box];
    _message.setFont(font ? font : assets->pFontArrus.get());
    _message.setText(std::string(text));
    _message.setColor(color);
    _message.setFixedHeight(height);
    _message.setVisible(true);
    columnBody().moveChild(&_message, {16, top});
}

void GUIWindow_House::showSpokenText(std::string_view text) {
    if (!text.empty())
        _panel.setText(std::string(text));
}

void GUIWindow_House::setCoveringScene(std::optional<Sizei> size) {
    view().setSize(size.value_or(VIEW_OPENING_SIZE));
    _scene.setSize(size.value_or(VIEW_OPENING_SIZE));
    _movie.setVisible(!size);
    _viewButton.setVisible(!size);
    _panel.setVisible(!size);
}

void GUIWindow_House::hideFrameContent() {
    _title.setVisible(false);
    for (Label &label : _portraitNames)
        label.setVisible(false);
    _speakerName.setVisible(false);
    for (Label &line : _lines)
        line.setVisible(false);
    _shownLines = 0;
    _input.setVisible(false);
    _cursor.setVisible(false);
    _message.setVisible(false);
    _panel.setText({});
    hideSceneContent();
}

void GUIWindow_House::showItemPopup() {}

void GUIWindow_House::houseDialogManager() {
    assert(window_SpeakInHouse != nullptr);

    hideFrameContent();
    bool transition = isTransitionPicked();
    _exit.setVisible(!transition);
    _viewButton.setSize(transition ? VIEW_OPENING_SIZE : Sizei(450, 320));
    _viewButton.setHint(transition ? houseNpcs[currentHouseNpc].label : std::string());
    _viewButton.setEnabled(pDialogueWindow != nullptr);

    if (!transition && !houseTable[houseId()].name.empty() && current_screen_type != SCREEN_SHOP_INVENTORY) {
        _title.setText(houseTable[houseId()].name);
        _title.setVisible(true);
    }

    bool choosing = currentHouseNpc == -1; // Either the house has nobody in it, or the party picks who to talk to.
    for (int i = 0; i < _portraits.size(); ++i) {
        _portraits[i].setVisible(choosing && i < houseNpcs.size());
        if (!_portraits[i].isVisible())
            continue;
        _portraits[i].setPortrait(houseNpcs[i].icon);
        _portraits[i].button().setHint(houseNpcs[i].label);
        Pointi pos = {pNPCPortraits_x[houseNpcs.size() - 1][i], pNPCPortraits_y[houseNpcs.size() - 1][i]};
        columnBody().moveChild(&_portraits[i], pos - Pointi(468 + 4, 4));
    }
    _speaker.setVisible(!choosing);

    if (choosing) {
        if (buildingType() == HOUSE_TYPE_JAIL) {
            houseSpecificDialogue();
            return;
        }
        showSpokenText(current_npc_text);

        for (int i = 0; i < houseNpcs.size() && houseNpcs.size() < 4; ++i) {
            int yPos = 0;
            switch (houseNpcs[i].type) {
              case HOUSE_TRANSITION:
                _portraitNames[i].setText(pMapTable->pInfos[houseNpcs[i].targetMapID].name);
                yPos = 94 * i + SIDE_TEXT_BOX_POS_Y;
                break;
              case HOUSE_PROPRIETOR:
                _portraitNames[i].setText(houseTable[houseId()].pProprieterTitle);
                yPos = SIDE_TEXT_BOX_POS_Y;
                break;
              case HOUSE_NPC:
                _portraitNames[i].setText(houseNpcs[i].npc->name);
                yPos = pNPCPortraits_y[houseNpcs.size() - 1][i] + houseNpcs[i].icon->height() + 2;
                break;
            }
            _portraitNames[i].setVisible(true);
            columnBody().moveChild(&_portraitNames[i], {16, yPos});
        }
        return;
    }

    _speaker.setPortrait(houseNpcs[currentHouseNpc].icon);
    if (current_screen_type == SCREEN_SHOP_INVENTORY)
        return;
    if (currentHouseNpc || houseNpcs[0].type != HOUSE_PROPRIETOR) {
        // Dialogue with NPC in house
        houseNPCDialogue();
    } else {
        _speakerName.setText(NameAndTitle(houseTable[houseId()].pProprieterName, houseTable[houseId()].pProprieterTitle));
        _speakerName.setVisible(true);
        houseSpecificDialogue();
    }
}

void GUIWindow_House::initializeProprietorDialogue() {
    if (!_dialogue)
        return;

    std::vector<DialogueId> optionList = listDialogueOptions();

    _dialogue->setTopics(optionList, HOUSE_PROPRIETOR);
    updateTopics();
}

void GUIWindow_House::initializeNPCDialogue(int npc) {
    if (!_dialogue)
        return;

    initializeNPCDialogueButtons(prepareScriptedNPCDialogueTopics(houseNpcs[npc].npc));
}

void GUIWindow_House::initializeNPCDialogueButtons(std::vector<DialogueId> optionList) {
    _dialogue->setTopics(optionList, HOUSE_NPC);
    updateTopics();
}

void GUIWindow_House::learnSkillsDialogue(Color currentColor) {
    if (!checkIfPlayerCanInteract())
        return;

    bool haveLearnableSkills = false;
    std::vector<std::string> optionsText;
    int cost = PriceCalculator::skillLearningCostForPlayer(&pParty->activeCharacter(), houseTable[houseId()]);
    const DialogueOptionList &options = _dialogue->options();
    for (int i = 0; i < options.size(); i++) {
        optionsText.push_back(localization->skillName(GetLearningDialogueSkill(options.topic(i))));
        haveLearnableSkills |= options.isOptionShown(i);
    }

    if (!haveLearnableSkills) {
        Character &player = pParty->activeCharacter();
        std::string str = localization->format(LSTR_SEEK_KNOWLEDGE_ELSEWHERE_S_THE_S, player.name, localization->className(player.classType));
        str = str + "\n \n" + localization->str(LSTR_I_CAN_OFFER_YOU_NOTHING_FURTHER);
        showColumnMessage(str, colorTable.PaleCanary, COLUMN_MESSAGE_REPLY);
    } else {
        showColumnLine(146, localization->format(LSTR_SKILL_COST_LU, cost), colorTable.White);
    }

    showOptions(optionsText, currentColor, 18);
}

void GUIWindow_House::learnSelectedSkill(Skill skill) {
    int pPrice = PriceCalculator::skillLearningCostForPlayer(&pParty->activeCharacter(), houseTable[houseId()]);
    if (skillMaxMasteryPerClass[pParty->activeCharacter().classType][skill] != MASTERY_NONE) {
        if (!pParty->activeCharacter().pActiveSkills[skill]) {
            if (pParty->GetGold() < pPrice) {
                engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
                if (buildingType() == HOUSE_TYPE_TRAINING_GROUND) {
                    playHouseSound(houseId(), HOUSE_SOUND_TRAINING_NOT_ENOUGH_GOLD);
                } else if (buildingType() == HOUSE_TYPE_TAVERN) {
                    playHouseSound(houseId(), HOUSE_SOUND_TAVERN_NOT_ENOUGH_GOLD);
                } else {
                    playHouseSound(houseId(), HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD);
                }
            } else {
                pParty->TakeGold(pPrice);
                _transactionPerformed = true;
                pParty->activeCharacter().pActiveSkills[skill] = CombinedSkillValue::novice();
                pParty->activeCharacter().playReaction(SPEECH_SKILL_LEARNED);
            }
        }
    }
    defer([this] { goBack(); }, DEFERRED_CALL_INPUT);
}

GUIWindow_House::GUIWindow_House(HouseId houseId) : GameScreenOverlay(WINDOW_HOUSE_INTERIOR, CHARACTERS_ACTIVE), _houseId(houseId) {
    gameTimer->setPaused(true);  // pause timer so not attacked

    current_screen_type = SCREEN_HOUSE;
    if (buildingType() >= HOUSE_TYPE_WEAPON_SHOP && buildingType() <= HOUSE_TYPE_MIRRORED_PATH_GUILD)
        _shopBackground = assets->getIcon(shopBackgroundNames[buildingType()]);

    view().setSize(VIEW_OPENING_SIZE);
    setViewFrameStyle(VIEW_FRAME_STONE);
    setHidesWorld(true);
    view().addChild(&_movie, {0, 0});
    _viewButton.clicked().connect(this, [this] {
        if (isTransitionPicked()) {
            confirmHouseTransition();
        } else {
            houseScreenClick();
        }
    });
    _viewButton.setSize({450, 320});
    view().addChild(&_viewButton, {0, 0});
    _scene.setBackgroundTransparentForMouseEvents(true);
    _scene.setSize(VIEW_OPENING_SIZE);
    view().addChild(&_scene, {0, 0});
    view().addChild(&_panel, Recti(Pointi(0, 0), VIEW_OPENING_SIZE));

    showColumnTablet();

    GUIFont *create = assets->pFontCreate.get();
    _title.setFont(create);
    _title.setColor(colorTable.White);
    _title.setFixedWidth(132);
    _title.setFixedHeight(2 * create->GetHeight());
    columnTop().addChild(&_title, {22, 4});

    for (int i = 0; i < _portraits.size(); ++i) {
        Button &button = _portraits[i].button();
        button.setId(fmt::format("House_Npc{}", i));
        button.clicked().connect(this, [i] { pickHouseSpeaker(i); });
        columnBody().addChild(&_portraits[i], {0, 0});
        _portraitNames[i].setFont(create);
        _portraitNames[i].setColor(colorTable.EasternBlue);
        _portraitNames[i].setFixedWidth(146);
        columnBody().addChild(&_portraitNames[i], {16, 0});
    }
    _speaker.button().setEnabled(false);
    columnTop().addChild(&_speaker, {pNPCPortraits_x[0][0] - 468 - 4, pNPCPortraits_y[0][0] - 4});
    _speakerName.setFont(create);
    _speakerName.setColor(colorTable.EasternBlue);
    _speakerName.setFixedWidth(146);
    columnTop().addChild(&_speakerName, {16, SIDE_TEXT_BOX_POS_Y});

    for (Label &line : _lines) {
        line.setFont(assets->pFontArrus.get());
        line.setFixedWidth(SIDE_TEXT_BOX_WIDTH);
        columnBody().addChild(&line, {16, 0});
    }
    _input.setFont(assets->pFontArrus.get());
    _input.setColor(colorTable.White);
    _input.setFixedWidth(SIDE_TEXT_BOX_WIDTH);
    columnBody().addChild(&_input, {16, 186});
    _cursor.setFont(assets->pFontArrus.get());
    _cursor.setColor(colorTable.White);
    _cursor.setText("_");
    columnBody().addChild(&_cursor, {16, 185});
    _message.setFixedWidth(SIDE_TEXT_BOX_WIDTH);
    columnBody().addChild(&_message, {16, 0});
    for (Label *label : std::initializer_list<Label *>{&_title, &_speakerName, &_input, &_message, &_lines[0], &_lines[1], &_lines[2],
                                                       &_portraitNames[0], &_portraitNames[1], &_portraitNames[2], &_portraitNames[3],
                                                       &_portraitNames[4], &_portraitNames[5]}) {
        label->setWordWrap(true);
        label->setAlignment(LABEL_ALIGN_CENTER);
    }

    _exit.setId("House_Exit");
    _exit.clicked().connect(this, [this] { escape(); });
    _exit.setImage(ui_exit_cancel_button_background);
    _exit.setHint(std::string(localization->str(LSTR_EXIT_BUILDING)));
    columnBottom().addChild(&_exit, {3, 93});
}

void GUIWindow_House::Update() {
    if (!window_SpeakInHouse)
        return;
    updateTopics(); // Another character can be the active one since the last frame, or a potion could wake or heal this one.
    houseDialogManager();
    GameScreenOverlay::Update();
    if (!isShop(houseId()))
        return;
    if (pParty->PartyTimes.shopBanTimes[houseId()] <= pParty->GetPlayingTime()) {
        pParty->PartyTimes.shopBanTimes[houseId()] = Time();
        return;
    }
    defer([this] { goBack(); }, DEFERRED_CALL_INPUT);  // banned from shop so leaving
}

void GUIWindow_House::escape() {
    goBack();
}

void GUIWindow_House::goBack() {
    goBackInHouse(); // Can destroy this window.
}

GUIWindow_House::~GUIWindow_House() {
    keyboardInputHandler->EndTextInput(this); // Banks and town halls ask for a gold amount.
    engine->_statusBar->clearForced(); // The prompt the last frame set would show on the next one.

    houseNpcs.clear();

    if (engine->config->settings.FlipOnExit.value()) {
        pParty->_viewYaw = (TrigLUT.uIntegerDoublePi - 1) & (TrigLUT.uIntegerPi + pParty->_viewYaw);
        pCamera3D->_viewYaw = pParty->_viewYaw;
    }
}

GUIWindow_HouseDialogue::GUIWindow_HouseDialogue() : GameScreenOverlay(WINDOW_DIALOGUE, CHARACTERS_ACTIVE) {
    columnBody().addChild(&_options, {0, 0});
}

GUIWindow_HouseDialogue::~GUIWindow_HouseDialogue() {
    if (window_SpeakInHouse)
        window_SpeakInHouse->forgetDialogue(this);
}

void GUIWindow_HouseDialogue::escape() {
    window_SpeakInHouse->escape(); // Can destroy this window.
}

void GUIWindow_HouseDialogue::setTopics(const std::vector<DialogueId> &topics, HouseNpcType speaker) {
    _options.setOptions(speaker == HOUSE_PROPRIETOR ? "HouseDialogue_Option" : "HouseNpcDialogue_Option", topics);
    setTopicsShown(true);
}

void GUIWindow_HouseDialogue::setTopicsShown(bool shown) {
    _options.setVisible(shown);
    _options.setEnabled(shown); // A widget that stops taking input gives up the focus.
    if (shown)
        _options.setFocus();
}

void GUIWindow_HouseDialogue::clearTopics() {
    _options.setOptions({}, {});
}

GUIWindow_HouseTransition::GUIWindow_HouseTransition(std::string_view hint) : GameScreenOverlay(WINDOW_DIALOGUE, CHARACTERS_ACTIVE) {
    _no.setId("HouseTransition_No");
    _no.clicked().connect(this, [this] { escape(); });
    _no.setAction(INPUT_ACTION_TRANSITION_NO);
    _no.setHint(std::string(localization->str(LSTR_CANCEL)));
    _no.setSize({75, 33});
    _no.setImage(dialogue_ui_x_x_u, {0, 6});
    _yes.setId("HouseTransition_Yes");
    _yes.clicked().connect(this, [] { confirmHouseTransition(); });
    _yes.setActions({INPUT_ACTION_TRANSITION_YES, INPUT_ACTION_INTERACT});
    _yes.setHint(std::string(hint));
    _yes.setSize({75, 33});
    _yes.setImage(dialogue_ui_x_ok_u, {0, 6});
    columnBottom().addChild(&_yes, {8, 93});
    columnBottom().addChild(&_no, {88, 93});

    _portrait.clicked().connect(this, [] { confirmHouseTransition(); });
    _portrait.setHint(std::string(hint));
    _portrait.setSize({63, 73});
    columnTop().addChild(&_portrait, {pNPCPortraits_x[0][0] - 468, pNPCPortraits_y[0][0]});
}

GUIWindow_HouseTransition::~GUIWindow_HouseTransition() = default;

void GUIWindow_HouseTransition::escape() {
    window_SpeakInHouse->escape(); // Destroys this window.
}

void GUIWindow_House::houseDialogueOptionSelected(DialogueId option) {
    _currentDialogue = option;
}

void GUIWindow_House::houseSpecificDialogue() {
    // Nothing
}

std::vector<DialogueId> GUIWindow_House::listDialogueOptions() {
    return {};
}

void GUIWindow_House::updateDialogueOnEscape() {
    if (_currentDialogue == DIALOGUE_MAIN) {
        _currentDialogue = DIALOGUE_NULL;
        return;
    }
    _currentDialogue = DIALOGUE_MAIN;
}

void GUIWindow_House::houseScreenClick() {
    // Nothing to do by default
}

void GUIWindow_House::playHouseGoodbyeSpeech() {
    // No speech by default
}
