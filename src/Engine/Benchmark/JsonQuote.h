#pragma once

#include <string>
#include <string_view>

namespace bench {

/**
 * Returns the string as valid UTF-8: unchanged if it already is, else transcoded from Windows-1252.
 *
 * @param s                             Game text.
 * @return                              UTF-8 text.
 */
std::string toUtf8(std::string_view s);

/**
 * Quotes a string as a JSON string literal that is always valid UTF-8. Game text is in the game's 8-bit codepage
 * (Windows-1252), so a string that is not already valid UTF-8 is transcoded from it, otherwise a byte like 0x85
 * (the codepage's ellipsis) would land in the output as-is. Control characters are escaped.
 *
 * @param s                             Game text.
 * @return                              The quoted literal, including the surrounding quotes.
 */
std::string jsonQuote(std::string_view s);

} // namespace bench
