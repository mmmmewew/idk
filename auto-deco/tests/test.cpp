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
            bool inColumns = p.x >= 0 && p.x <= 150;
            assert(inColumns);
            bool onSpike = p.x > 60 && p.x < 90 && p.y >= 210;
            assert(!onSpike);  // nothing on or above the occupied cell
            if (p.paint == FillCol || p.paint == EdgeCol || p.paint == DesignCol)
                if (p.zLayer == 5) assert(p.y >= 120 && p.y <= 210);
        }
        std::cout << s.name << ": " << a.size() << " objects\n";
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
    std::cout << "all tests passed\n";
}
