// Pure placement logic: no game code here, so it can be tested on its own.
// Sprite notes (checked against the game's sheets): 1011 is a 30x30 gradient, solid at the bottom and
// fading up; 1012 is its corner, solid at the bottom right; 693 is a solid slope with its right angle
// at the bottom right; 1888 is a soft round glow; 211 is a plain white square.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace deco {

enum Slot { Fill, Edge, Design, Top, Hanging, Center, Backdrop, Glow, Air, SlotCount };
inline const char* const SLOT_NAMES[SlotCount] = {
    "fill", "edge", "design", "top", "hanging", "center", "backdrop", "glow", "air"};

// The first PaintCount colors are chosen by the style. The rest are mixed from them, see paintOf().
enum Paint {
    FillCol, EdgeCol, DesignCol, AccentCol, GlowCol, BgCol, GroundCol, LineCol, AirCol, SceneCol, PaintCount,
    ShadeCol = PaintCount, SheenCol, CoreCol, SoftCol, HazeCol, DepthCol, TrimCol, FarCol, NearCol, FogCol, LightCol,
    TotalPaint
};
inline const char* const PAINT_NAMES[PaintCount] = {
    "fill", "edge", "design", "accent", "glow", "bg", "ground", "line", "air", "scene"};

struct Rgb { int r, g, b; };
struct Ink { Rgb color; float opacity; bool blending; };

inline const char* const SCENE_NAMES[] = {
    "none", "stars", "city", "hills", "clouds", "forest", "synth", "factory"};
inline constexpr int SceneCount = 8;

// How the inside of a structure is designed.
inline const char* const LOOK_NAMES[] = {"panels", "circuit", "lines", "texture"};
inline constexpr int LookCount = 4;

// Global switches, independent of the style preset.
struct Extras {
    bool hideLayout = true;  // hide decorated layout blocks (never hazards)
    bool hitboxes = true;    // slopes, half blocks, hazards, orbs, pads, portals
    bool fillers = true;     // no-hitbox filling blocks
    bool parallax = true;    // move triggers: background depth, drifting air deco
    bool pulse = true;       // pulse triggers on the beat
    bool sections = true;    // color triggers that shift the palette through the level
    bool keepBlack = true;   // objects that are already black are left exactly as they are
};

// Each category gets its own group and editor layer.
enum Category { CatFill, CatEdge, CatDetail, CatGlow, CatAir, CatFiller, CatNear, CatFar, CatTrigger, CatMid, CatCount };

struct Style {
    std::string name;
    std::array<Rgb, PaintCount> colors{};
    std::array<std::vector<int>, SlotCount> ids{};
    std::array<bool, SlotCount> on{};
    int spacing = 3;      // higher = less surface decoration
    float edgeWidth = 2;  // units, a block is 30
    int bgTexture = 1;
    int groundTexture = 1;
    int air = 3;                  // air filler amount, 1-10
    std::string scene = "none";   // one of SCENE_NAMES
    std::string look = "panels";  // one of LOOK_NAMES
    bool cap = false;             // grass / snow / magma layer on top of structures
};

inline Rgb mix(Rgb a, Rgb b, float t) {
    auto f = [t](int x, int y) { return std::clamp((int)std::lround(x + (y - x) * t), 0, 255); };
    return {f(a.r, b.r), f(a.g, b.g), f(a.b, b.b)};
}

// Final color, opacity and blending of every paint.
inline Ink paintOf(Style const& s, int paint) {
    auto& c = s.colors;
    Rgb white{255, 255, 255}, black{0, 0, 0};
    // Additive light washes out on bright backgrounds, so it is turned down there.
    float calm = 1 - .6f * (c[BgCol].r * .3f + c[BgCol].g * .59f + c[BgCol].b * .11f) / 255;
    switch (paint) {
        case GlowCol: return {c[GlowCol], .75f * calm, true};
        case AirCol: return {c[AirCol], .6f, true};
        case ShadeCol: return {mix(c[FillCol], c[DesignCol], .4f), 1, false};
        case SheenCol: return {mix(c[DesignCol], c[AccentCol], .25f), .6f, false};
        case CoreCol: return {c[FillCol], .55f, false};
        case SoftCol: return {c[GlowCol], .36f * calm, true};
        case HazeCol: return {mix(c[GlowCol], c[BgCol], .35f), .21f * calm, true};
        case DepthCol: return {mix(c[BgCol], c[FillCol], .55f), 1, false};
        case TrimCol: return {mix(mix(c[BgCol], c[FillCol], .55f), c[EdgeCol], .28f), 1, false};
        case FarCol: return {mix(c[BgCol], c[SceneCol], .45f), 1, false};
        case NearCol: return {mix(c[SceneCol], black, .35f), 1, false};
        case FogCol: return {mix(c[BgCol], c[GlowCol], .3f), .4f, false};
        case LightCol: return {mix(c[AccentCol], white, .45f), 1, false};
        default: return {c[paint], 1, false};
    }
}

// Rotates the hue of every color, for palette changes between sections.
inline Style shiftHue(Style s, float degrees) {
    float a = degrees * 0.01745329f, u = std::cos(a), w = std::sin(a);
    for (auto& c : s.colors) {
        float r = c.r, g = c.g, b = c.b;
        auto f = [](float v) { return std::clamp((int)std::lround(v), 0, 255); };
        c = {f((.299f + .701f * u + .168f * w) * r + (.587f - .587f * u + .330f * w) * g + (.114f - .114f * u - .497f * w) * b),
             f((.299f - .299f * u - .328f * w) * r + (.587f + .413f * u + .035f * w) * g + (.114f - .114f * u + .292f * w) * b),
             f((.299f - .300f * u + 1.25f * w) * r + (.587f - .588f * u - 1.05f * w) * g + (.114f + .886f * u - .203f * w) * b)};
    }
    return s;
}

struct Theme {
    std::string name, scene, look;
    std::array<Rgb, 9> colors;  // fill, edge, design, accent, glow, background, ground, line, scene
    std::vector<int> design, top, hanging, center, air;
    bool cap;
    int bgTexture;
};

inline std::vector<Style> buildStyles(std::vector<Theme> const& themes) {
    std::vector<Style> out;
    for (auto& t : themes) {
        Style s;
        s.name = t.name;
        for (int i = 0; i < AirCol; i++) s.colors[i] = t.colors[i];
        s.colors[SceneCol] = t.colors[8];
        s.colors[AirCol] = mix(s.colors[AccentCol], {255, 255, 255}, .4f);
        s.ids = {std::vector<int>{211}, {211}, t.design, t.top, t.hanging, t.center, {211}, {1011}, t.air};
        for (int i = 0; i < SlotCount; i++) s.on[i] = !s.ids[i].empty();
        s.on[Design] = true;  // the look draws the design even without texture objects
        s.scene = t.scene;
        s.look = t.look;
        s.cap = t.cap;
        s.bgTexture = t.bgTexture;
        out.push_back(s);
    }
    return out;
}

inline std::vector<Style> presets() {
    const std::vector<Theme> themes = {
        {"Modern", "city", "panels",
         {{{16,18,32},{225,235,255},{58,72,122},{120,165,255},{80,120,255},{38,52,110},{18,22,48},{255,255,255},{24,32,74}}},
         {}, {}, {110}, {395,396}, {1764,1767}, false, 1},
        {"Glow Neon", "synth", "lines",
         {{{10,4,26},{0,255,225},{110,20,190},{255,40,200},{0,210,255},{44,8,92},{16,4,40},{0,255,225},{86,14,130}}},
         {}, {}, {}, {53}, {1765,1766,467}, false, 1},
        {"Tech", "factory", "circuit",
         {{{14,22,32},{120,215,255},{44,92,130},{255,170,50},{40,150,255},{18,56,92},{12,26,42},{120,215,255},{14,38,64}}},
         {}, {}, {41,106,110}, {86,87}, {1767,396}, false, 1},
        {"Nature", "forest", "texture",
         {{{46,28,24},{236,255,170},{126,82,54},{104,204,66},{255,244,150},{96,190,214},{40,84,50},{236,255,170},{44,128,120}}},
         {1874,1875,1876,1877}, {406,407,408,908,909,910,939}, {106,107}, {}, {1764}, true, 1},
        {"Lava", "hills", "texture",
         {{{24,8,10},{255,196,80},{124,34,20},{255,120,24},{255,70,0},{104,20,12},{36,8,6},{255,160,50},{58,10,12}}},
         {1882,1883,1884,1885}, {1473,1496}, {41,110}, {}, {1764,1766}, true, 1},
        {"Ice", "hills", "texture",
         {{{30,60,112},{240,252,255},{104,172,226},{226,246,255},{120,210,255},{84,150,214},{44,90,150},{255,255,255},{60,112,178}}},
         {1461,1462,1463,1464}, {1473,1496}, {}, {}, {53,1764}, true, 1},
        {"Night City", "city", "panels",
         {{{14,12,28},{255,214,110},{74,52,108},{255,120,150},{255,150,70},{58,26,84},{18,12,36},{255,214,110},{26,14,48}}},
         {}, {}, {110}, {138,139}, {1764}, false, 1},
        {"Retro", "synth", "lines",
         {{{28,4,44},{255,120,210},{130,24,140},{255,210,90},{255,60,170},{110,18,104},{34,4,54},{90,235,255},{70,8,88}}},
         {}, {}, {}, {54,52}, {54,1764,1765}, false, 1},
        {"Sky", "clouds", "panels",
         {{{52,84,150},{255,255,255},{112,158,222},{255,220,130},{255,240,200},{120,186,246},{88,138,206},{255,255,255},{226,240,255}}},
         {}, {}, {110}, {395,54}, {1764,54}, false, 1},
    };
    return buildStyles(themes);
}

// More complete themes, which the chat picks by what you describe.
struct ChatTheme { std::vector<std::string> words; Theme theme; };
inline std::vector<ChatTheme> const& chatThemes() {
    static const std::vector<ChatTheme> list = {
        {{"ocean", "underwater", "sea", "water", "aqua"}, {"Ocean", "clouds", "texture",
         {{{8,30,58},{150,255,240},{30,104,140},{60,220,200},{40,200,255},{14,84,138},{8,48,88},{150,255,240},{22,106,156}}},
         {1874,1875,1876,1877}, {907,908,909,910}, {}, {}, {1764}, true, 1}},
        {{"space", "galaxy", "cosmic", "planet", "planets"}, {"Space", "stars", "panels",
         {{{12,10,26},{205,190,255},{62,50,116},{120,220,255},{130,90,255},{24,16,58},{12,10,30},{205,190,255},{60,36,104}}},
         {}, {}, {}, {395,53}, {1764,53}, false, 1}},
        {{"candy", "cute", "sweet", "kawaii"}, {"Candy", "clouds", "lines",
         {{{120,36,92},{255,255,255},{226,96,164},{140,240,255},{255,170,220},{240,150,206},{190,84,150},{255,255,255},{255,214,238}}},
         {}, {}, {}, {52,54}, {52,1764,54}, true, 1}},
        {{"desert", "sand", "egypt", "pyramid"}, {"Desert", "hills", "texture",
         {{{66,36,18},{255,240,190},{186,126,66},{240,196,110},{255,200,110},{226,160,96},{170,112,58},{255,240,190},{196,126,74}}},
         {1865,1866,1867,1868}, {1473,1496}, {41,110}, {}, {1764}, true, 1}},
        {{"toxic", "slime", "acid", "radioactive"}, {"Toxic", "factory", "circuit",
         {{{12,24,14},{190,255,70},{48,96,40},{190,90,255},{110,255,40},{26,58,30},{14,30,16},{190,255,70},{16,38,22}}},
         {}, {}, {41,106}, {86,138}, {1764,1767}, true, 1}},
        {{"haunted", "spooky", "halloween", "ghost", "horror", "graveyard"}, {"Haunted", "forest", "texture",
         {{{18,12,24},{255,170,70},{66,48,84},{140,90,190},{255,120,30},{54,34,76},{20,14,28},{255,170,70},{30,18,46}}},
         {1461,1462,1463,1464}, {406,407,408,1496}, {41,106,110}, {}, {1764,1752}, true, 1}},
        {{"christmas", "winter", "snow", "xmas"}, {"Winter", "forest", "texture",
         {{{44,26,44},{255,255,255},{132,80,86},{240,248,255},{170,220,255},{70,104,158},{150,180,214},{255,255,255},{36,62,108}}},
         {1865,1866,1867,1868}, {1473,1496}, {106,107}, {}, {1764,53}, true, 1}},
        {{"sunset", "sunrise", "beach", "summer"}, {"Sunset", "synth", "panels",
         {{{48,18,46},{255,232,190},{150,62,92},{255,190,90},{255,130,80},{214,92,92},{84,30,66},{255,232,190},{130,46,90}}},
         {}, {}, {110}, {54,181}, {1764,54}, false, 1}},
        {{"cave", "cavern", "crystal", "crystals", "underground"}, {"Crystal Cave", "hills", "texture",
         {{{22,14,44},{220,190,255},{84,62,140},{90,240,255},{160,90,255},{46,28,88},{20,14,42},{220,190,255},{26,16,54}}},
         {1461,1462,1463,1464}, {1473,1496}, {41,110}, {}, {53,1764}, false, 1}},
        {{"jungle", "rainforest", "swamp"}, {"Jungle", "forest", "texture",
         {{{28,34,22},{220,255,130},{84,92,52},{60,170,60},{190,255,90},{54,122,84},{24,58,34},{220,255,130},{20,72,56}}},
         {1865,1866,1867,1868}, {406,407,907,908,909,939}, {106,107}, {}, {1764}, true, 1}},
        {{"steampunk", "clockwork", "gears", "bronze"}, {"Steampunk", "factory", "panels",
         {{{34,20,12},{255,214,140},{122,78,42},{90,220,200},{255,160,70},{98,66,46},{44,28,18},{255,214,140},{62,38,26}}},
         {}, {}, {41,106,110}, {86,87,181}, {1767,1764}, false, 1}},
        {{"cyberpunk", "cyber", "hacker", "matrix"}, {"Cyberpunk", "city", "circuit",
         {{{10,10,20},{255,240,60},{40,70,100},{255,40,130},{0,230,255},{30,18,62},{12,10,26},{255,240,60},{18,12,40}}},
         {}, {}, {110}, {395,138}, {1765,1767}, false, 1}},
        {{"castle", "medieval", "dungeon", "kingdom"}, {"Castle", "hills", "texture",
         {{{28,28,38},{240,226,190},{98,100,122},{200,70,70},{255,180,90},{70,84,124},{40,46,62},{240,226,190},{44,54,86}}},
         {1865,1866,1867,1868}, {1496,408}, {41,106,110}, {}, {1764}, false, 1}},
        {{"sakura", "cherry", "blossom", "japan", "japanese"}, {"Sakura", "hills", "texture",
         {{{52,26,44},{255,236,244},{128,72,92},{255,150,196},{255,180,214},{150,130,196},{110,64,98},{255,236,244},{112,90,160}}},
         {1878,1879,1880,1881}, {908,909,910,939}, {106,107}, {}, {1764}, true, 1}},
        {{"gold", "golden", "royal", "luxury", "rich"}, {"Royal", "stars", "panels",
         {{{24,12,36},{255,222,120},{92,46,116},{255,200,70},{255,180,60},{62,24,88},{30,14,44},{255,222,120},{38,16,58}}},
         {}, {}, {110}, {53,54,181}, {53,1764}, false, 1}},
        {{"hell", "demon", "blood", "inferno"}, {"Inferno", "hills", "panels",
         {{{14,4,8},{255,80,60},{86,16,26},{255,170,60},{255,30,20},{70,8,18},{20,4,8},{255,80,60},{30,4,12}}},
         {}, {}, {41,110}, {138,1752}, {1766,1764}, false, 1}},
        {{"heaven", "angel", "holy", "dream", "dreamy"}, {"Heaven", "clouds", "panels",
         {{{150,120,70},{255,255,255},{224,196,140},{120,190,255},{255,240,190},{220,206,226},{206,184,150},{255,255,255},{255,250,240}}},
         {}, {}, {}, {54,181}, {54,1764}, false, 1}},
    };
    return list;
}

inline float luma(Rgb c) { return (c.r * .299f + c.g * .587f + c.b * .114f) / 255; }
// Same hue, different brightness.
inline Rgb withLuma(Rgb c, float target) {
    float now = luma(c);
    if (now > target) return mix(c, {0, 0, 0}, 1 - target / now);
    return mix(c, {255, 255, 255}, (target - now) / std::max(1 - now, .001f));
}

// Turns a style chosen by an AI into one that reads well in play: dark blocks, bright outline,
// a background that stays behind, and every part the chosen look needs. Good styles pass unchanged.
inline void polish(Style& s) {
    auto& c = s.colors;
    if (luma(c[FillCol]) > .5f) c[FillCol] = withLuma(c[FillCol], .5f);
    if (luma(c[EdgeCol]) < luma(c[FillCol]) + .32f) c[EdgeCol] = withLuma(c[EdgeCol], std::min(.95f, luma(c[FillCol]) + .5f));
    float low = luma(c[FillCol]) + .05f, high = luma(c[EdgeCol]) - .1f;
    if (luma(c[DesignCol]) < low) c[DesignCol] = withLuma(c[DesignCol], low + .05f);
    if (luma(c[DesignCol]) > high) c[DesignCol] = withLuma(c[DesignCol], high - .05f);
    if (luma(c[AccentCol]) < luma(c[FillCol]) + .1f) c[AccentCol] = withLuma(c[AccentCol], luma(c[FillCol]) + .35f);
    if (luma(c[BgCol]) > .88f) c[BgCol] = withLuma(c[BgCol], .88f);
    if (luma(c[GlowCol]) < .12f) c[GlowCol] = withLuma(c[GlowCol], .35f);
    // scenery may not stand out more than the blocks do; clouds are meant to be bright
    float gap = luma(c[SceneCol]) - luma(c[BgCol]);
    if (s.scene != "clouds" && std::fabs(gap) > .3f) c[SceneCol] = withLuma(c[SceneCol], std::max(.02f, luma(c[BgCol]) * .6f));
}
// Fills in what a look can't do without.
inline void complete(Style& s) {
    if (s.look == "texture" && s.ids[Design].empty()) s.ids[Design] = {1882, 1883, 1884, 1885};
    for (int slot : {Fill, Edge})
        if (s.ids[slot].empty()) s.ids[slot] = {211};
}

inline float hueOf(Rgb c) {
    float r = c.r, g = c.g, b = c.b;
    return std::atan2(1.7320508f * (g - b), 2 * r - g - b) * 57.29578f;
}
// Turns the whole palette so its glow lands on the given color.
inline Style tint(Style const& s, Rgb target) { return shiftHue(s, hueOf(target) - hueOf(s.colors[GlowCol])); }

struct Piece {
    int id;
    float x, y;      // level coordinates (what goes in the save string)
    float w, h;      // stretch to this size; 0 = keep proportions
    float fit;       // if w/h are 0: shrink so the object fits in this size
    int anchor;      // -1 sits on y, 0 centered on y, 1 hangs from y
    float rotation;  // clockwise degrees
    int paint;       // a Paint value
    int zLayer, zOrder;
    int category = CatDetail;
    bool flipX = false, flipY = false;
};

// Objects whose sprite is assembled from parts report no useful size of their own.
inline float nativeSize(int id) {
    return id == 1888 ? 60.f : id == 1886 ? 40.f : id == 1887 ? 20.f : 0.f;
}

struct Rect { float x, y, w, h; };  // bottom left corner and size, level coordinates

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
inline bool chance(int x, int y, int salt, int percent) {
    return (int)((noise(x + salt * 131, y - salt * 57) >> 5) % 100) < percent;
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

struct Slope { Rect box; int cornerX, cornerY; };

// Collects pieces. Every shape below is built from these few helpers.
struct Painter {
    std::vector<Piece> out;
    int z = 5, cat = CatDetail;

    Piece& box(float x, float y, float w, float h, int paint, int order, float rot = 0, int id = 211) {
        out.push_back({id, x, y, w, h, 0, 0, rot, paint, z, order, cat});
        return out.back();
    }
    // Gradient over the rectangle, solid on the given side: 0 bottom, 1 left, 2 top, 3 right.
    void fade(Rect r, int solidSide, int paint, int order) {
        bool turned = solidSide % 2;
        box(r.x + r.w / 2, r.y + r.h / 2, turned ? r.h : r.w, turned ? r.w : r.h, paint, order, solidSide * 90.f, 1011);
    }
    void orb(float x, float y, float size, int paint, int order) { box(x, y, size, size, paint, order, 0, 1888); }
    void line(float x0, float y0, float x1, float y1, float w, int paint, int order) {
        box((x0 + x1) / 2, (y0 + y1) / 2, std::hypot(x1 - x0, y1 - y0), w, paint, order,
            -std::atan2(y1 - y0, x1 - x0) * 57.29578f);
    }
    void frame(Rect r, float w, int paint, int order) {
        box(r.x + r.w / 2, r.y + r.h - w / 2, r.w, w, paint, order);
        box(r.x + r.w / 2, r.y + w / 2, r.w, w, paint, order);
        box(r.x + w / 2, r.y + r.h / 2, w, r.h - 2 * w, paint, order);
        box(r.x + r.w - w / 2, r.y + r.h / 2, w, r.h - 2 * w, paint, order);
    }
    Piece& prop(int id, float x, float y, float fit, int anchor, int paint, int order, float rot = 0) {
        out.push_back({id, x, y, 0, 0, fit, anchor, rot, paint, z, order, cat});
        return out.back();
    }
};

// One connected silhouette on the grid, with everything needed to trace its outside.
struct Shape {
    Cells const& cells;
    std::set<std::array<int, 3>> closed;  // faces (x, y, side) covered by a slope; side 0 up, 1 right, 2 down, 3 left

    bool has(int x, int y) const { return cells.count({x, y}) > 0; }
    bool open(int x, int y, int side) const {
        static const int dx[] = {0, 1, 0, -1}, dy[] = {1, 0, -1, 0};
        return !has(x + dx[side], y + dy[side]) && !closed.count({x, y, side});
    }

    // Straight stretches of outline. `from`..`to` runs along x (up, down) or y (left, right).
    // The bend at each end is 1 for an outer corner, -1 for an inner corner, 0 where it simply goes on.
    struct Run { int side, at, from, to, bendFrom, bendTo; };
    std::vector<Run> runs(int maxLength = 10) const {
        std::vector<Run> out;
        for (int side = 0; side < 4; side++) {
            bool flat = side % 2 == 0;
            int ox = side == 1 ? 1 : side == 3 ? -1 : 0, oy = side == 0 ? 1 : side == 2 ? -1 : 0;
            std::vector<std::pair<int, int>> faces;  // (line, position along it)
            for (auto& [x, y] : cells)
                if (open(x, y, side)) faces.push_back(flat ? std::pair{y, x} : std::pair{x, y});
            std::sort(faces.begin(), faces.end());
            auto bend = [&](int line, int along, int step) {
                int x = flat ? along + step : line, y = flat ? line : along + step;
                if (!has(x, y)) return 1;
                return has(x + ox, y + oy) ? -1 : 0;
            };
            for (size_t i = 0; i < faces.size();) {
                size_t j = i;
                while (j + 1 < faces.size() && faces[j + 1].first == faces[i].first &&
                       faces[j + 1].second == faces[j].second + 1) j++;
                int first = faces[i].second, last = faces[j].second, line = faces[i].first;
                for (int a = first; a <= last; a += maxLength) {
                    int b = std::min(a + maxLength - 1, last);
                    out.push_back({side, line, a, b, a == first ? bend(line, first, -1) : 0, b == last ? bend(line, last, 1) : 0});
                }
                i = j + 1;
            }
        }
        return out;
    }

    // Traces the outline `inset` units inside the shape (negative = outside).
    void contour(Painter& p, float inset, float width, int paint, int order, int id = 211) const {
        for (auto& r : runs()) {
            float mid = inset + width / 2;
            float a = r.from * 30.f + (r.bendFrom > 0 ? inset : r.bendFrom < 0 ? -inset - width : 0);
            float b = r.to * 30.f + 30 - (r.bendTo > 0 ? inset : r.bendTo < 0 ? -inset - width : 0);
            if (b <= a) continue;
            float line = r.at * 30.f + (r.side < 2 ? 30 - mid : mid);
            if (r.side % 2 == 0) p.box((a + b) / 2, line, b - a, width, paint, order, 0, id);
            else p.box(line, (a + b) / 2, width, b - a, paint, order, 0, id);
        }
    }

    // Soft light around the outside, with rounded corners.
    void glow(Painter& p, float size, int paint, int order) const {
        static const float turn[] = {0, 90, 180, 270};
        for (auto& r : runs()) {
            float a = r.from * 30.f, b = r.to * 30.f + 30, length = b - a;
            float line = r.at * 30.f + (r.side < 2 ? 30 + size / 2 : -size / 2);
            bool flat = r.side % 2 == 0;
            if (r.side == 2 && r.at <= 0) continue;  // resting on the ground
            p.box(flat ? (a + b) / 2 : line, flat ? line : (a + b) / 2, length, size, paint, order, turn[r.side], 1011);
            if (!flat) continue;
            bool up = r.side == 0;
            if (r.bendFrom > 0) p.box(a - size / 2, line, size, size, paint, order, up ? 0 : 270, 1012);
            if (r.bendTo > 0) p.box(b + size / 2, line, size, size, paint, order, up ? 90 : 180, 1012);
        }
    }

    // Gradient from the outline inwards.
    void innerGlow(Painter& p, int side, float depth, int paint, int order) const {
        for (auto& r : runs()) {
            if (r.side != side) continue;
            float a = r.from * 30.f, length = (r.to - r.from + 1) * 30.f, line = r.at * 30.f;
            if (side == 0) p.fade({a, line + 30 - depth, length, depth}, 2, paint, order);
            if (side == 1) p.fade({line + 30 - depth, a, depth, length}, 3, paint, order);
            if (side == 2) p.fade({a, line, length, depth}, 0, paint, order);
            if (side == 3) p.fade({line, a, depth, length}, 1, paint, order);
        }
    }

    // How many cells deep inside the shape a cell is: 0 touches the outside.
    int depth(int x, int y, int limit = 3) const {
        for (int d = 1; d <= limit; d++)
            for (int dx = -d; dx <= d; dx++)
                for (int dy = -d; dy <= d; dy++)
                    if (std::max(std::abs(dx), std::abs(dy)) == d && !has(x + dx, y + dy)) return d - 1;
        return limit;
    }
};

// Splits cells into as few rectangles as practical. Returns x, y, width, height in cells.
inline std::vector<std::array<int, 4>> rectangles(Cells cells, int limit = 10) {
    std::vector<std::array<int, 4>> out;
    while (!cells.empty()) {
        auto [x, y] = *cells.begin();
        int h = 1, w = 1;
        while (h < limit && cells.count({x, y + h})) h++;
        for (bool ok = true; w < limit; w++) {
            for (int i = 0; i < h && ok; i++) ok = cells.count({x + w, y + i}) > 0;
            if (!ok) break;
        }
        for (int i = 0; i < w; i++)
            for (int j = 0; j < h; j++) cells.erase({x + i, y + j});
        out.push_back({x, y, w, h});
    }
    return out;
}

// ---- Looks: what the inside of a structure is made of ----

// Modern block design: panels of mixed sizes with frames, vents, bolts, lights and emblems.
inline void lookPanels(Painter& p, Style const& s, Cells const& solid) {
    static const std::array<std::array<int, 2>, 7> sizes = {{{3, 2}, {2, 2}, {3, 1}, {1, 3}, {2, 1}, {1, 2}, {1, 1}}};
    Cells left = solid;
    bool emblems = s.on[Center] && !s.ids[Center].empty();
    for (auto& [x, y] : solid) {
        if (!left.count({x, y})) continue;
        unsigned h = noise(x, y);
        int w = 1, t = 1;
        for (size_t i = h % 4; i < sizes.size(); i++) {
            bool fits = true;
            for (int a = 0; a < sizes[i][0]; a++)
                for (int b = 0; b < sizes[i][1]; b++) fits = fits && left.count({x + a, y + b});
            if (!fits) continue;
            w = sizes[i][0];
            t = sizes[i][1];
            break;
        }
        for (int a = 0; a < w; a++)
            for (int b = 0; b < t; b++) left.erase({x + a, y + b});

        Rect r{x * 30.f + 4, y * 30.f + 4, w * 30.f - 8, t * 30.f - 8};
        float cx = r.x + r.w / 2, cy = r.y + r.h / 2;
        bool lit = chance(x, y, 3, 16);
        p.box(cx, cy, r.w, r.h, ShadeCol, 22);
        p.fade(r, 2, lit ? AccentCol : SheenCol, 23);
        p.frame(r, 1, lit ? LightCol : DesignCol, 24);

        int kind = (h >> 9) % 4;
        if (w >= 2 && t >= 2) {
            float size = std::min(r.w, r.h) * .72f;
            if (emblems && kind != 0) {
                p.orb(cx, cy, size * 1.7f, SoftCol, 25);
                p.prop(s.ids[Center][(h >> 4) % s.ids[Center].size()], cx, cy, size, 0, lit ? LightCol : AccentCol, 26);
                p.box(cx, cy, 5, 5, LightCol, 27, 45);
            } else {
                p.frame({r.x + 6, r.y + 6, r.w - 12, r.h - 12}, 1.5f, AccentCol, 26);
                p.line(r.x + 7, r.y + 7, r.x + r.w - 7, r.y + r.h - 7, 1.5f, DesignCol, 25);
                p.line(r.x + 7, r.y + r.h - 7, r.x + r.w - 7, r.y + 7, 1.5f, DesignCol, 25);
            }
            for (int i = 0; i < 4; i++)  // bolts
                p.box(r.x + (i % 2 ? r.w - 4 : 4), r.y + (i / 2 ? r.h - 4 : 4), 2.5f, 2.5f, LightCol, 27);
        } else if (w * t >= 2) {
            bool wide = w > t;
            float length = (wide ? r.w : r.h);
            if (kind < 2) {  // vent
                int n = (int)(length / 9);
                for (int i = 0; i < n; i++) {
                    float o = -length / 2 + length * (i + .5f) / n;
                    p.box(wide ? cx + o : cx, wide ? cy : cy + o, wide ? 2.5f : 12, wide ? 12 : 2.5f, kind ? FillCol : DesignCol, 26);
                }
            } else {  // light strip
                p.box(cx, cy, wide ? length * .6f : 3, wide ? 3 : length * .6f, LightCol, 27);
                p.box(cx, cy, wide ? length * .6f + 4 : 7, wide ? 7 : length * .6f + 4, AccentCol, 26);
                p.orb(cx, cy, wide ? length * .9f : 30, SoftCol, 25);
                if (wide) p.out.back().h = 30; else p.out.back().h = length * .9f;
            }
        } else if (kind == 0) {
            p.box(cx, cy, 9, 9, AccentCol, 26, 45);
            p.box(cx, cy, 5, 5, FillCol, 27, 45);
        } else if (kind == 1) {
            p.frame({cx - 6, cy - 6, 12, 12}, 1.5f, AccentCol, 26);
        } else if (kind == 2) {
            for (int i = -1; i <= 1; i++) p.box(cx, cy + i * 5, 12, 1.5f, AccentCol, 26);
        }
    }
}

// Circuit board: neighboring cells are wired together at random, with lit nodes.
inline void lookCircuit(Painter& p, Style const& s, Shape const& shape) {
    auto wired = [&](int x, int y, bool right) {
        return shape.has(x, y) && shape.has(x + right, y + !right) && chance(x, y, right ? 11 : 12, 56);
    };
    bool emblems = s.on[Center] && !s.ids[Center].empty();
    for (auto& [x, y] : shape.cells) {
        float cx = x * 30.f + 15, cy = y * 30.f + 15;
        bool link[4] = {wired(x, y, false), wired(x, y, true), wired(x, y - 1, false), wired(x - 1, y, true)};
        int n = link[0] + link[1] + link[2] + link[3];
        if (x % 4 == 1 && y % 3 == 1 && emblems && shape.depth(x, y) >= 1) {
            p.orb(cx, cy, 100, SoftCol, 24);
            p.prop(s.ids[Center][noise(x, y) % s.ids[Center].size()], cx, cy, 54, 0, AccentCol, 27);
            p.box(cx, cy, 6, 6, LightCol, 28, 45);
            continue;
        }
        if (chance(x, y, 5, 22)) {
            p.box(cx, cy, 20, 20, ShadeCol, 22);
            p.fade({cx - 10, cy - 10, 20, 20}, 2, SheenCol, 23);
            p.frame({cx - 10, cy - 10, 20, 20}, 1, DesignCol, 24);
        }
        static const float dx[] = {0, 1, 0, -1}, dy[] = {1, 0, -1, 0};
        for (int i = 0; i < 4; i++)
            if (link[i]) p.box(cx + dx[i] * 7.5f, cy + dy[i] * 7.5f, i % 2 ? 15 : 2, i % 2 ? 2 : 15, DesignCol, 25);
        if (!n) continue;
        bool lit = chance(x, y, 6, n == 1 ? 60 : 18);
        p.box(cx, cy, lit ? 8 : 6, lit ? 8 : 6, lit ? LightCol : DesignCol, 26, 0, 1764);
        if (lit) p.orb(cx, cy, 34, GlowCol, 25);
    }
}

// Neon: nested outlines that follow the silhouette, fading towards the middle.
inline void lookLines(Painter& p, Style const& s, Shape const& shape) {
    shape.contour(p, 6, 1.5f, AccentCol, 27);
    shape.contour(p, 11, 1, DesignCol, 26);
    for (int side = 0; side < 4; side++) shape.innerGlow(p, side, side ? 16 : 30, SheenCol, 23);
    bool emblems = s.on[Center] && !s.ids[Center].empty();
    for (auto& [x, y] : shape.cells) {
        int d = shape.depth(x, y);
        float cx = x * 30.f + 15, cy = y * 30.f + 15;
        if (d >= 1 && x % 4 == 1 && y % 3 == 1 && emblems) {
            p.orb(cx, cy, 90, SoftCol, 24);
            p.frame({cx - 24, cy - 24, 48, 48}, 1.5f, DesignCol, 25);
            p.prop(s.ids[Center][noise(x, y) % s.ids[Center].size()], cx, cy, 34, 0, AccentCol, 26);
            p.prop(s.ids[Center][noise(x, y) % s.ids[Center].size()], cx, cy, 20, 0, FillCol, 27);
        } else if (d >= 1) {  // diagonal hatching
            bool emblem = x % 4 != 3 && y % 3 != 2 && emblems && shape.depth(x / 4 * 4 + 1, y / 3 * 3 + 1) >= 1;
            if (emblem) continue;
            p.line(cx - 15, cy - 15, cx + 15, cy + 15, 1, DesignCol, 24);
            if (chance(x, y, 4, 30)) p.box(cx, cy, 5, 5, LightCol, 25, 45);
        }
    }
}

// Natural blocks: textured rim, dark core.
inline void lookTexture(Painter& p, Style const& s, Shape const& shape) {
    if (!s.ids[Design].empty())
        for (auto& [x, y] : shape.cells) {
            int d = shape.depth(x, y, 2);
            if (d >= 2) continue;
            unsigned h = noise(x, y);
            auto& ids = s.ids[Design];
            p.box(x * 30.f + 15, y * 30.f + 15, 30, 30, DesignCol, 22, 0, ids[h % ids.size()]);
            p.out.back().flipX = (h >> 8) & 1;
        }
    Cells core;
    for (auto& [x, y] : shape.cells)
        if (shape.depth(x, y, 1) >= 1) core.insert({x, y});
    for (auto& [x, y, w, h] : rectangles(core))
        p.box((x + w / 2.f) * 30, (y + h / 2.f) * 30, w * 30.f, h * 30.f, CoreCol, 23);
    Shape{core, {}}.glow(p, 22, CoreCol, 23);
    shape.innerGlow(p, 0, 40, SheenCol, 24);
    shape.innerGlow(p, 2, 24, CoreCol, 24);
}

// Grass, snow or magma lying on the top faces, with drips of different lengths.
inline void drawCap(Painter& p, Shape const& shape) {
    for (auto& r : shape.runs()) {
        if (r.side != 0) continue;
        float a = r.from * 30.f - (r.bendFrom > 0 ? 2 : 0), b = r.to * 30.f + 30 + (r.bendTo > 0 ? 2 : 0), y = r.at * 30.f + 30;
        p.box((a + b) / 2, y - 2.5f, b - a, 7, AccentCol, 32);
        p.box((a + b) / 2, y + .5f, b - a, 1.5f, EdgeCol, 33);
        for (float x = a + 5; x < b - 3; ) {
            unsigned h = noise((int)x, r.at);
            float w = 7.f + h % 6, drop = 3.f + (h >> 6) % 8;
            p.box(x, y - 5 - drop / 2, w, drop + 1, AccentCol, 32);
            p.box(x, y - 5 - drop, w, w, AccentCol, 32, 0, 1764);
            x += w + 5 + (h >> 11) % 9;
        }
    }
}

// Slopes: one clean triangle, shading, outline and glow along the incline.
inline void drawSlope(Painter& p, Style const& s, Slope const& slope, Cells const& solid) {
    Rect r = slope.box;
    int cx = slope.cornerX, cy = slope.cornerY;
    if (r.w <= 0 || r.h <= 0 || !cx || !cy) return;
    float mx = r.x + r.w / 2, my = r.y + r.h / 2;
    auto triangle = [&](float w, float h, int paint, int order) {
        // keeps the right angle in its corner while shrinking
        auto& t = p.box(mx + cx * (r.w - w) / 2, my + cy * (r.h - h) / 2, w, h, paint, order, 0, 693);
        t.flipX = cx < 0;
        t.flipY = cy > 0;
    };
    float length = std::hypot(r.w, r.h), ux = r.w / length, uy = r.h / length;
    bool rising = cx * cy < 0;
    float nx = cx * uy, ny = cy * ux;  // points into the solid side
    auto along = [&](float inset, float width, float cut, int paint, int order) {
        float ox = mx + nx * inset, oy = my + ny * inset, half = length / 2 - cut, dy = rising ? uy : -uy;
        p.line(ox - ux * half, oy - dy * half, ox + ux * half, oy + dy * half, width, paint, order);
    };
    if (s.on[Fill]) {
        p.cat = CatFill;
        triangle(r.w, r.h, FillCol, 20);
    }
    if (s.on[Design]) {
        p.cat = CatDetail;
        if (s.look == "texture") triangle(r.w, r.h, ShadeCol, 22);
        if (s.look == "panels") {
            triangle(r.w * .72f, r.h * .72f, ShadeCol, 22);
            triangle(r.w * .48f, r.h * .48f, SheenCol, 23);
        }
        float cut = length * .17f;
        along(6.5f, 1.2f, cut, AccentCol, 26);
    }
    if (s.on[Edge]) {
        p.cat = CatEdge;
        float w = s.edgeWidth;
        bool floor = cy < 0 && s.cap;
        along(w / 2, floor ? w + 4 : w, 0, floor ? AccentCol : EdgeCol, 31);
        if (floor) along(-.5f, 1.5f, 0, EdgeCol, 33);
        // the straight sides, unless a block continues there
        int side = (int)std::floor((cx > 0 ? r.x + r.w + 5 : r.x - 5) / 30);
        int level = (int)std::floor((cy < 0 ? r.y - 5 : r.y + r.h + 5) / 30);
        if (!solid.count({side, (int)std::floor(my / 30)}))
            p.box(cx > 0 ? r.x + r.w - w / 2 : r.x + w / 2, my, w, r.h, EdgeCol, 30);
        if (level >= 0 && !solid.count({(int)std::floor(mx / 30), level}))
            p.box(mx, cy < 0 ? r.y + w / 2 : r.y + r.h - w / 2, r.w, w, EdgeCol, 30);
    }
    if (s.on[Glow]) {
        p.cat = CatGlow;
        int z = p.z;
        p.z = 1;
        float size = 16, angle = std::atan2(rising ? uy : -uy, ux) * 57.29578f;
        p.box(mx - nx * size / 2, my - ny * size / 2, length, size, SoftCol, 0, -angle + (cy < 0 ? 0 : 180), 1011);
        p.z = z;
    }
}

// solid: cells to decorate. taken: cells that already hold any object.
// Same input always gives the same output.
inline std::vector<Piece> plan(Style const& s, Cells const& solid, Cells const& taken,
                               std::vector<Slope> const& slopes = {}) {
    Painter p;
    Shape shape{solid, {}};
    Cells ramps;
    for (auto& slope : slopes) {  // a slope resting against a block hides that part of the outline
        auto& r = slope.box;
        for (auto& [x, y] : cellsCovered(r.x, r.y, r.w, r.h)) {
            ramps.insert({x, y});
            shape.closed.insert({x, slope.cornerY < 0 ? y - 1 : y + 1, slope.cornerY < 0 ? 0 : 2});
            shape.closed.insert({slope.cornerX > 0 ? x + 1 : x - 1, y, slope.cornerX > 0 ? 3 : 1});
        }
    }
    auto has = [&](int x, int y) { return solid.count({x, y}) > 0; };
    auto free = [&](int x, int y) { return y >= 0 && !has(x, y) && !taken.count({x, y}) && !ramps.count({x, y}); };
    auto use = [&](int slot) { return s.on[slot] && !s.ids[slot].empty(); };
    auto cx = [](int v) { return v * 30.f + 15; };
    int every = std::max(1, s.spacing);

    if (use(Fill)) {
        p.cat = CatFill;
        for (auto& [x, y, w, h] : rectangles(solid))
            p.box((x + w / 2.f) * 30, (y + h / 2.f) * 30, w * 30.f, h * 30.f, FillCol, 20, 0, s.ids[Fill][0]);
    }

    if (s.on[Design]) {
        p.cat = CatDetail;
        if (s.look == "circuit") {
            shape.innerGlow(p, 0, 45, SheenCol, 21);
            lookCircuit(p, s, shape);
        } else if (s.look == "lines") lookLines(p, s, shape);
        else if (s.look == "texture") lookTexture(p, s, shape);
        else lookPanels(p, s, solid);
    }

    if (use(Edge)) {
        p.cat = CatEdge;
        float w = s.edgeWidth;
        shape.contour(p, w, 1.5f, FillCol, 29, s.ids[Edge][0]);  // dark gap that makes the outline pop
        shape.contour(p, 0, w, EdgeCol, 30, s.ids[Edge][0]);
        if (s.cap) drawCap(p, shape);
    }

    if (use(Glow)) {
        p.cat = CatGlow;
        p.z = 1;
        shape.glow(p, 24, SoftCol, 0);
        p.z = 5;
    }
    for (auto& slope : slopes) drawSlope(p, s, slope, solid);

    // Things growing on top, in loose clumps.
    p.cat = CatDetail;
    p.z = 1;
    if (use(Top))
        for (auto& [x, y] : solid) {
            if (!free(x, y + 1)) continue;
            auto& ids = s.ids[Top];
            for (int i = 0; i < 3; i++) {
                unsigned h = noise(x * 3 + i, y + 77);
                int density = chance(x / 3, y, 21, 55) ? 210 : 90;
                if ((int)(h % 100) >= density / (every + 1)) continue;
                auto& piece = p.prop(ids[(h >> 7) % ids.size()], x * 30.f + 5 + i * 10, y * 30.f + 29, 16.f + (h >> 14) % 12,
                                     -1, (h >> 20) % 3 ? AccentCol : LightCol, 5 + i);
                piece.flipX = (h >> 18) & 1;
            }
        }

    // Hanging chains and lamps under ceilings and platforms.
    if (use(Hanging) || (s.on[Hanging] && s.look != "texture"))
        for (auto& [x, y] : solid) {
            if (!free(x, y - 1) || !free(x, y - 2) || !chance(x, y, 31, 75 / every)) continue;
            unsigned h = noise(x, y + 5);
            float px = cx(x) + (int)(h % 9) - 4, top = y * 30.f;
            if (use(Hanging) && h % 3) {
                // chain sprites have their mount at the bottom, so they hang upside down
                p.prop(s.ids[Hanging][(h >> 6) % s.ids[Hanging].size()], px, top, 52, 1, TrimCol, 4, 180);
            } else {
                float drop = 14.f + (h >> 9) % 20;
                p.box(px, top - drop / 2, 1.5f, drop, TrimCol, 4);
                p.box(px, top - drop, 6, 6, LightCol, 6, 45);
                p.orb(px, top - drop, 46, GlowCol, 3);
            }
        }

    // Depth: dim structures standing behind the layout, and trusses that carry floating platforms.
    if (use(Backdrop)) {
        p.z = -3;
        std::map<int, int> lowest;
        for (auto& [x, y] : solid)
            if (!lowest.count(x)) lowest[x] = y;
        for (auto& [x, y] : lowest) {
            int height = 0;
            while (y - 1 - height >= 0 && free(x, y - 1 - height)) height++;
            bool grounded = y - height == 0 || has(x, y - 1 - height);
            bool end = !has(x - 1, y) || !has(x + 1, y);
            if (!grounded || height < 2 || height > 14 || !(end ? chance(x, y, 41, 70) : x % 6 == 2)) continue;
            float bottom = (y - height) * 30.f, top = y * 30.f, mid = (bottom + top) / 2;
            p.box(cx(x), mid, 22, top - bottom, DepthCol, 3);
            if (s.look == "texture") {  // a rock pillar instead of a steel truss
                for (int i = 0; i < height && !s.ids[Design].empty(); i++)
                    p.box(cx(x), bottom + i * 30 + 15, 22, 30, DepthCol, 4, 0, s.ids[Design][noise(x, i) % s.ids[Design].size()]);
                p.fade({cx(x) - 11, bottom, 22, top - bottom}, 2, CoreCol, 6);
                p.fade({cx(x), bottom, 11, top - bottom}, 3, CoreCol, 6);
                continue;
            }
            p.box(cx(x) - 10, mid, 2, top - bottom, TrimCol, 5);
            p.box(cx(x) + 10, mid, 2, top - bottom, TrimCol, 5);
            for (int i = 0; i < height; i++) {
                float b = bottom + i * 30;
                p.line(cx(x) - 9, b + (i % 2 ? 30 : 0), cx(x) + 9, b + (i % 2 ? 0 : 30), 2, TrimCol, 4);
                p.box(cx(x), b, 20, 2, TrimCol, 5);
            }
            p.fade({cx(x) - 11, std::max(bottom, top - 90), 22, std::min(90.f, top - bottom)}, 2, CoreCol, 6);
        }
        // towers rising behind the blocks
        for (auto& r : shape.runs(1000)) {
            if (r.side != 0 || s.look == "texture") continue;
            for (int x = r.from; x <= r.to;) {
                unsigned h = noise(x, r.at + 9);
                int w = 2 + h % 3, rise = 1 + (h >> 5) % 3;
                if (x + w - 1 > r.to) break;
                if (chance(x, r.at, 43, 42)) {
                    float left = x * 30.f + 4, width = w * 30.f - 8, base = r.at * 30.f + 15, height = rise * 30.f + 8;
                    p.box(left + width / 2, base + height / 2, width, height, DepthCol, 0);
                    p.frame({left, base, width, height}, 1.5f, TrimCol, 1);
                    p.box(left + width / 2, base + height - 7, width - 12, 2, TrimCol, 1);
                    if ((h >> 9) % 2) p.box(left + 10, base + height + 7, 2, 14, TrimCol, 0);
                }
                x += w + 1 + (h >> 12) % 3;
            }
        }
    }

    // Air: clusters around the layout, never an even sprinkle.
    if (use(Air) && !solid.empty()) {
        p.cat = CatAir;
        p.z = -3;
        int minX = solid.begin()->first, maxX = solid.rbegin()->first, minY = solid.begin()->second, maxY = minY;
        for (auto& [x, y] : solid) { minY = std::min(minY, y); maxY = std::max(maxY, y); }
        for (int x = minX; x <= maxX; x++)
            for (int y = std::max(0, minY - 3); y <= maxY + 6; y++) {
                if (!free(x, y)) continue;
                unsigned h = noise(x, y);
                int density = chance(x / 4, y / 3, 51, 45) ? s.air * 6 : s.air;
                if ((int)(h % 100) < density) {
                    float size = 4.f + (h >> 8) % 7;
                    bool plain = (h >> 24) % 2;
                    p.prop(s.ids[Air][(h >> 4) % s.ids[Air].size()], x * 30.f + 5 + (h >> 12) % 21, y * 30.f + 5 + (h >> 18) % 21,
                           size, 0, AirCol, 8, plain ? 0.f : (float)((h >> 10) % 4 * 15));
                }
                if (chance(x, y, 52, 1 + s.air / 2)) p.orb(cx(x), cx(y), 60.f + h % 90, HazeCol, 7);
            }
    }
    return p.out;
}

// A block that doesn't sit on the grid (half slabs, small blocks).
inline std::vector<Piece> planBlock(Style const& s, Rect r) {
    Painter p;
    float cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    if (s.on[Fill]) {
        p.cat = CatFill;
        p.box(cx, cy, r.w, r.h, FillCol, 20);
        p.cat = CatDetail;
        p.fade(r, 2, SheenCol, 23);
    }
    if (s.on[Design] && r.w >= 14 && r.h >= 12)
        p.frame({r.x + 4, r.y + 4, r.w - 8, r.h - 8}, 1, AccentCol, 26);
    if (s.on[Edge]) {
        p.cat = CatEdge;
        p.frame(r, std::min({s.edgeWidth, r.w / 4, r.h / 4}), EdgeCol, 30);
        if (s.cap) p.box(cx, r.y + r.h - 2, r.w + 2, 5, AccentCol, 32);
    }
    if (s.on[Glow]) {
        p.cat = CatGlow;
        p.z = 1;
        p.fade({r.x, r.y + r.h, r.w, 18}, 0, SoftCol, 0);
        p.fade({r.x, r.y - 18, r.w, 18}, 2, SoftCol, 0);
        p.fade({r.x - 18, r.y, 18, r.h}, 3, SoftCol, 0);
        p.fade({r.x + r.w, r.y, 18, r.h}, 1, SoftCol, 0);
        p.box(r.x - 9, r.y + r.h + 9, 18, 18, SoftCol, 0, 0, 1012);
        p.box(r.x + r.w + 9, r.y + r.h + 9, 18, 18, SoftCol, 0, 90, 1012);
        p.box(r.x + r.w + 9, r.y - 9, 18, 18, SoftCol, 0, 180, 1012);
        p.box(r.x - 9, r.y - 9, 18, 18, SoftCol, 0, 270, 1012);
    }
    return p.out;
}

// Light behind a spike, saw, orb, pad or portal, which itself stays visible.
inline std::vector<Piece> planHalo(Rect r, bool hazard) {
    Painter p;
    p.cat = CatGlow;
    p.z = -1;
    float cx = r.x + r.w / 2, cy = r.y + r.h / 2, size = std::clamp(std::max(r.w, r.h), 12.f, 100.f);
    p.orb(cx, cy, size * (hazard ? 2.4f : 2.8f), hazard ? SoftCol : GlowCol, 1);
    if (!hazard && size <= 50)  // four marks around orbs and pads, so they read at a glance
        for (int i = 0; i < 4; i++) {
            float dx = i % 2 ? 1.f : -1.f, dy = i / 2 ? 1.f : -1.f, d = size * .5f + 5;
            p.box(cx + dx * d, cy + dy * d, 7, 2, LightCol, 3, dx * dy > 0 ? 45.f : -45.f);
        }
    return p.out;
}

// Filling blocks (no hitbox): one continuous, darker structure behind the playable outline.
inline std::vector<Piece> planFillers(Style const& s, Cells const& cells) {
    Painter p;
    Shape shape{cells, {}};
    p.cat = CatFiller;
    for (auto& [x, y, w, h] : rectangles(cells))
        p.box((x + w / 2.f) * 30, (y + h / 2.f) * 30, w * 30.f, h * 30.f, FillCol, 10);
    if (s.look == "texture" && !s.ids[Design].empty()) {
        for (auto& [x, y] : cells) {
            p.box(x * 30.f + 15, y * 30.f + 15, 30, 30, DesignCol, 11, 0, s.ids[Design][noise(x, y) % s.ids[Design].size()]);
            p.box(x * 30.f + 15, y * 30.f + 15, 30, 30, CoreCol, 12);
        }
    } else {
        for (auto& [x, y, w, h] : rectangles(cells, 3)) {
            Rect r{x * 30.f + 4, y * 30.f + 4, w * 30.f - 8, h * 30.f - 8};
            p.box(r.x + r.w / 2, r.y + r.h / 2, r.w, r.h, ShadeCol, 11);
            p.fade(r, 0, FillCol, 12);
            p.frame(r, 1, DesignCol, 13);
            if (w > 1 && h > 1) p.line(r.x + 2, r.y + 2, r.x + r.w - 2, r.y + r.h - 2, 1, DesignCol, 13);
        }
    }
    shape.contour(p, 0, 1, DesignCol, 14);
    return p.out;
}

// ---- Background scenery across columns minX..maxX, in three depths ----
inline std::vector<Piece> planScene(Style const& s, int minX, int maxX) {
    Painter p;
    if (s.scene == "none") return p.out;
    p.z = -5;
    int from = minX - 10, to = maxX + 16;
    float x0 = from * 30.f, x1 = to * 30.f;
    auto sky = [&](float height, int paint, int order) {  // light rising from the horizon
        for (float x = x0; x < x1; x += 300) p.fade({x, 0, 300, height}, 0, paint, order);
    };
    auto triangle = [&](float x, float y, float w, float h, bool left, int paint, int order) {
        p.box(x, y, w, h, paint, order, 0, 693).flipX = !left;
    };
    // Orders: 0-9 sky, 10-19 far, 20-29 mid, 30-39 near.
    const int paints[3] = {FarCol, SceneCol, NearCol}, cats[3] = {CatFar, CatMid, CatNear};

    p.cat = CatFar;
    sky(420, FogCol, 1);
    sky(200, HazeCol, 2);
    for (int x = from; x <= to; x += 13) {  // light rays
        unsigned h = noise(x, 90);
        if (h % 3 == 0) continue;
        p.box(x * 30.f, 330, 30.f + h % 50, 640, HazeCol, 3, 200.f, 1011);
    }

    bool night = s.scene == "stars" || s.scene == "city" || s.scene == "synth";
    for (int x = from; x <= to && night; x++)
        for (int y = 5; y <= 20; y++) {
            unsigned h = noise(x, y + 300);
            if (h % 100 >= (s.scene == "stars" ? 9u : 4u)) continue;
            float size = 1.5f + (h >> 8) % 3, px = x * 30.f + (h >> 12) % 30, py = y * 30.f + (h >> 18) % 30;
            p.box(px, py, size, size, LightCol, 4, 0, 1764);
            if ((h >> 23) % 5 == 0) p.orb(px, py, 24, HazeCol, 4);
        }

    if (s.scene == "stars") {
        for (int x = from + 21; x <= to; x += 34) {  // planets with nebula light
            unsigned h = noise(x, 91);
            float px = x * 30.f, py = 290.f + h % 90, size = 90.f + (h >> 7) % 70;
            p.cat = CatFar;
            p.orb(px, py, size * 4, HazeCol, 5);
            p.box(px, py, size, size, FarCol, 11, 0, 497);
            p.box(px - size * .07f, py + size * .07f, size * .82f, size * .82f, SceneCol, 12, 0, 497);
            p.box(px, py, size * 1.9f, 3, LightCol, 13, -18);
            p.box(px, py, size * 1.6f, 1.5f, GlowCol, 13, -18);
        }
        for (int layer = 1; layer < 3; layer++)  // low, rocky horizon
            for (int x = from; x <= to; x += 6 - layer) {
                unsigned h = noise(x, 92 + layer);
                float w = 110.f + h % 90, t = 75.f - layer * 22 + (h >> 7) % 30;
                p.cat = cats[layer];
                triangle(x * 30.f - w / 2, t / 2, w, t, true, paints[layer], layer * 10 + 10);
                triangle(x * 30.f + w / 3, t / 2, w * .66f, t, false, paints[layer], layer * 10 + 10);
            }
    } else if (s.scene == "city") {
        for (int layer = 0; layer < 3; layer++) {
            int order = 10 + layer * 10;
            p.cat = cats[layer];
            for (int x = from; x <= to;) {
                unsigned h = noise(x, 100 + layer);
                int cells = 2 + h % 3;
                float w = cells * 30.f - 4, height = 250.f - layer * 75 + ((h >> 4) % 6) * 24, mid = x * 30.f + w / 2;
                p.box(mid, height / 2, w, height, paints[layer], order);
                if ((h >> 8) % 2) p.box(mid, height + 8, w * .6f, 16, paints[layer], order);
                if ((h >> 9) % 3 == 0) {
                    p.box(mid, height + 26, 2, 40, paints[layer], order);
                    p.box(mid, height + 46, 4, 4, LightCol, order + 2, 45);
                    if (layer) p.orb(mid, height + 46, 30, GlowCol, order + 2);
                }
                int columns = cells * 2, rows = (int)(height / 22);
                for (int i = 0; i < columns && layer; i++)
                    for (int j = 1; j < rows; j++)
                        if (chance(x * 8 + i, j, 60 + layer, layer == 1 ? 15 : 12))
                            p.box(x * 30.f + w * (i + .5f) / columns, j * 22.f, 5, 8, LightCol, order + 1);
                x += cells + (h >> 13) % 2;
            }
            if (layer < 2) sky(150.f - layer * 50, FogCol, order + 5);
        }
    } else if (s.scene == "hills") {
        for (int layer = 0; layer < 3; layer++) {
            int order = 10 + layer * 10;
            p.cat = cats[layer];
            for (int x = from; x <= to; x += 7 - layer) {  // two-tone peaks, lit from the left
                unsigned h = noise(x, 110 + layer);
                float height = 310.f - layer * 95 + (h % 5) * 22, lw = height * (.75f + (h >> 5) % 30 / 100.f);
                float rw = height * (.65f + (h >> 11) % 40 / 100.f), px = x * 30.f;
                int o = order + (h >> 17) % 2 * 2;
                triangle(px - lw / 2, height / 2, lw, height, true, paints[layer], o);
                triangle(px + rw / 2, height / 2, rw, height, false, paints[layer], o);
                // the shaded side, ending in a ragged ridge
                triangle(px + rw * .3f, height * .5f, rw * .6f, height, false, layer < 2 ? paints[layer + 1] : DepthCol, o + 1);
                triangle(px + rw * .2f, height * .2f, rw * .4f, height * .4f, true, paints[layer], o + 1);
            }
            if (layer < 2) sky(140.f - layer * 40, FogCol, order + 5);
        }
    } else if (s.scene == "clouds") {
        const int clouds[] = {129, 130, 131};
        for (int layer = 0; layer < 3; layer++) {
            p.cat = cats[layer];
            const int ink[3] = {FarCol, SceneCol, LightCol};
            for (int x = from; x <= to; x += 9 - layer * 2) {
                unsigned h = noise(x, 120 + layer);
                float w = 150.f + (h % 5) * 24 - layer * 20;
                p.box(x * 30.f + h % 50, 210.f + ((h >> 6) % 7) * 32, w, w * .36f, layer == 2 ? SceneCol : ink[layer],
                      10 + layer * 10, 0, clouds[h % 3]);
                // a sea of clouds along the bottom
                float big = 260.f - layer * 50;
                p.box(x * 30.f, 60.f - layer * 20, big, big * .36f, ink[layer == 2 ? 1 : layer], 12 + layer * 10, 0, clouds[(h >> 4) % 2]);
            }
        }
        for (int x = from + 30; x <= to; x += 40) {
            p.cat = CatFar;
            p.orb(x * 30.f, 360, 420, HazeCol, 5);
            p.orb(x * 30.f, 360, 150, GlowCol, 6);
            p.box(x * 30.f, 360, 64, 64, LightCol, 7, 0, 497);
        }
    } else if (s.scene == "forest") {
        for (int layer = 0; layer < 3; layer++) {
            int order = 10 + layer * 10;
            p.cat = cats[layer];
            for (int x = from; x <= to; x += 2 + layer) {
                unsigned h = noise(x, 130 + layer);
                float height = 250.f - layer * 50 + (h % 6) * 14, w = height * .46f, px = x * 30.f + (h >> 4) % 24;
                p.box(px, height * .25f, 6.f + layer * 2, height * .5f, paints[layer], order);
                for (int i = 0; i < 3; i++) {  // three tiers of branches
                    float tier = w * (1 - i * .24f), th = height * .36f, ty = height * (.38f + i * .22f);
                    triangle(px - tier / 4, ty, tier / 2, th, true, paints[layer], order + 1);
                    triangle(px + tier / 4, ty, tier / 2, th, false, paints[layer], order + 1);
                }
            }
            for (int x = from; x <= to; x += 4) {  // undergrowth
                unsigned h = noise(x, 140 + layer);
                p.box(x * 30.f, 24.f - layer * 4, 150, 54, paints[layer], order + 2, 0, 129 + h % 2);
            }
            if (layer < 2) sky(150.f - layer * 40, FogCol, order + 5);
        }
    } else if (s.scene == "synth") {
        for (int x = from + 22; x <= to; x += 42) {  // the striped sun
            float px = x * 30.f, py = 230, size = 210;
            p.cat = CatFar;
            p.orb(px, py, 560, HazeCol, 5);
            p.orb(px, py, 340, SoftCol, 6);
            p.box(px, py, size, size, AccentCol, 11, 0, 497);
            p.fade({px - size / 2, py - size / 2, size, size * .7f}, 0, FogCol, 12);
            for (int i = 0; i < 6; i++) p.box(px, py - 92 + i * 17, size + 6, 9.f - i * 1.3f, BgCol, 13);
        }
        for (int layer = 1; layer < 3; layer++)  // wireframe mountains
            for (int x = from; x <= to; x += 7 - layer) {
                unsigned h = noise(x, 150 + layer);
                float height = 190.f - layer * 50 + (h % 5) * 18, w = height * (.7f + (h >> 6) % 30 / 100.f), px = x * 30.f;
                int o = layer * 10 + 10;
                p.cat = cats[layer];
                triangle(px - w / 2, height / 2, w, height, true, paints[layer], o);
                triangle(px + w / 2, height / 2, w, height, false, paints[layer], o);
                p.line(px - w, 0, px, height, 1.5f, layer == 2 ? GlowCol : DesignCol, o + 1);
                p.line(px, height, px + w, 0, 1.5f, layer == 2 ? GlowCol : DesignCol, o + 1);
                p.line(px, height, px - w * .25f, 0, 1, DesignCol, o + 1);
                p.line(px, height, px + w * .35f, 0, 1, DesignCol, o + 1);
            }
    } else if (s.scene == "factory") {
        for (int layer = 0; layer < 3; layer++) {
            int order = 10 + layer * 10;
            p.cat = cats[layer];
            for (int x = from; x <= to;) {
                unsigned h = noise(x, 160 + layer);
                int cells = 3 + h % 3;
                float w = cells * 30.f, height = 190.f - layer * 55 + ((h >> 4) % 5) * 20, left = x * 30.f;
                p.box(left + w / 2, height / 2, w, height, paints[layer], order);
                if ((h >> 7) % 2) {  // chimneys
                    for (int i = 0; i < 2; i++) {
                        p.box(left + 20 + i * 30, height + 35, 14, 70, paints[layer], order);
                        p.box(left + 20 + i * 30, height + 66, 20, 8, paints[layer], order);
                        if (layer) p.orb(left + 20 + i * 30, height + 74, 44, SoftCol, order + 1);
                    }
                } else {  // saw-tooth roof
                    for (int i = 0; i < cells; i++) triangle(left + 15 + i * 30, height + 11, 30, 22, true, paints[layer], order);
                }
                if (layer && (h >> 10) % 2)  // giant gear behind a hall
                    p.box(left + w * .5f, height, 120, 120, paints[layer], order - 1, 0, 86);
                if (layer) {
                    p.box(left + w / 2, height - 16, w - 14, 2, TrimCol, order + 1);
                    for (int i = 0; i < cells; i++)
                        if (chance(x + i, layer, 71, 50)) p.box(left + 15 + i * 30, height - 34, 12, 12, LightCol, order + 1);
                }
                x += cells + (h >> 13) % 2;
            }
            if (layer < 2) sky(140.f - layer * 40, FogCol, order + 5);
        }
    }
    return p.out;
}

// ---- Triggers ----
struct Trigger {
    int id;       // 899 color, 901 move, 1006 pulse
    float x, y;
    int target;   // group for move, color channel for the others
    float duration;
    float moveX, moveY;   // move only
    float follow;         // move only: how closely the group follows the camera, 0 = plain move
    Ink ink;              // color and pulse
};

// The lowest `count` group IDs that nothing uses. Empty if the level doesn't have that many left.
inline std::vector<int> freeGroups(std::set<int> const& used, int count) {
    std::vector<int> out;
    for (int id = 1; id <= 9999 && (int)out.size() < count; id++)
        if (!used.count(id)) out.push_back(id);
    if ((int)out.size() < count) out.clear();
    return out;
}

// Group numbers a trigger refers to, read from its save string ("key,value,key,value,...").
// Any whole number that could be a group counts, except in keys known to hold something else.
inline void groupsInTrigger(std::string const& save, std::set<int>& used) {
    static const std::set<int> other = {1, 2, 3, 6, 7, 8, 9, 10, 20, 21, 22, 23, 24, 25, 28, 29, 35, 61};
    int key = 0;
    bool isKey = true;
    for (size_t at = 0; at <= save.size();) {
        size_t end = std::min(save.find(',', at), save.size());
        std::string part = save.substr(at, end - at);
        at = end + 1;
        if (isKey) key = std::atoi(part.c_str());
        else if (!other.count(key)) {
            for (size_t i = 0; i <= part.size();) {  // lists use dots: 5.12.40
                size_t stop = std::min(part.find('.', i), part.size());
                std::string number = part.substr(i, stop - i);
                i = stop + 1;
                if (number.empty() || number.size() > 4 || number.find_first_not_of("0123456789") != std::string::npos) continue;
                if (int id = std::atoi(number.c_str())) used.insert(id);
            }
        }
        isKey = !isKey;
    }
}

struct SpeedChange { float x; int speed; };  // speed: 0 slow, 1 normal, 2 fast, 3 faster, 4 fastest

// X positions the player reaches every `beats` beats of the song.
inline std::vector<float> beatPositions(float bpm, float beats, float endX, int startSpeed, std::vector<SpeedChange> changes) {
    static const float units[] = {251.16f, 311.58f, 387.42f, 468.f, 576.f};  // per second
    std::sort(changes.begin(), changes.end(), [](auto& a, auto& b) { return a.x < b.x; });
    std::vector<float> out;
    float step = 60.f / std::max(bpm, 20.f) * beats, x = 0, left = step;
    int speed = std::clamp(startSpeed, 0, 4);
    size_t next = 0;
    while (x < endX) {
        float reach = x + left * units[speed];
        if (next < changes.size() && changes[next].x < reach) {
            float stop = std::max(x, changes[next].x);
            left -= (stop - x) / units[speed];
            x = stop;
            speed = std::clamp(changes[next++].speed, 0, 4);
            continue;
        }
        x = reach;
        left = step;
        if (x < endX) out.push_back(x);
    }
    return out;
}

inline constexpr int SECTION_BLOCKS = 70;

inline std::vector<Trigger> planTriggers(Style const& s, Extras const& extras, int maxX, std::vector<float> const& beats,
                                         std::array<int, CatCount> const& groups, std::array<int, TotalPaint> const& channels) {
    std::vector<Trigger> out;
    if (extras.parallax) {
        if (s.scene != "none") {
            const std::pair<int, float> depths[] = {{CatFar, .92f}, {CatMid, .8f}, {CatNear, .62f}};
            float y = 615;
            for (auto& [cat, follow] : depths) out.push_back({901, 0, y += 30, groups[cat], 999, 0, 0, follow, {}});
        }
        if (s.on[Air])  // drifting up and down
            for (int x = 0, i = 0; x <= maxX; x += 22, i++)
                out.push_back({901, x * 30.f + 15, 735, groups[CatAir], 2, 0, i % 2 ? -12.f : 12.f, 0, {}});
    }
    if (extras.sections) {
        static const float hues[] = {0, 32, -30, 60};
        for (int x = SECTION_BLOCKS, i = 1; x < maxX; x += SECTION_BLOCKS, i++) {
            Style shifted = shiftHue(s, hues[i % 4]);
            float y = 795;
            for (int paint = 0; paint < TotalPaint; paint++)
                out.push_back({899, x * 30.f, y += 15, channels[paint], 1.5f, 0, 0, 0, paintOf(shifted, paint)});
        }
    }
    if (extras.pulse)
        for (size_t i = 0; i < beats.size(); i++) {
            int section = extras.sections ? (int)(beats[i] / 30 / SECTION_BLOCKS) % 4 : 0;
            static const float hues[] = {0, 32, -30, 60};
            Style shifted = shiftHue(s, hues[section]);
            int paint = i % 4 == 3 ? HazeCol : i % 2 ? AccentCol : SoftCol;  // glow, accent, glow, background light
            Ink ink = paintOf(shifted, paint);
            ink.color = mix(ink.color, {255, 255, 255}, .55f);
            out.push_back({1006, beats[i], 765, channels[paint], .4f, 0, 0, 0, ink});
        }
    return out;
}

}  // namespace deco
