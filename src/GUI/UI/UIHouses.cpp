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
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Gui.h"

#include "Io/KeyboardInputHandler.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

#include "Utility/Math/TrigLut.h"

std::shared_ptr<GraphicsImage> _591428_endcap;

std::vector<HouseNpcDesc> houseNpcs;
int currentHouseNpc;

static constexpr std::string_view NPC_TOPIC_ID_PREFIX = "HouseNpcDialogue_Option";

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
}

bool enterHouse(HouseId uHouseID) {
    engine->_statusBar->clearAll();

    if (uHouseID == HOUSE_THRONEROOM_WIN_GOOD || uHouseID == HOUSE_THRONEROOM_WIN_EVIL) {
        showGameOverWindow();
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
        desc.name = houseTable[house].pProprieterTitle;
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
                desc.name = pNPCStats->pNPCData[i].name;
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
            desc.name = pMapTable->pInfos[id].name;
            desc.icon = assets->getIcon(pHouse_ExitPictures[static_cast<int>(id)]);
            desc.targetMapID = id;

            houseNpcs.push_back(desc);
        }
    }
}

static bool isTransitionPicked() {
    return currentHouseNpc != -1 && houseNpcs[currentHouseNpc].type == HOUSE_TRANSITION;
}

static bool isProprietorPicked() {
    return currentHouseNpc != -1 && houseNpcs[currentHouseNpc].type == HOUSE_PROPRIETOR;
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

    window_SpeakInHouse->openFirstPage();
}

void BackToHouseMenu() {
    // Dead since #840, the crash this block caused in MM7 - id 165 is MM6's High Council but MM7's Master
    // Guild of Body in Erathia. It rebuilt house 165's window on a return to the menu with no movie playing.
    // Four things in it no longer compile, so MM6 will need more than flipping the #if.
#if 0
    if (window_SpeakInHouse && window_SpeakInHouse->houseId() == 165 &&
        !pMovie_Track) {
        GameOverNoSound = true;
        window_SpeakInHouse->goBackToFirstPage();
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

void GUIWindow_House::openFirstPage() {
    assert(_pages.empty());
    currentHouseNpc = -1;
    openPage(DIALOGUE_NULL);
    if (houseNpcs.size() == 1)
        pickSpeaker(0);
    if (picksActiveCharacter()) {
        _frameTimer.timeout().connect(this, &GUIWindow_House::pickActiveCharacter);
        _frameTimer.start(0_ticks, 0_ticks); // Every frame, a potion can take the active character's turn.
    }
}

void GUIWindow_House::pickSpeaker(int speaker) {
    currentHouseNpc = speaker;
    pickActiveCharacter();
    openPage(isTransitionPicked() ? DIALOGUE_NULL : DIALOGUE_MAIN);
}

HousePage *GUIWindow_House::openPage(DialogueId dialogue) {
    HousePage *page = _pages.emplace_back(std::make_unique<HousePage>(dialogue)).get();
    _pageStack->addChild(page);
    _pageStack->setModal(page, true);
    _pageStack->setOpaque(page, true); // Shown in place of the ones under it.

    const HouseData &house = houseTable[houseId()];
    page->title()->setText(house.name);
    if (currentHouseNpc == -1) {
        buildPage(page);
        pageChanged();
        return page;
    }

    const HouseNpcDesc &speaker = houseNpcs[currentHouseNpc];
    page->setPortrait(speaker.icon);
    switch (speaker.type) {
      case HOUSE_PROPRIETOR:
        page->name()->setText(NameAndTitle(house.pProprieterName, house.pProprieterTitle));
        buildPage(page);
        break;
      case HOUSE_NPC:
        page->name()->setText(NameAndTitle(speaker.npc));
        addTopics(page, dialogue == DIALOGUE_MAIN ? prepareScriptedNPCDialogueTopics(speaker.npc) : std::vector<DialogueId>(), colorTable.Sunflower);
        break;
      case HOUSE_TRANSITION:
        page->title()->setText(speaker.name);
        page->portraitButton()->setEnabled(true);
        page->portraitButton()->setHint(speaker.label);
        page->portraitButton()->clicked().connect(this, &GUIWindow_House::confirmTransition);
        // TODO(captainurist): this is a weird access into pTransitionStrings, investigate & add docs
        std::string question = pTransitionStrings[std::to_underlying(speaker.targetMapID)];
        page->addText([question = question.empty() ? speaker.label : question] { return question; }, colorTable.White, assets->pFontCreate.get());
        break;
    }
    pageChanged();
    return page;
}

void GUIWindow_House::closePage() {
    std::unique_ptr<HousePage> page = std::move(_pages.back());
    _pages.pop_back();
    takeOut(page.get());
    gui()->deleteLater(std::move(page));
}

void GUIWindow_House::pageChanged() {
    bool transition = isTransitionPicked();
    _exit.setVisible(!transition);
    _answers.setVisible(transition);
    _viewButton.setFixedSize(transition ? VIEW_OPENING_SIZE : Sizei(450, 320));
    _viewButton.setEnabled(currentHouseNpc != -1);
    for (Button *button : {&_viewButton, _answers.yes()})
        button->setHint(transition ? houseNpcs[currentHouseNpc].label : std::string());
}

void GUIWindow_House::openNpcTopics(const std::vector<DialogueId> &topics) {
    if (currentDialogue() == DIALOGUE_OTHER)
        closePage();
    openPage(DIALOGUE_OTHER)->topics()->setOptions(NPC_TOPIC_ID_PREFIX, topics);
}

void GUIWindow_House::openHiringTopics() {
    std::vector<DialogueId> topics;
    if (!pNPCStats->pProfessions[houseNpcs[currentHouseNpc].npc->profession].pBenefits.empty())
        topics.push_back(DIALOGUE_PROFESSION_DETAILS);
    topics.push_back(DIALOGUE_HIRE_FIRE);
    openNpcTopics(topics);
}

bool GUIWindow_House::selectNpcTopic(DialogueId topic) {
    NPCData *pCurrentNPCInfo = houseNpcs[currentHouseNpc].npc;
    topic = selectableNPCTopic(topic, pCurrentNPCInfo);

    if (topic >= DIALOGUE_SCRIPTED_LINE_1 && topic <= DIALOGUE_SCRIPTED_LINE_6) {
        DialogueId newTopic = handleScriptedNPCTopicSelection(topic, pCurrentNPCInfo);

        if (newTopic != DIALOGUE_MAIN)
            openNpcTopics(listNPCDialogueOptions(newTopic));
        BackToHouseMenu();
        return newTopic == DIALOGUE_NULL;
    }

    if (topic == DIALOGUE_13_hiring_related) {
        current_npc_text = BuildDialogueString(pNPCStats->pProfessions[pCurrentNPCInfo->profession].pJoinText,
                                               pParty->activeCharacterIndex(), pCurrentNPCInfo);
        openHiringTopics();
        dialogue_show_profession_details = false;
        BackToHouseMenu();
        return false;
    }

    bool isOver = selectSpecialNPCTopicSelection(topic, pCurrentNPCInfo, this);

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
        return isOver;
    }

    if (!pCurrentNPCInfo->Hired()) {
        current_npc_text = BuildDialogueString(pNPCStats->pProfessions[pCurrentNPCInfo->profession].pJoinText,
                                               pParty->activeCharacterIndex(), pCurrentNPCInfo);
        BackToHouseMenu();
        return isOver;
    }

    goBackToFirstPage();
    prepareHouse(houseId());
    _speakers.setSpeakers(houseNpcs);
    BackToHouseMenu();
    return houseNpcs.empty();
}

void GUIWindow_House::selectProprietorTopic(DialogueId topic) {
    pParty->placeHeldItemInInventoryOrDrop();

    if (houseDialogueOptionSelected(topic) == TOPIC_ACTED)
        PlayButtonClickSound();
}

void GUIWindow_House::selectTopic(DialogueId topic) {
    assert(currentHouseNpc != -1);
    if (notice() || !topicText(topic))
        return; // Another character became active since the last frame.
    if (isProprietorPicked()) {
        selectProprietorTopic(topic);
    } else if (selectNpcTopic(topic)) {
        escape();
    }
}

void GUIWindow_House::pickActiveCharacter() {
    if (isProprietorPicked() && picksActiveCharacter() && !pParty->hasActiveCharacter())
        pParty->setActiveToFirstCanAct();
}

bool GUIWindow_House::goBackOnePage() {
    current_npc_text.clear();
    pParty->placeHeldItemInInventoryOrDrop();
    if (!canGoBack())
        return true;
    if (_pages.size() == 1)
        return false;

    closePage();
    if (_pages.size() == 1) {
        currentHouseNpc = -1;
        pageChanged();
        return houseNpcs.size() > 1;
    }
    if (houseNpcs[currentHouseNpc].type == HOUSE_NPC) // What the party has done there can change what the NPC talks about.
        _pages.back()->topics()->setOptions(NPC_TOPIC_ID_PREFIX, prepareScriptedNPCDialogueTopics(houseNpcs[currentHouseNpc].npc));
    BackToHouseMenu();
    return true;
}

void GUIWindow_House::goBackToFirstPage() {
    current_npc_text.clear();
    pParty->placeHeldItemInInventoryOrDrop();
    while (_pages.size() > 1)
        closePage();
    currentHouseNpc = -1;
    pageChanged();
}

void GUIWindow_House::confirmTransition() {
    const HouseNpcDesc &transition = houseNpcs[currentHouseNpc];
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    autoSave();
    MapDestination destination(transition.targetMapID, MAP_START_POINT_PARTY);
    engineFlags |= ENGINE_SKIP_NEXT_WORLD_UPDATE;
    uGameState = GAME_STATE_CHANGE_LOCATION;
    // v53 = buildingTable_minus1_::30[26 * (unsigned
    // int)ptr_507BC0->ptr_1C];
    uint16_t v53 = std::to_underlying(houseTable[houseId()]._quest_bit); // TODO(captainurist): what's going on here?
    if (v53 < 0) {
        int v54 = std::abs(v53) - 1;
        destination = MapDestination(transition.targetMapID,
                                     PartyPlacement(Vec3f(teleportX[v54], teleportY[v54], teleportZ[v54]), teleportYaw[v54], 0, 0));
    }
    engine->_pendingTransition = destination;
    escape(); // TODO(captainurist): MM6 data gets here. This Escape should play no click.
}

bool GUIWindow_House::canCharacterAct() {
    return pParty->hasActiveCharacter() && pParty->activeCharacter().CanAct();
}

void GUIWindow_House::buildPage(HousePage *page) {
    if (page->dialogue() == DIALOGUE_NULL) {
        _speakers.setSpeakers(houseNpcs);
        page->addStretchingPart(&_speakers);
    }
}

std::string GUIWindow_House::spokenText() const {
    if (isProprietorPicked() || isTransitionPicked())
        return {};
    if (!current_npc_text.empty() || currentDialogue() != DIALOGUE_MAIN || houseNpcs[0].type == HOUSE_PROPRIETOR)
        return current_npc_text;

    const NPCData &npc = *houseNpcs[currentHouseNpc].npc;
    if (!npc.greetingIndex)
        return {};
    const auto &greeting = pNPCStats->pNPCGreetings[npc.greetingIndex];
    return npc.flags & NPC_GREETED_SECOND ? greeting.pGreeting2 : greeting.pGreeting1;
}

std::optional<HouseNotice> GUIWindow_House::proprietorNotice(const HousePage &page) const {
    if (!pParty->hasActiveCharacter())
        return HouseNotice();
    const Character &character = pParty->activeCharacter();
    if (!character.CanAct())
        return HouseNotice(localization->format(LSTR_S_IS_IN_NO_CONDITION_TO_S, character.name, localization->str(LSTR_DO_ANYTHING)), ui_house_player_cant_interact_color);
    if (page.dialogue() == DIALOGUE_LEARN_SKILLS && !offersTopics(page))
        return nothingToLearnNotice();
    return std::nullopt;
}

std::optional<HouseNotice> GUIWindow_House::notice() const {
    return isProprietorPicked() ? proprietorNotice(*_pages.back()) : std::nullopt;
}

HouseNotice GUIWindow_House::nothingToLearnNotice() const {
    const Character &character = pParty->activeCharacter();
    return {localization->format(LSTR_SEEK_KNOWLEDGE_ELSEWHERE_S_THE_S, character.name, localization->className(character.classType)) + "\n \n" +
            localization->str(LSTR_I_CAN_OFFER_YOU_NOTHING_FURTHER), colorTable.PaleCanary};
}

std::string GUIWindow_House::skillCostText() const {
    return localization->format(LSTR_SKILL_COST_LU, PriceCalculator::skillLearningCostForPlayer(&pParty->activeCharacter(), houseTable[houseId()]));
}

bool GUIWindow_House::offersTopics(const HousePage &page) const {
    const DialogueOptionList *topics = page.topics();
    for (int i = 0; i < topics->count(); i++)
        if (proprietorTopicText(topics->topic(i)))
            return true;
    return false;
}

void GUIWindow_House::addTopics(HousePage *page, const std::vector<DialogueId> &topics, Color currentColor, DialogueOptionSpacing spacing) {
    DialogueOptionList *list = page->addTopics(isProprietorPicked() ? "HouseDialogue_Option" : NPC_TOPIC_ID_PREFIX, topics, spacing);
    list->setColors(colorTable.White, currentColor);
    list->setTextAsHint(!isProprietorPicked());
    list->topicClicked().connect(this, &GUIWindow_House::selectTopic);
}

void GUIWindow_House::addSkills(HousePage *page, const std::vector<DialogueId> &skills, Color currentColor) {
    page->addText([this] { return skillCostText(); }, colorTable.White);
    addTopics(page, skills, currentColor);
}

void GUIWindow_House::addAmount(HousePage *page) {
    LineEdit *amount = page->addAmount();
    amount->accepted().connect(this, [this, amount] {
        amountEntered(std::strtol(amount->text().c_str(), nullptr, 10));
        goBack();
    });
    amount->cancelled().connect(this, &GUIWindow_House::goBack);
    amount->startEdit("");
}

std::optional<std::string> GUIWindow_House::proprietorTopicText(DialogueId topic) const {
    if (topic == DIALOGUE_LEARN_SKILLS)
        return localization->str(LSTR_LEARN_SKILLS);

    assert(IsSkillLearningDialogue(topic));
    const Character &character = pParty->activeCharacter();
    Skill skill = GetLearningDialogueSkill(topic);
    if (skillMaxMasteryPerClass[character.classType][skill] == MASTERY_NONE || character.pActiveSkills[skill])
        return std::nullopt;
    return localization->skillName(skill);
}

void GUIWindow_House::setCoveringScene(std::optional<Sizei> size) {
    view()->setFixedSize(size.value_or(VIEW_OPENING_SIZE));
    _scene.setFixedSize(size.value_or(VIEW_OPENING_SIZE));
    _movie.setVisible(!size);
    _viewButton.setVisible(!size);
    _panel.setVisible(!size);
}

std::optional<std::string> GUIWindow_House::topicText(DialogueId topic) const {
    if (isProprietorPicked())
        return proprietorTopicText(topic);

    std::string result = npcDialogueOptionString(topic, houseNpcs[currentHouseNpc].npc);
    return result.empty() ? std::nullopt : std::optional(result);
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
}

GUIWindow_House::GUIWindow_House(HouseId houseId) : GameScreenOverlay(WINDOW_HOUSE_INTERIOR), _houseId(houseId) {
    gameTimer->setPaused(true);  // pause timer so not attacked

    current_screen_type = SCREEN_HOUSE;
    if (buildingType() >= HOUSE_TYPE_WEAPON_SHOP && buildingType() <= HOUSE_TYPE_MIRRORED_PATH_GUILD)
        _shopBackground = assets->getIcon(shopBackgroundNames[buildingType()]);

    view()->setFixedSize(VIEW_OPENING_SIZE);
    viewPanel()->setFrameStyle(VIEW_FRAME_STONE);
    viewPanel()->setHidesWorld(true);
    view()->addChild(&_movie, {0, 0});
    _viewButton.clicked().connect(this, [this] {
        if (isTransitionPicked()) {
            confirmTransition();
        } else {
            houseScreenClick();
        }
    });
    view()->addChild(&_viewButton, {0, 0});
    _scene.setBackgroundTransparentForMouseEvents(true);
    _scene.setFixedSize(VIEW_OPENING_SIZE);
    view()->addChild(&_scene, {0, 0});
    view()->addChild(&_panel, Recti(Pointi(0, 0), VIEW_OPENING_SIZE));

    _pageStack = column()->showTablet();
    _speakers.speakerClicked().connect(this, &GUIWindow_House::pickSpeaker);

    _exit.setId("House_Exit");
    _exit.clicked().connect(this, &GUIWindow_House::escape);
    _exit.setImage(ui_exit_cancel_button_background);
    _exit.setHint(std::string(localization->str(LSTR_EXIT_BUILDING)));
    column()->bottom()->addChild(&_exit, {3, 93});
    _answers.yes()->clicked().connect(this, &GUIWindow_House::confirmTransition);
    _answers.no()->clicked().connect(this, &GUIWindow_House::escape);
    _answers.no()->setHint(std::string(localization->str(LSTR_CANCEL)));
    column()->bottom()->addChild(&_answers, {8, 93});
}

void GUIWindow_House::updateWidgets() {
    viewPanel()->setBackdrop(pMediaPlayer->houseMovieStill());

    HousePage *page = _pages.back().get();
    std::optional<HouseNotice> pageNotice = notice();
    page->setNotice(pageNotice);
    if (!pageNotice) {
        page->updateTexts();
        if (DialogueOptionList *topics = page->topics()) {
            std::vector<std::optional<std::string>> texts;
            for (int i = 0; i < topics->count(); i++)
                texts.push_back(topicText(topics->topic(i)));
            topics->setTexts(texts);
        }
    }
    _panel.setText(spokenText());
}

void GUIWindow_House::escape() {
    goBack();
}

void GUIWindow_House::goBack() {
    PlayButtonClickSound();
    if (uGameState == GAME_STATE_CHANGE_LOCATION) {
        goBackToFirstPage();
    } else if (goBackOnePage()) {
        return;
    }
    playHouseGoodbyeSpeech();
    pAudioPlayer->playHouseSound(SOUND_WoodDoorClosing, false);
    pMediaPlayer->Unload();

    onEscape();
}

GUIWindow_House::~GUIWindow_House() = default;

void GUIWindow_House::close() {
    GameScreenOverlay::close();
    engine->_statusBar->clearForced(); // The prompt the last frame set would show on the next one.

    houseNpcs.clear();

    if (engine->config->settings.FlipOnExit.value()) {
        pParty->_viewYaw = (TrigLUT.uIntegerDoublePi - 1) & (TrigLUT.uIntegerPi + pParty->_viewYaw);
        pCamera3D->_viewYaw = pParty->_viewYaw;
    }
}

TopicResult GUIWindow_House::houseDialogueOptionSelected(DialogueId option) {
    if (IsSkillLearningDialogue(option)) {
        learnSelectedSkill(GetLearningDialogueSkill(option));
        return TOPIC_ACTED;
    }
    openPage(option);
    return TOPIC_OPENED;
}
