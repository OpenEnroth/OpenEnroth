#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "Utility/String/Encoding.h"

/**
 * Tells windows-1251, which the Russian localization uses, from windows-1252, which the English, German and French ones
 * use, by the names in a savegame.
 *
 * @param names                         Names stored in the savegame, raw bytes.
 * @return                              `ENCODING_WINDOWS_1251`, `ENCODING_WINDOWS_1252`, or `ENCODING_BYTES` when the
 *                                      names don't tell, as when they are all ASCII.
 */
TextEncoding detectLegacySaveEncoding(const std::vector<std::string> &names);

/**
 * @param names                         Names to store in a savegame, in UTF-8, all in one string.
 * @param gameEncoding                  Encoding of the game data.
 * @return                              Encoding that keeps the most characters of `names`, `gameEncoding` if it's one
 *                                      of several.
 */
TextEncoding pickLegacySaveEncoding(std::string_view names, TextEncoding gameEncoding);

/**
 * Detects the encoding of the texts in the data of Might & Magic VII, by the word for "sword".
 *
 * @param items                         Contents of `items.txt`, raw bytes.
 * @return                              `ENCODING_WINDOWS_1251` for the Russian localization, `ENCODING_WINDOWS_1252`
 *                                      for any other.
 */
TextEncoding detectLegacyDataEncoding(std::string_view items);
