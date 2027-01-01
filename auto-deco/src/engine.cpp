#include "engine.hpp"
#include <Geode/binding/ColorAction.hpp>
#include <Geode/binding/EditorUI.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/GJEffectManager.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/LevelSettingsObject.hpp>
#include <Geode/binding/ObjectToolbox.hpp>
#include <limits>

using namespace geode::prelude;

namespace deco {
namespace {

constexpr float GROUND = 90;  // editor y = level y + 90
constexpr size_t MAX_CELLS = 4000;

bool isMarked(GameObject* obj, int group) {
    if (!obj->m_groups) return false;
    for (int i = 0; i < obj->m_groupCount; i++)
        if ((*obj->m_groups)[i] == group) return true;
    return false;
}

Cells cellsOf(GameObject* obj) {
    auto const& r = obj->getObjectRect();
    return cellsCovered(r.origin.x, r.origin.y - GROUND, r.size.width, r.size.height);
}

void setChannel(GJEffectManager* manager, int id, Rgb c, bool blending) {
    auto action = manager->getColorAction(id);
    if (!action) return;
    ccColor3B color = {(GLubyte)c.r, (GLubyte)c.g, (GLubyte)c.b};
    action->m_color = color;
    action->m_fromColor = color;
    action->m_toColor = color;
    action->m_blending = blending;
    action->m_copyID = 0;
    action->m_playerColor = 0;
}

// The mod's own channels are base..base+6.
int channelFor(int base, int paint) {
    if (paint == AirCol) return base + 5;
    if (paint == SceneCol) return base + 6;
    return base + paint;
}

bool readColor(matjson::Value const& v, Rgb& out) {
    if (!v.isArray()) return false;
    std::vector<int> n;
    for (auto& item : v) n.push_back(std::clamp((int)item.asInt().unwrapOr(0), 0, 255));
    if (n.size() != 3) return false;
    out = {n[0], n[1], n[2]};
    return true;
}

}  // namespace

std::string frameName(int id) {
    auto& keys = ObjectToolbox::sharedState()->m_allKeys;
    auto it = keys.find(id);
    return it == keys.end() ? std::string() : std::string(it->second);
}

// Only pure decoration is ever auto placed: never hazards, orbs, pads, portals or triggers.
bool isDecorationID(int id) {
    if (frameName(id).empty() || frameName(id).starts_with("edit_")) return false;
    auto obj = GameObject::createWithKey(id);
    // Plain color blocks are solid by type but are harmless once set to no-touch.
    return obj && (obj->m_objectType == GameObjectType::Decoration || id == 211);
}

matjson::Value styleToJson(Style const& s) {
    auto colors = matjson::makeObject({});
    auto slots = matjson::makeObject({});
    auto on = matjson::makeObject({});
    for (int i = 0; i < PaintCount; i++) {
        auto c = matjson::Value::array();
        c.push(s.colors[i].r);
        c.push(s.colors[i].g);
        c.push(s.colors[i].b);
        colors[PAINT_NAMES[i]] = c;
    }
    for (int i = 0; i < SlotCount; i++) {
        auto list = matjson::Value::array();
        for (int id : s.ids[i]) list.push(id);
        slots[SLOT_NAMES[i]] = list;
        on[SLOT_NAMES[i]] = s.on[i];
    }
    return matjson::makeObject({
        {"name", s.name}, {"colors", colors}, {"slots", slots}, {"on", on},
        {"spacing", s.spacing}, {"edgeWidth", (double)s.edgeWidth},
        {"bgTexture", s.bgTexture}, {"groundTexture", s.groundTexture},
        {"air", s.air}, {"scene", s.scene}});
}

std::string patchStyle(Style& s, matjson::Value const& patch) {
    std::string notes;
    if (!patch.isObject()) return notes;
    if (patch.contains("preset")) {
        auto name = patch["preset"].asString().unwrapOr("");
        for (auto& p : presets())
            if (p.name == name) s = p;
    }
    if (patch.contains("name")) s.name = patch["name"].asString().unwrapOr(s.name);
    for (int i = 0; i < PaintCount; i++)
        if (patch.contains("colors") && patch["colors"].contains(PAINT_NAMES[i]))
            readColor(patch["colors"][PAINT_NAMES[i]], s.colors[i]);
    for (int i = 0; i < SlotCount; i++) {
        auto key = SLOT_NAMES[i];
        if (patch.contains("slots") && patch["slots"].contains(key) && patch["slots"][key].isArray()) {
            std::vector<int> ids;
            for (auto& item : patch["slots"][key]) {
                int id = (int)item.asInt().unwrapOr(0);
                if (isDecorationID(id)) ids.push_back(id);
                else notes += fmt::format("Skipped object {} (not decoration). ", id);
            }
            s.ids[i] = ids;
            s.on[i] = !ids.empty();
        }
        if (patch.contains("on") && patch["on"].contains(key))
            s.on[i] = patch["on"][key].asBool().unwrapOr(s.on[i]);
    }
    auto num = [&](char const* key, double current, double lo, double hi) {
        if (!patch.contains(key)) return current;
        return std::clamp(patch[key].asDouble().unwrapOr(current), lo, hi);
    };
    s.spacing = (int)num("spacing", s.spacing, 1, 12);
    s.edgeWidth = (float)num("edgeWidth", s.edgeWidth, 1, 8);
    s.bgTexture = (int)num("bgTexture", s.bgTexture, 1, 59);
    s.groundTexture = (int)num("groundTexture", s.groundTexture, 1, 22);
    s.air = (int)num("air", s.air, 1, 10);
    if (patch.contains("scene")) {
        auto scene = patch["scene"].asString().unwrapOr("");
        for (auto name : SCENE_NAMES)
            if (scene == name) s.scene = scene;
    }
    return notes;
}

Style& currentStyle() {
    static Style style = [] {
        Style s = presets()[0];
        auto saved = Mod::get()->getSavedValue<matjson::Value>("style");
        patchStyle(s, saved);
        return s;
    }();
    return style;
}

void saveStyle() {
    auto json = styleToJson(currentStyle());
    Mod::get()->setSavedValue("style", json);
    Mod::get()->setSavedValue("style:" + currentStyle().name, json);
}

void loadPreset(std::string const& name) {
    for (auto& p : presets())
        if (p.name == name) currentStyle() = p;
    patchStyle(currentStyle(), Mod::get()->getSavedValue<matjson::Value>("style:" + name));
    saveStyle();
}

std::string removeDeco(LevelEditorLayer* editor) {
    int group = Mod::get()->getSettingValue<int64_t>("marker-group");
    std::vector<GameObject*> mine;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects))
        if (isMarked(obj, group)) mine.push_back(obj);
    editor->m_editorUI->deselectAll();
    for (auto obj : mine) editor->removeObject(obj, true);
    editor->m_editorUI->updateButtons();
    return fmt::format("Removed {} deco objects.", mine.size());
}

std::string applyDeco(LevelEditorLayer* editor, Style const& s) {
    int group = Mod::get()->getSettingValue<int64_t>("marker-group");
    int base = Mod::get()->getSettingValue<int64_t>("color-channel");
    auto ui = editor->m_editorUI;

    // The selection if there is one, otherwise every solid block in the level.
    auto selected = ui->getSelectedObjects();
    auto source = selected && selected->count() ? selected : editor->m_objects;

    Cells solid, taken;
    int skipped = 0;
    for (auto obj : CCArrayExt<GameObject*>(source)) {
        if (isMarked(obj, group)) continue;
        if (obj->m_objectType != GameObjectType::Solid) continue;
        auto cells = cellsOf(obj);
        if (cells.empty()) skipped++;
        for (auto c : cells)
            if (c.second >= 0) solid.insert(c);
    }
    if (solid.empty()) return "No solid blocks found. Build your layout, select it, then Apply.";
    if (solid.size() > MAX_CELLS) return "That's over 4000 blocks. Select a smaller part and Apply again.";

    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (isMarked(obj, group)) continue;
        auto cells = cellsOf(obj);
        taken.insert(cells.begin(), cells.end());
        auto p = obj->getPosition();  // small objects may not cover a cell center
        taken.insert({(int)std::floor(p.x / 30), (int)std::floor((p.y - GROUND) / 30)});
    }

    // Re-applying replaces the old deco in the same columns instead of stacking it.
    int minX = std::numeric_limits<int>::max(), maxX = std::numeric_limits<int>::min();
    int minY = minX, maxY = maxX;
    for (auto& [x, y] : solid) {
        minX = std::min(minX, x);
        maxX = std::max(maxX, x);
        minY = std::min(minY, y);
        maxY = std::max(maxY, y);
    }
    std::vector<GameObject*> old;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (!isMarked(obj, group)) continue;
        int col = (int)std::floor(obj->getPosition().x / 30);
        int row = (int)std::floor((obj->getPosition().y - GROUND) / 30);
        bool scenery = obj->m_zLayer == static_cast<ZLayer>(-5);  // always rebuilt whole
        bool behind = obj->m_zLayer == static_cast<ZLayer>(-3) && row <= maxY + 5;  // pillars, air
        if (scenery || (col >= minX && col <= maxX && (behind || (row >= minY - 1 && row <= maxY + 2))))
            old.push_back(obj);
    }

    // Measure each object once, and drop anything that isn't decoration.
    std::map<int, CCSize> sizes;
    auto pieces = plan(s, solid, taken);
    // The background spans the whole level, even when only a selection is decorated.
    int sceneMin = minX, sceneMax = maxX;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (isMarked(obj, group) || obj->m_objectType != GameObjectType::Solid) continue;
        int col = (int)std::floor(obj->getPosition().x / 30);
        sceneMin = std::min(sceneMin, col);
        sceneMax = std::max(sceneMax, col);
    }
    auto scenery = planScene(s, sceneMin, sceneMax);
    pieces.insert(pieces.end(), scenery.begin(), scenery.end());

    std::string data;
    int count = 0;
    for (auto& p : pieces) {
        auto found = sizes.find(p.id);
        if (found == sizes.end()) {
            CCSize size = {0, 0};
            if (isDecorationID(p.id)) size = GameObject::createWithKey(p.id)->getContentSize();
            found = sizes.emplace(p.id, size).first;
        }
        auto size = found->second;
        if (size.width <= 0 || size.height <= 0) continue;

        float sx = 1, sy = 1;
        if (p.w > 0) {
            sx = p.w / size.width;
            sy = p.h / size.height;
        } else if (p.fit > 0) {
            sx = sy = std::min(1.f, p.fit / std::max(size.width, size.height));
        }
        float y = p.y - p.anchor * size.height * sy / 2;
        int channel = channelFor(base, p.paint);

        // 121 = no touch, so deco never changes gameplay.
        data += fmt::format("1,{},2,{:.3f},3,{:.3f},6,{},21,{},22,{},24,{},25,{},57,{},121,1,128,{:.4f},129,{:.4f};",
            p.id, p.x, y, p.rotation, channel, channel, p.zLayer, p.zOrder, group, sx, sy);
        count++;
    }
    if (!count) return "This style produced no objects. Check its slots in Objects.";

    ui->deselectAll();
    for (auto obj : old) editor->removeObject(obj, true);

    auto manager = editor->m_effectManager;
    for (int i : {FillCol, EdgeCol, DesignCol, AccentCol, GlowCol, AirCol, SceneCol})
        setChannel(manager, channelFor(base, i), s.colors[i], i == GlowCol || i == AirCol);
    setChannel(manager, 1000, s.colors[BgCol], false);     // background
    setChannel(manager, 1001, s.colors[GroundCol], false); // ground
    setChannel(manager, 1009, s.colors[GroundCol], false); // ground 2
    setChannel(manager, 1002, s.colors[LineCol], false);   // ground line
    editor->m_levelSettings->m_backgroundIndex = s.bgTexture;
    editor->m_levelSettings->m_groundIndex = s.groundTexture;

    ui->pasteObjects(data, false, false);  // one undo step
    ui->deselectAll();
    ui->updateButtons();

    auto msg = fmt::format("Placed {} deco objects on {} blocks.", count, solid.size());
    if (skipped) msg += fmt::format(" Skipped {} half-size blocks.", skipped);
    return msg;
}

}  // namespace deco
