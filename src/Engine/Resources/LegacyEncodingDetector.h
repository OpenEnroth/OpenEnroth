#pragma once

#include <string_view>

#include "Utility/String/Encoding.h"

/**
 * Detects the encoding of the strings stored in a legacy Might & Magic VII savegame. MM7 shipped in English, German,
 * French and Russian, so the only options are windows-1251 and windows-1252.
 *
 * @param names                         Names stored in the savegame, raw bytes, separated by spaces.
 * @param fallback                      Encoding to return when the names give nothing to go on, as when they are
 *                                      all ASCII.
 * @return                              `ENCODING_WINDOWS_1251`, `ENCODING_WINDOWS_1252`, or `fallback`.
 */
TextEncoding detectLegacySaveEncoding(std::string_view names, TextEncoding fallback);

/**
 * Detects the encoding of the texts in the data of Might & Magic VII, by the word for "sword".
 *
 * @param items                         Contents of `items.txt`, raw bytes.
 * @return                              `ENCODING_WINDOWS_1251` for the Russian localization, `ENCODING_WINDOWS_1252`
 *                                      for any other.
 */
TextEncoding detectLegacyDataEncoding(std::string_view items);
