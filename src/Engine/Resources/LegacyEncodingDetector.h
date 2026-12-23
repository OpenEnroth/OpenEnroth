#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "Utility/String/Encoding.h"

/**
 * Detects the encoding of the strings stored in a legacy Might & Magic VII savegame. MM7 shipped in English, German,
 * French and Russian, so the only options are windows-1251 and windows-1252.
 *
 * @param names                         Names stored in the savegame, raw bytes.
 * @return                              `ENCODING_WINDOWS_1251`, `ENCODING_WINDOWS_1252`, or `ENCODING_BYTES` when the
 *                                      names give nothing to go on, as when they are all ASCII.
 */
TextEncoding detectLegacySaveEncoding(const std::vector<std::string> &names);

/**
 * Detects the encoding of the texts in the data of Might & Magic VII, by the word for "sword".
 *
 * @param items                         Contents of `items.txt`, raw bytes.
 * @return                              `ENCODING_WINDOWS_1251` for the Russian localization, `ENCODING_WINDOWS_1252`
 *                                      for any other.
 */
TextEncoding detectLegacyDataEncoding(std::string_view items);
