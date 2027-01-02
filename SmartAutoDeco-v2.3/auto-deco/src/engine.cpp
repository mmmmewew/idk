#include "engine.hpp"
#include <Geode/binding/ColorAction.hpp>
#include <Geode/binding/EditorUI.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/GJEffectManager.hpp>
#include <Geode/binding/GJSpriteColor.hpp>
#include <Geode/binding/GameToolbox.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/LevelSettingsObject.hpp>
#include <Geode/binding/ObjectToolbox.hpp>
#include <Geode/binding/TextGameObject.hpp>
#include <Geode/binding/UndoObject.hpp>
#include <Geode/utils/base64.hpp>
#include <limits>

using namespace geode::prelude;

namespace deco {
namespace {

constexpr float GROUND = 90;  // editor y = level y + 90
constexpr int TAG_ID = 914;    // text object
const std::string TAG = "smartautodeco:";

bool isMarked(GameObject* obj, int group) {
    if (group <= 0 || !obj->m_groups) return false;
    for (int i = 0; i < obj->m_groupCount; i++)
        if ((*obj->m_groups)[i] == group) return true;
    return false;
}

// The groups this mod uses in one level. Chosen from the free ones on the first Apply and written
// into a hidden text object in the level, so they stay known after saving or copying it.
struct Groups {
    int marker = 0, hidden = 0;
    std::array<int, CatCount> cat{};
    bool legacy = false;  // placed by version 2.1 or older, which used 9980-9999
};

// Is this object deco placed by the mod?
bool isMine(GameObject* obj, Groups const& g) {
    if (!isMarked(obj, g.marker)) return false;
    if (!g.legacy || obj->m_isNoTouch) return true;
    for (int id = 9980; id < 9990; id++)  // old triggers; anything else in 9999 belongs to the builder
        if (isMarked(obj, id)) return true;
    return false;
}

std::optional<Groups> savedGroups(LevelEditorLayer* editor) {
    Groups old;
    old.marker = 9999;
    old.hidden = 9998;
    old.legacy = true;
    bool hasOld = false;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (obj->m_objectID == TAG_ID) {
            auto text = typeinfo_cast<TextGameObject*>(obj);
            if (!text || !std::string(text->m_text).starts_with(TAG)) continue;
            std::vector<int> ids;
            std::string number;
            for (char c : std::string(text->m_text).substr(TAG.size()) + ".") {
                if (std::isdigit((unsigned char)c)) number += c;
                else if (!number.empty()) {
                    if (number.size() <= 4) ids.push_back(std::stoi(number));
                    number.clear();
                }
            }
            if (ids.size() != CatCount + 2) continue;
            Groups g;
            g.marker = ids[0];
            g.hidden = ids[1];
            for (int i = 0; i < CatCount; i++) g.cat[i] = ids[i + 2];
            return g;
        }
        hasOld = hasOld || isMine(obj, old);
    }
    if (hasOld) return old;
    return std::nullopt;
}

std::optional<Groups> chooseGroups(LevelEditorLayer* editor) {
    std::set<int> used;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (obj->m_groups)
            for (int i = 0; i < obj->m_groupCount; i++) used.insert((*obj->m_groups)[i]);
        if (obj->m_isTrigger) groupsInTrigger(obj->getSaveString(editor), used);
    }
    auto ids = freeGroups(used, CatCount + 2);
    if (ids.empty()) return std::nullopt;
    Groups g;
    g.marker = ids[0];
    g.hidden = ids[1];
    std::string text = TAG;
    for (int i = 0; i < (int)ids.size(); i++) {
        text += (i ? "." : "") + std::to_string(ids[i]);
        if (i >= 2) g.cat[i - 2] = ids[i];
    }
    // 135 = hidden in play. Not part of the undo step, so undoing the deco can't lose the groups.
    auto tag = fmt::format("1,{},2,15,3,585,57,{},121,1,135,1,128,0.5,129,0.5,31,{};", TAG_ID, g.marker, utils::base64::encode(text));
    editor->createObjectsFromString(tag, true, true);
    return g;
}

bool isBlack(ccColor3B c) { return c.r <= 8 && c.g <= 8 && c.b <= 8; }

// The color a part of an object really shows: its channel plus its own HSV change.
ccColor3B shownColor(LevelEditorLayer* editor, GJSpriteColor* part) {
    auto color = editor->m_effectManager->activeColorForIndex(part->getColorMode());
    return part->m_usesHSV ? GameToolbox::transformColor(color, part->m_hsv) : color;
}

// Objects with two colors count by their fill, which is the second one.
bool isBlackObject(LevelEditorLayer* editor, GameObject* obj) {
    auto part = obj->hasSecondaryColor() && obj->m_detailColor ? obj->m_detailColor : obj->m_baseColor;
    return part && isBlack(shownColor(editor, part));
}

void showLayout(LevelEditorLayer* editor, GameObject* obj, Groups const& g) {
    obj->m_isHide = false;
    obj->removeFromGroup(g.hidden);  // gives the group back to the level
    editor->removeFromGroup(obj, g.hidden);
}

// Takes all of the mod's deco out of the level and shows the layout again.
std::pair<int, int> clearDeco(LevelEditorLayer* editor, Groups const& g) {
    std::vector<GameObject*> mine, layout;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (isMine(obj, g)) mine.push_back(obj);
        else if (isMarked(obj, g.hidden) && obj->m_isHide) layout.push_back(obj);
    }
    editor->m_editorUI->deselectAll();
    for (auto obj : layout) showLayout(editor, obj, g);
    for (auto obj : mine) editor->removeObject(obj, true);
    return {(int)mine.size(), (int)layout.size()};
}

Cells cellsOf(GameObject* obj) {
    auto const& r = obj->getObjectRect();
    return cellsCovered(r.origin.x, r.origin.y - GROUND, r.size.width, r.size.height);
}

// Writes one color channel and registers it, creating it if the level doesn't have it yet.
void writeChannel(GJEffectManager* manager, int id, Ink ink) {
    if (!manager) return;
    auto action = manager->getColorAction(id);
    if (!action) action = ColorAction::create();
    if (!action) return;
    ccColor3B color = {(GLubyte)ink.color.r, (GLubyte)ink.color.g, (GLubyte)ink.color.b};
    action->m_colorID = id;
    action->m_color = color;
    action->m_fromColor = color;
    action->m_toColor = color;
    action->m_currentOpacity = ink.opacity;
    action->m_fromOpacity = ink.opacity;
    action->m_toOpacity = ink.opacity;
    action->m_duration = 0.f;
    action->m_blending = ink.blending;
    action->m_copyID = 0;
    action->m_playerColor = 0;
    manager->setColorAction(action, id);
}

void setChannel(LevelEditorLayer* editor, int id, Ink ink) {
    writeChannel(editor->m_effectManager, id, ink);
    auto saved = editor->m_levelSettings->m_effectManager;
    if (saved != editor->m_effectManager) writeChannel(saved, id, ink);
}

// Makes the editor redraw with the new colors.
void refreshColors(LevelEditorLayer* editor) {
    editor->levelSettingsUpdated();
    editor->updateLevelColors();
    editor->updateObjectColors(editor->m_objects);
}

Rect rectOf(GameObject* obj) {
    auto const& r = obj->getObjectRect();
    return {r.origin.x, r.origin.y - GROUND, r.size.width, r.size.height};
}

bool onGrid(Rect r) {
    auto aligned = [](float v) { return std::fabs(v - std::round(v / 30.f) * 30.f) < 1.f; };
    return r.w >= 29 && r.h >= 29 && aligned(r.x) && aligned(r.y) && aligned(r.w) && aligned(r.h);
}

bool isHazard(GameObjectType t) {
    return t == GameObjectType::Hazard || t == GameObjectType::AnimatedHazard;
}

// Orbs, pads, portals, coins: anything else the player can touch.
bool isInteractive(GameObjectType t) {
    switch (t) {
        case GameObjectType::Solid:
        case GameObjectType::Slope:
        case GameObjectType::Breakable:
        case GameObjectType::Hazard:
        case GameObjectType::AnimatedHazard:
        case GameObjectType::Decoration:
        case GameObjectType::Modifier:
        case GameObjectType::Special:
        case GameObjectType::CollisionObject:
        case GameObjectType::EnterEffectObject:
            return false;
        default:
            return true;
    }
}

bool looksLikeBlock(GameObject* obj) {
    if (obj->m_objectID == 211) return true;
    auto name = frameName(obj->m_objectID);
    for (auto word : {"square", "block", "brick", "tile", "plank"})
        if (name.find(word) != std::string::npos) return true;
    return false;
}

// The mod's own channels are base..base+17. Background, ground and line use the level's own.
int channelFor(int base, int paint) {
    switch (paint) {
        case BgCol: return 1000;
        case GroundCol: return 1001;
        case LineCol: return 1002;
        case AirCol: return base + 5;
        case SceneCol: return base + 6;
        default: return paint < PaintCount ? base + paint : base + 7 + paint - PaintCount;
    }
}

// Pieces the decorator itself builds with. They are always placed with no-touch on.
bool isBuildingPiece(int id) {
    for (int known : {211, 467, 693, 1011, 1012, 1764, 1888, 497, 86, 129, 130, 131})
        if (id == known) return true;
    return false;
}

// Speed portals, so pulses stay on the beat after a speed change.
int speedOf(int objectID) {
    switch (objectID) {
        case 200: return 0;
        case 201: return 1;
        case 202: return 2;
        case 203: return 3;
        case 1334: return 4;
        default: return -1;
    }
}

int startSpeedOf(LevelEditorLayer* editor) {
    switch (editor->m_levelSettings->m_startSpeed) {
        case Speed::Slow: return 0;
        case Speed::Fast: return 2;
        case Speed::Faster: return 3;
        case Speed::Fastest: return 4;
        default: return 1;
    }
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
    if (isBuildingPiece(id)) return true;
    if (frameName(id).empty() || frameName(id).starts_with("edit_")) return false;
    auto obj = GameObject::createWithKey(id);
    return obj && obj->m_objectType == GameObjectType::Decoration;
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
        {"air", s.air}, {"scene", s.scene}, {"look", s.look}, {"cap", s.cap}});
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
            s.on[i] = !ids.empty() || i == Design;  // looks draw a design without extra objects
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
    if (patch.contains("look")) {
        auto look = patch["look"].asString().unwrapOr("");
        for (auto name : LOOK_NAMES)
            if (look == name) s.look = look;
    }
    if (patch.contains("cap")) s.cap = patch["cap"].asBool().unwrapOr(s.cap);
    complete(s);
    return notes;
}

Style& currentStyle() {
    static Style style = [] {
        Style s = presets()[0];
        auto saved = Mod::get()->getSavedValue<matjson::Value>("style-v2");
        patchStyle(s, saved);
        return s;
    }();
    return style;
}

void saveStyle() {
    auto json = styleToJson(currentStyle());
    Mod::get()->setSavedValue("style-v2", json);
    Mod::get()->setSavedValue("style-v2:" + currentStyle().name, json);
}

void loadPreset(std::string const& name) {
    for (auto& p : presets())
        if (p.name == name) currentStyle() = p;
    patchStyle(currentStyle(), Mod::get()->getSavedValue<matjson::Value>("style-v2:" + name));
    saveStyle();
}

Extras& currentExtras() {
    static Extras extras = [] {
        Extras e;
        auto mod = Mod::get();
        e.hideLayout = mod->getSavedValue<bool>("hide-layout", true);
        e.hitboxes = mod->getSavedValue<bool>("hitboxes", true);
        e.fillers = mod->getSavedValue<bool>("fillers", true);
        e.parallax = mod->getSavedValue<bool>("parallax", true);
        e.pulse = mod->getSavedValue<bool>("pulse", true);
        e.sections = mod->getSavedValue<bool>("sections", true);
        e.keepBlack = mod->getSavedValue<bool>("keep-black", true);
        return e;
    }();
    return extras;
}

void saveExtras() {
    auto mod = Mod::get();
    auto& e = currentExtras();
    mod->setSavedValue("hide-layout", e.hideLayout);
    mod->setSavedValue("hitboxes", e.hitboxes);
    mod->setSavedValue("fillers", e.fillers);
    mod->setSavedValue("parallax", e.parallax);
    mod->setSavedValue("pulse", e.pulse);
    mod->setSavedValue("sections", e.sections);
    mod->setSavedValue("keep-black", e.keepBlack);
}

Rgb levelColor(LevelEditorLayer* editor, int channel) {
    if (auto action = editor->m_effectManager->getColorAction(channel))
        return {action->m_color.r, action->m_color.g, action->m_color.b};
    return {255, 255, 255};
}

bool setLevelColor(LevelEditorLayer* editor, int channel, Rgb color) {
    // 1005 and 1006 are the player colors, which a level can't set.
    if (channel < 1 || channel > 1014 || channel == 1005 || channel == 1006) return false;
    auto action = editor->m_effectManager->getColorAction(channel);
    setChannel(editor, channel, {color, action ? action->m_currentOpacity : 1.f, action && action->m_blending});
    refreshColors(editor);
    return true;
}

// Objects that are black through a channel the mod is about to recolor move to the game's fixed
// Black color (1010), so they look the same afterwards.
void protectBlack(LevelEditorLayer* editor, int base) {
    auto groups = savedGroups(editor).value_or(Groups{});
    auto changes = [base](int channel) {
        return channel == 1009 || (channel >= 1000 && channel <= 1002) ||
               (channel >= base && channel <= channelFor(base, TotalPaint - 1));
    };
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (isMine(obj, groups)) continue;
        for (auto part : {obj->m_baseColor, obj->m_detailColor}) {
            if (!part || !changes(part->getColorMode()) || !isBlack(shownColor(editor, part))) continue;
            part->m_colorID = 1010;
            part->m_usesHSV = false;
        }
    }
}

void applyColors(LevelEditorLayer* editor, Style const& s) {
    int base = Mod::get()->getSettingValue<int64_t>("color-channel");
    if (currentExtras().keepBlack) protectBlack(editor, base);
    for (int paint = 0; paint < TotalPaint; paint++)
        setChannel(editor, channelFor(base, paint), paintOf(s, paint));
    setChannel(editor, 1009, paintOf(s, GroundCol));  // ground 2
    editor->m_levelSettings->m_backgroundIndex = s.bgTexture;
    editor->m_levelSettings->m_groundIndex = s.groundTexture;
    refreshColors(editor);
}

std::string describeLevel(LevelEditorLayer* editor) {
    auto groups = savedGroups(editor).value_or(Groups{});
    int blocks = 0, slopes = 0, hazards = 0, orbs = 0;
    float endX = 0, top = 0;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (isMine(obj, groups) || obj->m_isTrigger) continue;
        auto type = obj->m_objectType;
        if (type == GameObjectType::Decoration) continue;
        if (type == GameObjectType::Solid) blocks++;
        else if (type == GameObjectType::Slope) slopes++;
        else if (isHazard(type)) hazards++;
        else if (isInteractive(type)) orbs++;
        endX = std::max(endX, obj->getPosition().x);
        top = std::max(top, obj->getPosition().y - GROUND);
    }
    auto selected = editor->m_editorUI->getSelectedObjects();
    return fmt::format("{} blocks, {} slopes, {} hazards, {} orbs/pads/portals, {} blocks long, {} blocks high, {} objects selected",
        blocks, slopes, hazards, orbs, (int)(endX / 30), (int)(top / 30), selected ? selected->count() : 0);
}

std::string removeDeco(LevelEditorLayer* editor) {
    auto groups = savedGroups(editor);
    if (!groups) return "There is no deco from this mod in the level.";
    auto [removed, shown] = clearDeco(editor, *groups);
    editor->m_editorUI->updateButtons();
    return fmt::format("Removed {} deco objects and unhid {} layout blocks.", removed, shown);
}

std::string applyDeco(LevelEditorLayer* editor, Style const& s) {
    int base = Mod::get()->getSettingValue<int64_t>("color-channel");
    int firstLayer = Mod::get()->getSettingValue<int64_t>("first-editor-layer");
    auto const& extras = currentExtras();
    auto ui = editor->m_editorUI;

    // Colors go in first, so they change even if there is nothing new to place.
    applyColors(editor, s);

    // The selection if there is one, otherwise the whole level.
    auto selected = ui->getSelectedObjects();
    bool hasSelection = selected && selected->count();

    Groups groups;
    if (auto saved = savedGroups(editor)) groups = *saved;
    if (groups.legacy) {  // move deco from an older version off the highest groups
        if (hasSelection) return "Colors applied. This level has deco from an older version: press Remove first, then Apply.";
        clearDeco(editor, groups);
        groups = {};
    }
    auto source = hasSelection ? selected : editor->m_objects;

    Cells solid, taken, filled;
    std::vector<Slope> slopes;
    std::vector<Piece> extra;         // odd blocks, halos, fillers
    std::vector<GameObject*> layout;  // blocks that may be hidden
    int targets = 0, skipped = 0, black = 0;
    int minX = std::numeric_limits<int>::max(), maxX = std::numeric_limits<int>::min();
    int minY = minX, maxY = maxX;
    auto cover = [&](Rect r) {
        targets++;
        minX = std::min(minX, (int)std::floor((r.x + 1) / 30));
        maxX = std::max(maxX, (int)std::floor((r.x + r.w - 1) / 30));
        minY = std::min(minY, (int)std::floor((r.y + 1) / 30));
        maxY = std::max(maxY, (int)std::floor((r.y + r.h - 1) / 30));
    };
    auto add = [&](std::vector<Piece> const& more) { extra.insert(extra.end(), more.begin(), more.end()); };
    bool fillOn = s.on[Fill] && !s.ids[Fill].empty();

    for (auto obj : CCArrayExt<GameObject*>(source)) {
        if (isMine(obj, groups) || obj->m_isTrigger) continue;
        auto type = obj->m_objectType;
        auto r = rectOf(obj);
        if (r.w <= 0 || r.h <= 0 || r.y + r.h <= 0) continue;

        bool block = type == GameObjectType::Solid || type == GameObjectType::Breakable;
        bool coverable = block || type == GameObjectType::Slope || type == GameObjectType::Decoration;
        if (coverable && extras.keepBlack && isBlackObject(editor, obj)) {
            if (isMarked(obj, groups.hidden)) {  // hidden by an earlier Apply
                showLayout(editor, obj, groups);
                cover(r);  // so the old deco on top of it goes too
                targets--;
            }
            if (type != GameObjectType::Decoration) black++;
            continue;
        }
        bool filler = (block && obj->m_isNoTouch) ||
            (type == GameObjectType::Decoration && (hasSelection || looksLikeBlock(obj)) && r.w >= 14 && r.h >= 14);
        if (filler) {
            if (!extras.fillers || r.w > 300 || r.h > 300) continue;
            cover(r);
            if (onGrid(r)) {
                for (auto c : cellsOf(obj))
                    if (c.second >= 0) filled.insert(c);
            } else {
                Style plain = s;  // no outline or glow: it has no hitbox
                plain.on[Edge] = plain.on[Glow] = false;
                add(planBlock(plain, r));
            }
            if (fillOn) layout.push_back(obj);
        } else if (block) {
            if (onGrid(r)) {
                cover(r);
                for (auto c : cellsOf(obj))
                    if (c.second >= 0) solid.insert(c);
            } else if (extras.hitboxes) {
                cover(r);
                add(planBlock(s, r));
            } else continue;
            if (fillOn) layout.push_back(obj);
        } else if (!extras.hitboxes || obj->m_isNoTouch) {
            continue;
        } else if (type == GameObjectType::Slope) {
            auto corner = slopeCorner(obj->isFlipX(), obj->isFlipY(), obj->getRotation());
            if (!corner.first) { skipped++; continue; }
            cover(r);
            if (obj->m_slopeIsHazard) {  // must stay visible
                if (s.on[Glow]) add(planHalo(r, true));
                continue;
            }
            slopes.push_back({r, corner.first, corner.second});
            if (fillOn) layout.push_back(obj);
        } else if (isHazard(type) || isInteractive(type)) {
            if (!s.on[Glow]) continue;
            cover(r);
            add(planHalo(r, isHazard(type)));
        }
    }
    if (!targets)
        return black ? fmt::format("Colors applied. All {} blocks are black, so they were left alone. Turn off Keep black objects to decorate them.", black)
                     : "Colors applied. Nothing found to decorate.";
    for (auto c : solid) filled.erase(c);
    if (!filled.empty()) add(planFillers(s, filled));

    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (isMine(obj, groups) || obj->m_isTrigger) continue;
        auto cells = cellsOf(obj);
        taken.insert(cells.begin(), cells.end());
        auto p = obj->getPosition();  // small objects may not cover a cell center
        taken.insert({(int)std::floor(p.x / 30), (int)std::floor((p.y - GROUND) / 30)});
    }

    // Re-applying replaces the old deco in the same columns instead of stacking it.
    std::vector<GameObject*> old;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (!isMine(obj, groups) || obj->m_objectID == TAG_ID) continue;
        int col = (int)std::floor(obj->getPosition().x / 30);
        int row = (int)std::floor((obj->getPosition().y - GROUND) / 30);
        bool scenery = obj->m_zLayer == static_cast<ZLayer>(-5);  // always rebuilt whole
        bool behind = obj->m_zLayer == static_cast<ZLayer>(-3) && row <= maxY + 7;  // pillars, air
        bool trigger = obj->m_objectID == 901 || obj->m_objectID == 1006 || obj->m_objectID == 899;  // always rebuilt whole
        if (scenery || trigger || (col >= minX - 1 && col <= maxX + 1 && (behind || (row >= minY - 4 && row <= maxY + 3))))
            old.push_back(obj);
    }

    // Measure each object once, and drop anything that isn't decoration.
    std::map<int, CCSize> sizes;
    auto pieces = plan(s, solid, taken, slopes);
    pieces.insert(pieces.end(), extra.begin(), extra.end());
    // The background spans the whole level, even when only a selection is decorated.
    int sceneMin = minX, sceneMax = maxX;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (isMine(obj, groups) || obj->m_objectType != GameObjectType::Solid) continue;
        int col = (int)std::floor(obj->getPosition().x / 30);
        sceneMin = std::min(sceneMin, col);
        sceneMax = std::max(sceneMax, col);
    }
    auto scenery = planScene(s, sceneMin, sceneMax);
    pieces.insert(pieces.end(), scenery.begin(), scenery.end());

    if (!groups.marker) {
        auto chosen = chooseGroups(editor);
        if (!chosen) return fmt::format("Colors applied, but the level has fewer than {} free groups left for the deco.", CatCount + 2);
        groups = *chosen;
    }

    std::string data;
    int count = 0;
    for (auto& p : pieces) {
        auto found = sizes.find(p.id);
        if (found == sizes.end()) {
            CCSize size = {0, 0};
            if (float known = nativeSize(p.id)) size = CCSize(known, known);
            else if (isDecorationID(p.id)) size = GameObject::createWithKey(p.id)->getContentSize();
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

        // 121 = no touch, so deco never changes gameplay. 20 = editor layer.
        data += fmt::format("1,{},2,{:.3f},3,{:.3f},6,{:.3f},20,{},21,{},22,{},24,{},25,{},57,{}.{},121,1,128,{:.4f},129,{:.4f}",
            p.id, p.x, y, p.rotation, firstLayer + p.category, channel, channel,
            p.zLayer, p.zOrder, groups.marker, groups.cat[p.category], sx, sy);
        if (p.flipX) data += ",4,1";
        if (p.flipY) data += ",5,1";
        if (p.zLayer == -5) data += ",64,1,67,1";  // scenery ignores fade and enter effects
        if (p.category == CatAir || p.paint == HazeCol) data += ",103,1";  // high detail: off on low detail mode
        data += ";";
        count++;
    }
    if (!count) return "Colors applied. This style produced no objects; check its slots in Objects.";

    // Existing color triggers override channel colors during play.
    int colorTriggers = 0;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        int id = obj->m_objectID;
        if (isMine(obj, groups)) continue;
        if (id == 899 || id == 29 || id == 30 || id == 105 || id == 744 || id == 915) colorTriggers++;
    }

    std::vector<SpeedChange> speeds;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects))
        if (int speed = speedOf(obj->m_objectID); speed >= 0) speeds.push_back({obj->getPosition().x, speed});
    float bpm = Mod::get()->getSettingValue<int64_t>("song-bpm");
    auto beats = beatPositions(bpm, 2, (sceneMax + 1) * 30.f, startSpeedOf(editor), speeds);
    std::array<int, TotalPaint> channels;
    for (int paint = 0; paint < TotalPaint; paint++) channels[paint] = channelFor(base, paint);

    int triggers = 0;
    for (auto& t : planTriggers(s, extras, sceneMax, beats, groups.cat, channels)) {
        data += fmt::format("1,{},2,{:.2f},3,{},20,{},57,{}.{}", t.id, t.x, t.y, firstLayer + CatTrigger, groups.marker, groups.cat[CatTrigger]);
        auto& c = t.ink.color;
        if (t.id == 901 && t.follow > 0)  // 141 = lock to camera X, 143 = how strongly
            data += fmt::format(",51,{},10,{},28,0,29,0,141,1,143,{:.2f};", t.target, t.duration, t.follow);
        else if (t.id == 901)  // 30 = ease in and out
            data += fmt::format(",51,{},10,{},28,{},29,{},30,1,85,2;", t.target, t.duration, (int)t.moveX, (int)t.moveY);
        else if (t.id == 899)
            data += fmt::format(",23,{},7,{},8,{},9,{},10,{},35,{:.2f},17,{};",
                t.target, c.r, c.g, c.b, t.duration, t.ink.opacity, t.ink.blending ? 1 : 0);
        else
            data += fmt::format(",51,{},52,0,7,{},8,{},9,{},45,0.05,46,0.05,47,{};", t.target, c.r, c.g, c.b, t.duration);
        triggers++;
    }

    ui->deselectAll();
    for (auto obj : old) editor->removeObject(obj, true);

    // Placed without the editor's object limit, as one undo step.
    if (auto placed = editor->createObjectsFromString(data, true, true); placed && placed->count())
        editor->addToUndoList(UndoObject::createWithArray(placed, UndoCommand::Paste), false);
    ui->deselectAll();

    // Hide the layout under the new deco, or bring it back if the option is off.
    int hidden = 0;
    for (auto obj : layout) {
        bool ours = isMarked(obj, groups.hidden);
        if (!extras.hideLayout) {
            if (ours) obj->m_isHide = false;
            continue;
        }
        if (!ours) {
            if (obj->m_isHide) continue;  // hidden by the builder, leave it alone
            obj->addToGroup(groups.hidden);
            editor->addToGroup(obj, groups.hidden, false);
            if (!isMarked(obj, groups.hidden)) continue;  // no free group slot, so don't hide
        }
        obj->m_isHide = true;
        hidden++;
    }
    refreshColors(editor);
    ui->updateButtons();

    auto [low, high] = std::minmax_element(groups.cat.begin(), groups.cat.end());
    auto msg = fmt::format("Placed {} deco objects and {} triggers in groups {}-{}. Hid {} layout blocks.",
        count, triggers, std::min(groups.marker, *low), *high, hidden);
    if (black) msg += fmt::format(" Left {} black blocks alone.", black);
    if (skipped) msg += fmt::format(" Skipped {} tilted slopes.", skipped);
    if (colorTriggers > 0) msg += fmt::format(" Note: {} color triggers here may override the colors.", colorTriggers);
    return msg;
}

}  // namespace deco
