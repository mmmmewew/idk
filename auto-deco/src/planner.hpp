// Pure placement logic: no game code here, so it can be tested on its own.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace deco {

enum Slot { Fill, Edge, Design, Top, Hanging, Center, Backdrop, Glow, SlotCount };
inline const char* const SLOT_NAMES[SlotCount] = {
    "fill", "edge", "design", "top", "hanging", "center", "backdrop", "glow"};

enum Paint { FillCol, EdgeCol, DesignCol, AccentCol, GlowCol, BgCol, GroundCol, LineCol, PaintCount };
inline const char* const PAINT_NAMES[PaintCount] = {
    "fill", "edge", "design", "accent", "glow", "bg", "ground", "line"};

struct Rgb { int r, g, b; };

struct Style {
    std::string name;
    std::array<Rgb, PaintCount> colors{};
    std::array<std::vector<int>, SlotCount> ids{};
    std::array<bool, SlotCount> on{};
    int spacing = 3;      // one surface decoration every N blocks
    float edgeWidth = 2;  // units, a block is 30
    int bgTexture = 1;
    int groundTexture = 1;
};

inline Style makeStyle(std::string name, std::array<Rgb, PaintCount> colors,
                       std::vector<int> design, std::vector<int> top, std::vector<int> hanging,
                       std::vector<int> center, std::vector<int> backdrop) {
    Style s;
    s.name = std::move(name);
    s.colors = colors;
    s.ids = {std::vector<int>{211}, {211}, design, top, hanging, center, backdrop, {503}};
    for (int i = 0; i < SlotCount; i++) s.on[i] = !s.ids[i].empty();
    return s;
}

// Colors: fill, edge, design, accent, glow, background, ground, line
inline std::vector<Style> presets() {
    std::vector<Style> v;
    v.push_back(makeStyle("Modern",
        {{{22,24,34},{235,240,255},{60,68,96},{150,170,230},{110,140,255},{40,48,84},{24,28,52},{255,255,255}}},
        {1861,1862}, {}, {}, {394,395}, {}));
    v.push_back(makeStyle("Glow Neon",
        {{{8,8,16},{0,255,220},{90,0,160},{255,0,200},{0,255,220},{14,4,36},{8,2,22},{0,255,220}}},
        {1878,1879}, {}, {}, {997,998}, {}));
    v.push_back(makeStyle("Tech",
        {{{30,34,40},{130,200,255},{70,90,110},{255,170,40},{60,160,255},{20,36,56},{16,24,36},{130,200,255}}},
        {1865,1866,1867,1868}, {}, {41}, {85,86,87}, {450}));
    v.push_back(makeStyle("Nature",
        {{{74,48,30},{120,210,80},{105,72,45},{90,180,70},{200,255,160},{120,190,255},{50,110,45},{220,255,200}}},
        {1874,1875}, {406,407,408}, {106,107}, {}, {450,451}));
    v.push_back(makeStyle("Lava",
        {{{28,10,8},{255,110,20},{90,25,10},{255,190,40},{255,60,0},{70,8,4},{40,6,2},{255,140,40}}},
        {1869,1870}, {920,923,924}, {41,110}, {}, {452}));
    v.push_back(makeStyle("Ice",
        {{{60,110,160},{230,250,255},{130,190,230},{200,240,255},{170,230,255},{150,200,240},{80,130,190},{255,255,255}}},
        {1882,1883}, {}, {}, {394,396}, {451}));
    v.push_back(makeStyle("Night City",
        {{{18,18,30},{255,220,90},{50,50,80},{255,120,160},{255,200,80},{12,14,40},{10,10,24},{255,220,90}}},
        {1871,1872}, {}, {41}, {137,138}, {450,452}));
    v.push_back(makeStyle("Retro",
        {{{40,0,60},{255,90,200},{110,20,130},{80,230,255},{255,90,200},{60,10,90},{30,0,50},{80,230,255}}},
        {1880,1881}, {}, {}, {180,181}, {}));
    return v;
}

struct Piece {
    int id;
    float x, y;        // level coordinates (what goes in the save string)
    float w, h;        // stretch to this size; 0 = keep proportions
    float fit;         // if w/h are 0: shrink so the object fits in this size
    int anchor;        // -1 sits on y, 0 centered on y, 1 hangs from y
    float rotation;
    int paint;         // a Paint value
    int zLayer, zOrder;
};

using Cell = std::pair<int, int>;  // column, row of a 30x30 grid
using Cells = std::set<Cell>;

// Cells whose center lies inside the rectangle (level coordinates).
inline Cells cellsCovered(float minX, float minY, float width, float height) {
    Cells out;
    int x0 = (int)std::ceil((minX - 15) / 30.f - 0.01f), x1 = (int)std::floor((minX + width - 15) / 30.f + 0.01f);
    int y0 = (int)std::ceil((minY - 15) / 30.f - 0.01f), y1 = (int)std::floor((minY + height - 15) / 30.f + 0.01f);
    for (int x = x0; x <= x1; x++)
        for (int y = y0; y <= y1; y++) out.insert({x, y});
    return out;
}

// solid: cells to decorate. taken: cells that already hold any object.
// Same input always gives the same output.
inline std::vector<Piece> plan(Style const& s, Cells const& solid, Cells const& taken) {
    std::vector<Piece> out;
    auto has = [&](int x, int y) { return solid.count({x, y}) > 0; };
    auto free = [&](int x, int y) { return y >= 0 && !has(x, y) && !taken.count({x, y}); };
    auto use = [&](int slot) { return s.on[slot] && !s.ids[slot].empty(); };
    auto pick = [&](int slot, int n) { return s.ids[slot][std::abs(n) % (int)s.ids[slot].size()]; };
    auto cx = [](int x) { return x * 30.f + 15; };

    // Joins side-by-side cells into one stretched object to save object count.
    auto runs = [](Cells const& cells) {
        std::vector<std::pair<int, int>> rc;  // (row, col)
        for (auto& [x, y] : cells) rc.push_back({y, x});
        std::sort(rc.begin(), rc.end());
        std::vector<std::array<int, 3>> res;  // row, first col, length
        for (auto& [y, x] : rc) {
            if (!res.empty() && res.back()[0] == y && res.back()[1] + res.back()[2] == x) res.back()[2]++;
            else res.push_back({y, x, 1});
        }
        return res;
    };

    if (use(Fill))
        for (auto& [y, x, n] : runs(solid))
            out.push_back({pick(Fill, 0), x * 30.f + n * 15.f, cx(y), n * 30.f, 30, 0, 0, 0, FillCol, 5, 20});

    if (use(Design))
        for (auto& [x, y] : solid)
            out.push_back({pick(Design, x + y), cx(x), cx(y), 0, 0, 24, 0, 0, DesignCol, 5, 25});

    if (use(Edge)) {
        float w = s.edgeWidth;
        Cells top, bottom;
        for (auto& [x, y] : solid) {
            if (!has(x, y + 1)) top.insert({x, y});
            if (!has(x, y - 1)) bottom.insert({x, y});
            // Side edges sit inside the block so they never cover the next cell.
            if (!has(x - 1, y)) out.push_back({pick(Edge, 0), x * 30.f + w / 2, cx(y), w, 30, 0, 0, 0, EdgeCol, 5, 30});
            if (!has(x + 1, y)) out.push_back({pick(Edge, 0), x * 30.f + 30 - w / 2, cx(y), w, 30, 0, 0, 0, EdgeCol, 5, 30});
        }
        for (auto& [y, x, n] : runs(top))
            out.push_back({pick(Edge, 0), x * 30.f + n * 15.f, y * 30.f + 30 - w / 2, n * 30.f, w, 0, 0, 0, EdgeCol, 5, 30});
        for (auto& [y, x, n] : runs(bottom))
            out.push_back({pick(Edge, 0), x * 30.f + n * 15.f, y * 30.f + w / 2, n * 30.f, w, 0, 0, 0, EdgeCol, 5, 30});
    }

    int every = std::max(1, s.spacing);
    for (auto& [x, y] : solid) {
        bool airAbove = free(x, y + 1), airBelow = free(x, y - 1);
        if (use(Glow) && airAbove)
            out.push_back({pick(Glow, 0), cx(x), y * 30.f + 30, 30, 30, 0, -1, 0, GlowCol, 1, 0});
        if (use(Top) && airAbove && x % every == 0)
            out.push_back({pick(Top, x / every), cx(x), y * 30.f + 30, 0, 0, 30, -1, 0, AccentCol, 1, 5});
        if (use(Hanging) && airBelow && (x + 1) % every == 0)
            out.push_back({pick(Hanging, (x + 1) / every), cx(x), y * 30.f, 0, 0, 30, 1, 0, AccentCol, 1, 5});
        // One large piece in the middle of each solid 3x3 area, on a fixed grid.
        if (use(Center) && x % 3 == 1 && y % 3 == 1) {
            bool full = true;
            for (int dx = -1; dx <= 1; dx++)
                for (int dy = -1; dy <= 1; dy++) full = full && has(x + dx, y + dy);
            if (full)
                out.push_back({pick(Center, x / 3 + y / 3), cx(x), cx(y), 0, 0, 75, 0, 0, AccentCol, 5, 27});
        }
    }

    // Background columns running from the ground up to the lowest platform above it.
    if (use(Backdrop)) {
        int lastColumn = -1000000;
        for (auto& [x, y] : solid) {  // sorted by column, then row
            if (x == lastColumn) continue;
            lastColumn = x;
            if (x % (every * 2) != 0) continue;
            for (int row = y - 1; row >= 0 && free(x, row); row--)
                out.push_back({pick(Backdrop, 0), cx(x), cx(row), 0, 0, 30, 0, 0, DesignCol, -3, 0});
        }
    }
    return out;
}

}  // namespace deco
