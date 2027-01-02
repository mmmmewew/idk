#include "../src/commands.hpp"
#undef NDEBUG
#include <cassert>
#include <iostream>
using namespace deco;

static bool same(Piece const& a, Piece const& b) {
    return a.id == b.id && a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h && a.paint == b.paint;
}

int main() {
    // A 300 block long level with towers, floating platforms, a pit and slopes.
    Cells solid;
    for (int x = 0; x < 300; x++) {
        int floor = x % 40 < 30 ? 1 + x / 10 % 4 : 0;
        for (int y = 0; y < floor; y++) solid.insert({x, y});
        if (x % 25 < 9) solid.insert({x, 9});
    }
    std::vector<Slope> slopes = {{{30 * 30.f, 0, 30, 30}, -1, -1}, {{32 * 30.f, 60, 60, 30}, 1, 1}};
    Cells taken = solid;
    taken.insert({5, 4});

    for (auto const& s : presets()) {
        auto a = plan(s, solid, taken, slopes), b = plan(s, solid, taken, slopes);
        assert(a.size() == b.size() && a.size() > solid.size());
        for (size_t i = 0; i < a.size(); i++) assert(same(a[i], b[i]));
        for (auto& p : a) {
            assert(std::isfinite(p.x) && std::isfinite(p.y) && p.w >= 0 && p.h >= 0);
            assert((p.w > 0 && p.h > 0) || p.fit > 0);
            assert(p.w <= 430 && p.h <= 430);  // longer pieces vanish at the screen edge
            assert(p.paint >= 0 && p.paint < TotalPaint && p.category < CatTrigger);
            // everything in front of the player stays inside the layout (caps may overhang a little)
            if (p.zLayer >= 5) assert(p.x > -5 && p.y > -5 && p.y < 305);
        }
        auto scene = planScene(s, 0, 300);
        assert(!scene.empty());
        for (auto& p : scene) assert(p.zLayer == -5 && p.w > 0 && p.h > 0 && p.category < CatCount);
        std::cout << s.name << ": " << a.size() << " deco, " << scene.size() << " background objects\n";
    }
    for (auto name : SCENE_NAMES) {
        Style s = presets()[0];
        s.scene = name;
        assert(planScene(s, 0, 100).empty() == (std::string(name) == "none"));
    }

    // Outline: a single block has four sides, an L shape has six.
    Cells one{{0, 0}}, corner{{0, 0}, {1, 0}, {0, 1}};
    assert((Shape{one, {}}.runs().size() == 4));
    assert((Shape{corner, {}}.runs().size() == 6));
    int cells = 0;
    for (auto& r : rectangles(solid)) cells += r[2] * r[3];
    assert(cells == (int)solid.size());

    // Slopes: the right angle follows flips and quarter turns.
    assert((slopeCorner(false, false, 0) == std::pair<int, int>{1, -1}));
    assert((slopeCorner(true, false, 0) == std::pair<int, int>{-1, -1}));
    assert((slopeCorner(false, true, 0) == std::pair<int, int>{1, 1}));
    assert((slopeCorner(false, false, 90) == std::pair<int, int>{-1, -1}));
    assert((slopeCorner(false, false, -90) == std::pair<int, int>{1, 1}));
    assert((slopeCorner(false, false, 45) == std::pair<int, int>{0, 0}));

    // Hue shift: none leaves colors alone.
    Style s = presets()[0], shifted = shiftHue(s, 0);
    for (int i = 0; i < PaintCount; i++) assert(std::abs(s.colors[i].r - shifted.colors[i].r) <= 1);

    // Beats: 120 BPM at normal speed is 155.79 units per beat, and speed portals stretch it.
    auto beats = beatPositions(120, 1, 1000, 1, {});
    assert(beats.size() == 6 && std::fabs(beats[0] - 155.79f) < .1f);
    auto fast = beatPositions(120, 1, 1000, 1, {{155.79f, 4}});
    assert(std::fabs(fast[1] - fast[0] - 288) < .5f);

    Extras extras;
    std::array<int, TotalPaint> channels;
    for (int i = 0; i < TotalPaint; i++) channels[i] = 900 + i;
    std::array<int, CatCount> groups;
    for (int i = 0; i < CatCount; i++) groups[i] = 100 + i * 3;
    auto triggers = planTriggers(s, extras, 300, beatPositions(120, 2, 9000, 1, {}), groups, channels);
    for (auto& t : triggers) assert(t.id != 901 || (t.target - 100) % 3 == 0);
    int moves = 0, colors = 0, pulses = 0;
    for (auto& t : triggers) (t.id == 901 ? moves : t.id == 899 ? colors : pulses)++;
    assert(moves > 3 && colors == 4 * TotalPaint && pulses == 28);
    extras.parallax = extras.pulse = extras.sections = false;
    assert(planTriggers(s, extras, 300, {}, groups, channels).empty());

    // Chat themes are complete, readable, and decorate as well as the presets.
    std::vector<Style> all = presets();
    for (auto& option : chatThemes()) {
        Style made = presets()[0];
        bool apply = false;
        runCommand(made, "decorate my level like " + option.words[0], nullptr, nullptr, &apply);
        assert(apply && made.name == option.theme.name);
        assert(plan(made, solid, taken, slopes).size() > solid.size());
        all.push_back(made);
    }
    for (auto const& good : all) {
        Style checked = good;
        polish(checked);
        complete(checked);
        for (int i = 0; i < PaintCount; i++)
            if (checked.colors[i].r != good.colors[i].r || checked.colors[i].g != good.colors[i].g)
                std::cout << "polish changes " << good.name << " " << PAINT_NAMES[i] << "\n";
    }
    Style bad = presets()[0];  // everything the same gray
    for (auto& c : bad.colors) c = {128, 128, 128};
    polish(bad);
    assert(luma(bad.colors[EdgeCol]) - luma(bad.colors[FillCol]) > .3f);
    assert(luma(bad.colors[DesignCol]) > luma(bad.colors[FillCol]));
    Style red = tint(presets()[0], {220, 40, 40});
    assert(red.colors[GlowCol].r > red.colors[GlowCol].b);
    {
        Style one = presets()[0];
        bool apply = false;
        runCommand(one, "surprise me", nullptr, nullptr, &apply);
        assert(apply && one.name != "Modern");
        apply = false;
        runCommand(one, "blue background", nullptr, nullptr, &apply);
        assert(!apply && one.colors[BgCol].b == 240);
    }

    // Groups: the lowest free ones, never one a trigger points at.
    std::set<int> used = {1, 2, 5};
    groupsInTrigger("1,901,2,4,3,6,51,3,10,7,57,8.9,392,12.1.40.1,35,10", used);
    assert((freeGroups(used, 4) == std::vector<int>{4, 6, 7, 10}));
    for (int i = 1; i <= 9990; i++) used.insert(i);
    assert(freeGroups(used, 9).size() == 9 && freeGroups(used, 10).empty());

    // No object limit: a 6000 block long level is decorated to its end.
    {
        Cells big;
        for (int x = 0; x < 6000; x++)
            for (int y = 0; y < 3; y++) big.insert({x, y});
        auto pieces = plan(presets()[0], big, big);
        auto back = planScene(presets()[0], 0, 6000);
        float end = 0, sceneEnd = 0;
        for (auto& p : pieces) end = std::max(end, p.x);
        for (auto& p : back) sceneEnd = std::max(sceneEnd, p.x);
        assert(end > 5990 * 30 && sceneEnd > 6000 * 30);
        assert(beatPositions(120, 1, 6000 * 30, 1, {}).size() == 1155);
        std::cout << "6000 blocks long: " << pieces.size() + back.size() << " objects\n";
    }

    // Chat text: plain characters only, and no line wider than the bubble.
    assert(plainText("It\u2019s \u201Cicy\u201D \u2014 ok\u2026 \U0001F525") == "It's \"icy\"  -  ok... ");
    auto length = [](std::string const& line) { return (float)line.size(); };
    auto wrapped = wrapText("decorate my level like a haunted forest aaaaaaaaaaaaaaaaaaaaaaaaaaaa\nnew line", 12, length);
    std::istringstream lines(wrapped);
    for (std::string line; std::getline(lines, line);) assert(!line.empty() && line.size() <= 12 && line.front() != ' ');
    assert(wrapped.ends_with("\nnew line") && wrapText("one two", 20, length) == "one two");

    // Chat commands
    runCommand(s, "make it lava with a blue background and no chains");
    assert(s.name == "Lava" && s.colors[BgCol].b == 240 && !s.on[Hanging]);
    runCommand(s, "circuit blocks with city background and no air");
    assert(s.look == "circuit" && s.scene == "city" && !s.on[Air]);
    ChannelColors edits;
    runCommand(s, "set channel 5 red and add sections", &extras, &edits);
    assert(extras.sections && edits.size() == 1 && edits[0].first == 5 && edits[0].second.r == 220);
    assert(runCommand(s, "hello").rfind("Offline mode", 0) == 0);
    std::cout << "all tests passed\n";
}
