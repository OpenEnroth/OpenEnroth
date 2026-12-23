#pragma once

#include <string>
#include <vector>

#include "Engine/Objects/CharacterEnums.h"

namespace bench {

/** A wall outline of an indoor map: the line the map book and the minimap draw for a pair of faces. */
struct MapSegment {
    float x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    bool seenByParty = false;       ///< Either face of the outline was in the party's view, the map's own draw rule.
    bool pointOfInterest = false;   ///< A clickable face that carries an event, the one the minimap draws blue.
};

enum class MapMarkKind { Hostile, Friendly, Corpse, Item };

/** A thing the minimap draws under Wizard Eye. */
struct MapMark {
    MapMarkKind kind = MapMarkKind::Hostile;
    float x = 0, y = 0;
};

struct IndoorMapInput {
    float partyX = 0, partyY = 0;
    int partyYaw = 0;                           ///< Engine yaw, 2048 per turn, 0 is east and 512 is north.
    std::vector<MapSegment> segments;
    bool wizardEyeActive = false;
    Mastery wizardEyeMastery = MASTERY_NONE;
    std::vector<MapMark> marks;
};

/**
 * The indoor map a player reads on the minimap, as text. A cell is 256 by 512 units, so the picture keeps its
 * proportions in a monospace font. North is up and the party stands at the center, drawn as an arrow.
 * Outlines no face of which was seen are not drawn. Marks and points of interest appear only under Wizard Eye:
 * monsters at any mastery, items from Expert, points of interest from Master.
 *
 * @param input                         The map and the party.
 * @return                              One string per row, trailing blanks removed.
 */
std::vector<std::string> renderIndoorMap(const IndoorMapInput &input);

/**
 * The outdoor map book as text: one character per 512-unit cell around the party.
 *
 * @param cells                         The 88 by 88 cells of the map book, row 0 north: 0 unknown, 1 partly revealed, 2 revealed.
 * @param partyX                        Party position.
 * @param partyY                        Party position.
 * @param partyYaw                      Engine yaw.
 * @return                              One string per row, trailing blanks removed.
 */
std::vector<std::string> renderOutdoorMap(const std::vector<std::vector<int>> &cells, float partyX, float partyY, int partyYaw);

/** The party arrow for an engine yaw. */
char partyArrow(int yaw);

} // namespace bench
