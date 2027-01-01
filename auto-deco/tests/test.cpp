#include "../src/commands.hpp"
#include <cassert>
#include <iostream>
using namespace deco;

int main() {
    // A 5x3 platform floating at rows 4..6, with a spike on top of column 2.
    Cells solid;
    for (int x = 0; x < 5; x++) for (int y = 4; y < 7; y++) solid.insert({x, y});
    Cells taken = solid;
    taken.insert({2, 7});
    for (auto s : presets()) {
        s.spacing = 1;
        auto a = plan(s, solid, taken), b = plan(s, solid, taken);
        assert(!a.empty() && a.size() == b.size());
        for (size_t i = 0; i < a.size(); i++) assert(a[i].id == b[i].id && a[i].x == b[i].x && a[i].y == b[i].y);
        for (auto& p : a) {
            bool inColumns = p.x >= -5 && p.x <= 155;
            assert(inColumns);
            bool onSpike = p.x > 60 && p.x < 90 && p.y >= 210;
            assert(!onSpike);  // nothing on or above the occupied cell
            if (p.paint == FillCol || p.paint == EdgeCol || p.paint == DesignCol)
                if (p.zLayer == 5) assert(p.y >= 120 && p.y <= 210);
        }
        std::cout << s.name << ": " << a.size() << " objects\n";
    }
    for (auto name : SCENE_NAMES) {
        Style sc = presets()[0];
        sc.scene = name;
        auto pieces = planScene(sc, 0, 100);
        assert(pieces.empty() == (std::string(name) == "none"));
        for (auto& p : pieces) assert(p.zLayer == -5 && p.w > 0 && p.h > 0);
        std::cout << name << " background: " << pieces.size() << " objects\n";
    }
    {
        Style a = presets()[0];
        a.air = 10;
        int n = 0;
        for (auto& p : plan(a, solid, taken))
            if (p.paint == AirCol) {
                n++;
                int x = (int)std::floor(p.x / 30), y = (int)std::floor(p.y / 30);
                assert(!taken.count({x, y}));  // never inside an occupied cell
            }
        assert(n > 0);
        runCommand(a, "city background and no air");
        assert(a.scene == "city" && !a.on[Air]);
        runCommand(a, "no background");
        assert(a.scene == "none");
    }
    assert(cellsCovered(0, 0, 30, 30).size() == 1);
    assert(cellsCovered(0, 0, 60, 30).size() == 2);
    assert(cellsCovered(0, 16, 30, 14).size() == 0);  // half slab is skipped

    Style s = presets()[0];
    runCommand(s, "make it lava with a blue background and no chains");
    assert(s.name == "Lava" && s.colors[BgCol].b == 240 && !s.on[Hanging]);
    runCommand(s, "outline white");
    assert(s.colors[EdgeCol].g == 255);
    assert(runCommand(s, "hello").rfind("Offline mode", 0) == 0);
    // Slopes: the right angle follows flips and quarter turns.
    assert((slopeCorner(false, false, 0) == std::pair<int, int>{1, -1}));
    assert((slopeCorner(true, false, 0) == std::pair<int, int>{-1, -1}));
    assert((slopeCorner(false, true, 0) == std::pair<int, int>{1, 1}));
    assert((slopeCorner(false, false, 90) == std::pair<int, int>{-1, -1}));
    assert((slopeCorner(false, false, -90) == std::pair<int, int>{1, 1}));
    assert((slopeCorner(false, false, 45) == std::pair<int, int>{0, 0}));
    for (int cx : {-1, 1})
        for (int cy : {-1, 1}) {
            auto pieces = planSlope(presets()[0], {30, 60, 60, 30}, cx, cy);
            assert(pieces.size() > 6);
            for (auto& p : pieces) assert(p.x > 30 && p.x < 90 && p.y > 60 && p.y < 90);
            float angle = pieces.back().rotation;  // the diagonal line
            assert((cx * cy < 0) == (angle < 0));
        }
    assert(planBlock(presets()[0], {0, 16, 30, 14}).size() == 5);
    assert(planFiller({0, 0, 30, 30}).size() == 2);
    Extras extras;
    auto triggers = planTriggers(presets()[0], extras, 0, 60, 100, 900);
    assert(triggers.size() > 2 && triggers[0].id == 901 && triggers[0].target == 100 + CatFar);
    assert(triggers.back().id == 1006);
    extras.parallax = extras.pulse = false;
    assert(planTriggers(presets()[0], extras, 0, 60, 100, 900).empty());
    ChannelColors channels;
    runCommand(s, "set channel 5 red", &extras, &channels);
    assert(channels.size() == 1 && channels[0].first == 5 && channels[0].second.r == 220);
    runCommand(s, "add pulse and show layout", &extras);
    assert(extras.pulse && !extras.hideLayout);
    std::cout << "all tests passed\n";
}
