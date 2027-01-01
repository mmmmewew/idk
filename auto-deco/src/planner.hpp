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

enum Slot { Fill, Edge, Design, Top, Hanging, Center, Backdrop, Glow, Air, SlotCount };
inline const char* const SLOT_NAMES[SlotCount] = {
    "fill", "edge", "design", "top", "hanging", "center", "backdrop", "glow", "air"};

enum Paint { FillCol, EdgeCol, DesignCol, AccentCol, GlowCol, BgCol, GroundCol, LineCol, AirCol, SceneCol, PaintCount };
inline const char* const PAINT_NAMES[PaintCount] = {
    "fill", "edge", "design", "accent", "glow", "bg", "ground", "line", "air", "scene"};

struct Rgb { int r, g, b; };

// Backgrounds built out of stretched, no-hitbox objects behind the level.
inline const char* const SCENE_NAMES[] = {"none", "stars", "city", "hills", "clouds"};
inline constexpr int SceneCount = 5;

// Global switches, independent of the style preset.
struct Extras {
    bool hideLayout = true;  // hide decorated layout blocks (never hazards)
    bool hitboxes = true;    // slopes, half blocks, hazards, orbs, pads, portals
    bool fillers = true;     // no-hitbox filling blocks
    bool parallax = true;    // move triggers on the background
    bool pulse = true;       // pulse triggers on the glow and accent colors
};

// Each category gets its own group and editor layer.
enum Category { CatFill, CatEdge, CatDetail, CatGlow, CatAir, CatFiller, CatNear, CatFar, CatTrigger, CatCount };

struct Style {
    std::string name;
    std::array<Rgb, PaintCount> colors{};
    std::array<std::vector<int>, SlotCount> ids{};
    std::array<bool, SlotCount> on{};
    int spacing = 3;      // one surface decoration every N blocks
    float edgeWidth = 2;  // units, a block is 30
    int bgTexture = 1;
    int groundTexture = 1;
    int air = 3;                  // air filler amount, 1-10
    std::string scene = "none";   // one of SCENE_NAMES
};

inline Style makeStyle(std::string name, std::array<Rgb, PaintCount> colors,
                       std::vector<int> design, std::vector<int> top, std::vector<int> hanging,
                       std::vector<int> center, std::vector<int> backdrop, std::string scene) {
    Style s;
    s.name = std::move(name);
    s.colors = colors;
    s.ids = {std::vector<int>{211}, {211}, design, top, hanging, center, backdrop, {503}, {211}};
    s.scene = std::move(scene);
    // Air and background colors are derived from the accent and background colors.
    auto mix = [](Rgb a, Rgb b) { return Rgb{(a.r + b.r) / 2, (a.g + b.g) / 2, (a.b + b.b) / 2}; };
    s.colors[AirCol] = mix(s.colors[AccentCol], {255, 255, 255});
    s.colors[SceneCol] = mix(s.colors[BgCol], s.colors[GroundCol]);
    for (int i = 0; i < SlotCount; i++) s.on[i] = !s.ids[i].empty();
    return s;
}

// Colors: fill, edge, design, accent, glow, background, ground, line (air and scene are derived)
inline std::vector<Style> presets() {
    std::vector<Style> v;
    v.push_back(makeStyle("Modern",
        {{{22,24,34},{235,240,255},{60,68,96},{150,170,230},{110,140,255},{40,48,84},{24,28,52},{255,255,255}}},
        {1861,1862}, {}, {}, {394,395}, {}, "city"));
    v.push_back(makeStyle("Glow Neon",
        {{{8,8,16},{0,255,220},{90,0,160},{255,0,200},{0,255,220},{14,4,36},{8,2,22},{0,255,220}}},
        {1878,1879}, {}, {}, {997,998}, {}, "stars"));
    v.push_back(makeStyle("Tech",
        {{{30,34,40},{130,200,255},{70,90,110},{255,170,40},{60,160,255},{20,36,56},{16,24,36},{130,200,255}}},
        {1865,1866,1867,1868}, {}, {41}, {85,86,87}, {450}, "city"));
    v.push_back(makeStyle("Nature",
        {{{74,48,30},{120,210,80},{105,72,45},{90,180,70},{200,255,160},{120,190,255},{50,110,45},{220,255,200}}},
        {1874,1875}, {406,407,408}, {106,107}, {}, {450,451}, "hills"));
    v.push_back(makeStyle("Lava",
        {{{28,10,8},{255,110,20},{90,25,10},{255,190,40},{255,60,0},{70,8,4},{40,6,2},{255,140,40}}},
        {1869,1870}, {920,923,924}, {41,110}, {}, {452}, "hills"));
    v.push_back(makeStyle("Ice",
        {{{60,110,160},{230,250,255},{130,190,230},{200,240,255},{170,230,255},{150,200,240},{80,130,190},{255,255,255}}},
        {1882,1883}, {}, {}, {394,396}, {451}, "clouds"));
    v.push_back(makeStyle("Night City",
        {{{18,18,30},{255,220,90},{50,50,80},{255,120,160},{255,200,80},{12,14,40},{10,10,24},{255,220,90}}},
        {1871,1872}, {}, {41}, {137,138}, {450,452}, "city"));
    v.push_back(makeStyle("Retro",
        {{{40,0,60},{255,90,200},{110,20,130},{80,230,255},{255,90,200},{60,10,90},{30,0,50},{80,230,255}}},
        {1880,1881}, {}, {}, {180,181}, {}, "stars"));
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
    int category = CatDetail;
};

struct Rect { float x, y, w, h; };  // bottom left corner and size, level coordinates

inline int categoryOf(Piece const& p) {
    if (p.paint == AirCol) return CatAir;
    if (p.paint == GlowCol) return CatGlow;
    if (p.paint == FillCol) return CatFill;
    if (p.paint == EdgeCol) return CatEdge;
    return CatDetail;
}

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

// A fixed pseudo-random number per position, so results never change between runs.
inline unsigned noise(int x, int y) {
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

// Background scenery across columns minX..maxX. All on the furthest layer (-5).
inline std::vector<Piece> planScene(Style const& s, int minX, int maxX) {
    std::vector<Piece> out;
    auto rect = [&](float x, float y, float w, float h, float rot, int paint, int order) {
        out.push_back({211, x, y, w, h, 0, 0, rot, paint, -5, order});
    };
    int from = minX - 8, to = std::min(maxX + 8, from + 1500);  // keeps object count sane
    if (s.scene == "stars") {
        for (int x = from; x <= to; x++)
            for (int y = 4; y <= 16; y++) {
                unsigned h = noise(x, y);
                if (h % 100 >= 4) continue;
                float size = 3.f + (h >> 8) % 5;
                rect(x * 30.f + (h >> 12) % 30, y * 30.f + (h >> 18) % 30, size, size, 45, AirCol, 1);
            }
    } else if (s.scene == "city") {
        for (int x = from; x <= to; x += 4) {
            unsigned h = noise(x, 1);
            float w = 60.f + (h % 3) * 20, height = 90.f + ((h >> 4) % 7) * 30, cx = x * 30.f + w / 2;
            rect(cx, height / 2, w, height, 0, SceneCol, 0);
            for (int i = 0; i < (int)(height / 60); i++)  // a few lit windows
                rect(cx - w / 4 + ((h >> (i + 8)) & 1) * w / 2, 40.f + i * 60, 8, 10, 0, AccentCol, 1);
        }
    } else if (s.scene == "hills") {
        for (int x = from; x <= to; x += 5) {
            unsigned h = noise(x, 2);
            float side = 150.f + (h % 5) * 30;  // a diamond half sunk in the ground
            rect(x * 30.f, 0, side, side, 45, SceneCol, (int)(h % 3));
        }
    } else if (s.scene == "clouds") {
        for (int x = from; x <= to; x += 7) {
            unsigned h = noise(x, 3);
            float cx = x * 30.f + h % 60, cy = 180.f + ((h >> 6) % 6) * 30;
            rect(cx, cy, 120, 24, 0, SceneCol, 0);
            rect(cx - 20, cy + 18, 50, 24, 0, SceneCol, 0);
            rect(cx + 20, cy + 14, 40, 20, 0, SceneCol, 0);
        }
    }
    // Split the scenery into two depths so parallax has something to separate.
    for (auto& p : out) {
        bool distant = s.scene == "stars" || (s.scene == "city" && (int)std::floor(p.x / 320) % 2 == 0) ||
                       (s.scene == "hills" && p.zOrder == 0) ||
                       (s.scene == "clouds" && (int)std::floor(p.x / 210) % 2 == 0);
        p.category = distant ? CatFar : CatNear;
    }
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

    // Air filler: small floating shapes in empty cells around the layout.
    if (use(Air) && !solid.empty()) {
        int minX = solid.begin()->first, maxX = solid.rbegin()->first;
        int minY = solid.begin()->second, maxY = minY;
        for (auto& [x, y] : solid) { minY = std::min(minY, y); maxY = std::max(maxY, y); }
        for (int x = minX; x <= maxX; x++)
            for (int y = std::max(0, minY - 3); y <= maxY + 5; y++) {
                if (!free(x, y)) continue;
                unsigned h = noise(x, y);
                if ((int)(h % 100) >= s.air * 3) continue;
                float size = 4.f + (h >> 8) % 7;
                float px = x * 30.f + 5 + (h >> 12) % 21, py = y * 30.f + 5 + (h >> 18) % 21;
                out.push_back({pick(Air, (int)(h >> 4)), px, py, size, size, 0, 0, 45, AirCol, -3, 5});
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
    for (auto& p : out) p.category = categoryOf(p);
    return out;
}

// Which corner of its box holds a slope's right angle, as (+-1, +-1).
// An untouched slope rises to the right, so that corner is bottom right.
// Returns {0, 0} for slopes turned by something other than 90 degrees.
inline std::pair<int, int> slopeCorner(bool flipX, bool flipY, float rotation) {
    int x = flipX ? -1 : 1, y = flipY ? 1 : -1;
    float r = std::fmod(std::fmod(rotation, 360.f) + 360.f, 360.f);
    int turns = (int)std::lround(r / 90.f);
    if (std::fabs(r - turns * 90.f) > 1.f) return {0, 0};
    for (int i = 0; i < turns % 4; i++) {  // clockwise
        int nx = y;
        y = -x;
        x = nx;
    }
    return {x, y};
}

// Fills a slope with thin strips and lays an outline along its diagonal.
inline std::vector<Piece> planSlope(Style const& s, Rect r, int cornerX, int cornerY) {
    std::vector<Piece> out;
    if (r.w <= 0 || r.h <= 0 || !cornerX || !cornerY) return out;
    if (s.on[Fill] && !s.ids[Fill].empty()) {
        int n = std::clamp((int)std::lround(r.w / 4), 6, 16);
        for (int i = 0; i < n; i++) {
            float u = (i + 0.5f) / n;
            float h = r.h * (cornerX > 0 ? u : 1 - u);
            float y = cornerY < 0 ? r.y + h / 2 : r.y + r.h - h / 2;
            out.push_back({s.ids[Fill][0], r.x + r.w * u, y, r.w / n, h, 0, 0, 0, FillCol, 5, 20, CatFill});
        }
    }
    if (s.on[Edge] && !s.ids[Edge].empty()) {
        float length = std::hypot(r.w, r.h), w = s.edgeWidth;
        float angle = std::atan2(r.h, r.w) * 57.29578f;
        bool rising = cornerX * cornerY < 0;
        // move the line half its width into the solid side
        float nx = cornerX * r.h / length, ny = cornerY * r.w / length;
        out.push_back({s.ids[Edge][0], r.x + r.w / 2 + nx * w / 2, r.y + r.h / 2 + ny * w / 2, length, w,
                       0, 0, rising ? -angle : angle, EdgeCol, 5, 30, CatEdge});
    }
    return out;
}

// A block that doesn't sit on the grid (half slabs, small blocks).
inline std::vector<Piece> planBlock(Style const& s, Rect r) {
    std::vector<Piece> out;
    float cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    if (s.on[Fill] && !s.ids[Fill].empty())
        out.push_back({s.ids[Fill][0], cx, cy, r.w, r.h, 0, 0, 0, FillCol, 5, 20, CatFill});
    if (s.on[Edge] && !s.ids[Edge].empty()) {
        float w = std::min({s.edgeWidth, r.w / 2, r.h / 2});
        int id = s.ids[Edge][0];
        out.push_back({id, cx, r.y + r.h - w / 2, r.w, w, 0, 0, 0, EdgeCol, 5, 30, CatEdge});
        out.push_back({id, cx, r.y + w / 2, r.w, w, 0, 0, 0, EdgeCol, 5, 30, CatEdge});
        out.push_back({id, r.x + w / 2, cy, w, r.h, 0, 0, 0, EdgeCol, 5, 30, CatEdge});
        out.push_back({id, r.x + r.w - w / 2, cy, w, r.h, 0, 0, 0, EdgeCol, 5, 30, CatEdge});
    }
    return out;
}

// A soft diamond behind a spike, saw, orb, pad or portal. The object itself stays visible.
inline Piece planHalo(Rect r) {
    float size = std::clamp(std::min(r.w, r.h), 8.f, 90.f);
    return {211, r.x + r.w / 2, r.y + r.h / 2, size, size, 0, 0, 45, GlowCol, -1, 1, CatGlow};
}

// A filling block (no hitbox): a darker panel with a smaller inset.
inline std::vector<Piece> planFiller(Rect r) {
    float cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    return {{211, cx, cy, r.w, r.h, 0, 0, 0, DesignCol, 5, 10, CatFiller},
            {211, cx, cy, r.w * .6f, r.h * .6f, 0, 0, 0, FillCol, 5, 11, CatFiller}};
}

struct Trigger {
    int id;       // 901 move, 1006 pulse
    float x, y;
    int target;   // group for move, color channel for pulse
    float modX;   // move only: how closely the group follows the camera
    Rgb color;    // pulse only
};

inline std::vector<Trigger> planTriggers(Style const& s, Extras const& extras, int minX, int maxX,
                                         int firstGroup, int channelBase) {
    std::vector<Trigger> out;
    if (extras.parallax && s.scene != "none") {
        out.push_back({901, 0, 615, firstGroup + CatFar, 0.9f, {}});
        out.push_back({901, 0, 645, firstGroup + CatNear, 0.75f, {}});
    }
    if (extras.pulse) {
        auto light = [](Rgb c) { return Rgb{(c.r + 255) / 2, (c.g + 255) / 2, (c.b + 255) / 2}; };
        int from = std::max(0, minX), to = std::min(maxX, from + 1200);
        for (int x = from, i = 0; x <= to; x += 12, i++) {
            int paint = i % 2 ? AccentCol : GlowCol;
            out.push_back({1006, x * 30.f + 15, 675, channelBase + paint, 0, light(s.colors[paint])});
        }
    }
    return out;
}

}  // namespace deco
