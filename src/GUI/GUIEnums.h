#pragma once

// TODO(captainurist): check against this:
//  https://github.com/GrayFace/MMExtension/blob/4d6600f164315f38157591d7f0307a86594c22ef/Scripts/Core/ConstAndBits.lua#L875
enum class ScreenType {
    SCREEN_GAME = 0,
    SCREEN_MENU = 1,
    SCREEN_OPTIONS = 2,
    SCREEN_BOOKS = 3,
    SCREEN_NPC_DIALOGUE = 4,
    SCREEN_REST = 5,
    SCREEN_6 = 6,
    SCREEN_CHARACTERS = 7,
    SCREEN_SPELL_BOOK = 8,
    SCREEN_CREATORS = 9,
    SCREEN_CHEST = 10,
    SCREEN_SAVEGAME = 11,
    SCREEN_LOADGAME = 12,
    SCREEN_HOUSE = 13,
    SCREEN_SHOP_INVENTORY = 14,
    SCREEN_CHEST_INVENTORY = 15,
    SCREEN_VIDEO = 16,          // Vanilla MM7 uses it for the main menu too.
    SCREEN_CHANGE_LOCATION = 17,
    SCREEN_INPUT_BLV = 18,
    SCREEN_BRANCHLESS_NPC_DIALOG = 19,
    SCREEN_20 = 20,
    SCREEN_PARTY_CREATION = 21,
    SCREEN_GAMEOVER_WINDOW = 22,
    SCREEN_CASTING = 23,
    SCREEN_24 = 24,
    SCREEN_19 = 25,
    SCREEN_KEYBOARD_OPTIONS = 26,
    SCREEN_1B = 27,
    SCREEN_VIDEO_OPTIONS = 28,

    SCREEN_63 = 0x63,
    SCREEN_64 = 0x64,
    SCREEN_67 = 0x67,
    SCREEN_QUICK_REFERENCE = 0x68,

    SCREEN_DEBUG = 999,
    SCREEN_MAIN_MENU = 1000,    // Vanilla MM7 uses 16.
};
using enum ScreenType;

/**
 * The books over the 3D view, see `GUIWindow_Book`.
 */
enum class BookType {
    BOOK_NONE,
    BOOK_QUESTS,
    BOOK_AUTONOTES,
    BOOK_MAPS,
    BOOK_CALENDAR,
    BOOK_JOURNAL,
    BOOK_TOWN_PORTAL,
    BOOK_LLOYDS_BEACON,
};
using enum BookType;

enum class ShopScreen {
    SHOP_SCREEN_INVALID = 0,
    SHOP_SCREEN_BUY = 2,
    SHOP_SCREEN_SELL = 3,
    SHOP_SCREEN_IDENTIFY = 4,
    SHOP_SCREEN_REPAIR = 5,
    SHOP_SCREEN_SELL_FOR_CHEAP = 6, // Sell for half the price, was used in MM6 general store, not used in MM7.
};
using enum ShopScreen;

/**
 * Pages of the character screen, see `GUIWindow_CharacterRecord`.
 */
enum class CharacterPage {
    CHARACTER_PAGE_NONE,
    CHARACTER_PAGE_STATS,
    CHARACTER_PAGE_SKILLS,
    CHARACTER_PAGE_INVENTORY,
    CHARACTER_PAGE_AWARDS,
};
using enum CharacterPage;
