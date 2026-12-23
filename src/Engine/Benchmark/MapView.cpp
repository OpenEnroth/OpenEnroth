#include "MapView.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace bench {

namespace {
constexpr int kCols = 60;
constexpr int kRows = 28;
constexpr float kCellX = 256.0f;
constexpr float kCellY = 512.0f;
constexpr int kOutdoorCols = 41;
constexpr int kOutdoorRows = 41;
constexpr float kOutdoorCell = 512.0f;

using Grid = std::vector<std::string>;

struct Frame {
    float partyX, partyY;
    int cx() const { return kCols / 2; }
    int cy() const { return kRows / 2; }
};

void put(Grid &grid, const Frame &f, float x, float y, char c) {
    int col = f.cx() + static_cast<int>(std::floor((x - f.partyX) / kCellX + 0.5f));
    int row = f.cy() - static_cast<int>(std::floor((y - f.partyY) / kCellY + 0.5f));
    if (row >= 0 && row < kRows && col >= 0 && col < kCols)
        grid[row][col] = c;
}

void line(Grid &grid, const Frame &f, const MapSegment &s, char c) {
    float dx = (s.x2 - s.x1) / kCellX, dy = (s.y2 - s.y1) / kCellY;
    int steps = std::max(1, static_cast<int>(std::ceil(std::max(std::abs(dx), std::abs(dy)) * 2.0f)));
    for (int i = 0; i <= steps; i++) {
        float t = static_cast<float>(i) / steps;
        put(grid, f, s.x1 + (s.x2 - s.x1) * t, s.y1 + (s.y2 - s.y1) * t, c);
    }
}

std::vector<std::string> trimmed(Grid grid) {
    for (std::string &row : grid)
        row.erase(row.find_last_not_of(' ') == std::string::npos ? 0 : row.find_last_not_of(' ') + 1);
    while (!grid.empty() && grid.back().empty())
        grid.pop_back();
    return grid;
}
} // namespace

char partyArrow(int yaw) {
    return ">^<v"[(((yaw & 2047) + 256) / 512) % 4];
}

std::vector<std::string> renderIndoorMap(const IndoorMapInput &input) {
    Grid grid(kRows, std::string(kCols, ' '));
    Frame frame{input.partyX, input.partyY};
    const bool poi = input.wizardEyeActive && input.wizardEyeMastery >= MASTERY_MASTER;
    for (const MapSegment &s : input.segments) {
        if (!s.seenByParty)
            continue;
        line(grid, frame, s, poi && s.pointOfInterest ? '*' : '#');
    }
    if (input.wizardEyeActive) {
        for (const MapMark &m : input.marks) {
            if (m.kind == MapMarkKind::Item && input.wizardEyeMastery < MASTERY_EXPERT)
                continue;
            char c = m.kind == MapMarkKind::Hostile ? 'M' : m.kind == MapMarkKind::Friendly ? 'f' : m.kind == MapMarkKind::Corpse ? '%' : '$';
            put(grid, frame, m.x, m.y, c);
        }
    }
    grid[frame.cy()][frame.cx()] = partyArrow(input.partyYaw);
    return trimmed(std::move(grid));
}

std::vector<std::string> renderOutdoorMap(const std::vector<std::vector<int>> &cells, float partyX, float partyY, int partyYaw) {
    const int partyCol = static_cast<int>(std::floor((partyX + 22528.0f) / kOutdoorCell));
    const int partyRow = static_cast<int>(std::floor((22528.0f - partyY) / kOutdoorCell));
    Grid grid(kOutdoorRows, std::string(kOutdoorCols, ' '));
    for (int r = 0; r < kOutdoorRows; r++) {
        for (int c = 0; c < kOutdoorCols; c++) {
            int row = partyRow + r - kOutdoorRows / 2, col = partyCol + c - kOutdoorCols / 2;
            if (row < 0 || row >= static_cast<int>(cells.size()) || col < 0 || col >= static_cast<int>(cells[row].size()))
                continue;
            grid[r][c] = cells[row][col] >= 2 ? '#' : cells[row][col] == 1 ? '.' : ' ';
        }
    }
    grid[kOutdoorRows / 2][kOutdoorCols / 2] = partyArrow(partyYaw);
    return trimmed(std::move(grid));
}

} // namespace bench
