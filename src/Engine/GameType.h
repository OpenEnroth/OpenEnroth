#pragma once

// The engine-wide runtime game version. Set once at boot from the detected data path (see
// `PathResolver::detectGameType`), and queryable from anywhere via `gameType()`. Defaults to `GAME_TYPE_MM7` so
// that every existing MM7 code path keeps working untouched until boot explicitly detects otherwise.
enum class GameType {
    GAME_TYPE_MM6,
    GAME_TYPE_MM7,
    GAME_TYPE_MM8,

    GAME_TYPE_FIRST = GAME_TYPE_MM6,
    GAME_TYPE_LAST = GAME_TYPE_MM8
};
using enum GameType;

GameType gameType();

void setGameType(GameType type);

/**
 * @param v                             Integer `Vec2` or `Vec3`.
 * @return                              MM8's original octagonal distance approximation, the true length on MM6 and MM7.
 *                                      Gameplay depends on the approximation error, and MM7 traces are recorded with
 *                                      the true length.
 */
template<class Vec>
auto gameplayLength(const Vec &v) {
    return gameType() == GAME_TYPE_MM8 ? v.octagonalLength() : v.length();
}
