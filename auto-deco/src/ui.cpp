#include "engine.hpp"
#include "commands.hpp"
#include <GUI/CCControlExtension/CCScale9Sprite.h>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/EditorUI.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/ObjectToolbox.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextArea.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>

using namespace geode::prelude;

namespace deco {
namespace {

void notify(std::string const& text) {
    Notification::create(text, NotificationIcon::Info, 3.f)->show();
}

template <class F>
void addButton(CCMenu* menu, char const* text, CCPoint pos, F callback, float scale = .6f) {
    auto button = CCMenuItemExt::createSpriteExtra(
        ButtonSprite::create(text), [callback](CCMenuItemSpriteExtra*) mutable { callback(); });
    button->getNormalImage()->setScale(scale);
    button->setContentSize(button->getNormalImage()->getScaledContentSize());
    button->getNormalImage()->setPosition(button->getContentSize() / 2);
    button->setPosition(pos);
    menu->addChild(button);
}

CCLabelBMFont* addLabel(CCNode* parent, std::string const& text, CCPoint pos, float scale) {
    auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
    label->setScale(scale);
    label->setPosition(pos);
    parent->addChild(label);
    return label;
}

// ---- Object slots: any decoration object in the game can go in any slot ----
class ObjectsPopup : public geode::Popup {
    LevelEditorLayer* m_editor = nullptr;
    CCMenu* m_menu = nullptr;
    CCLabelBMFont* m_slotLabel = nullptr;
    CCLabelBMFont* m_results = nullptr;
    TextInput* m_ids = nullptr;
    TextInput* m_search = nullptr;
    int m_slot = Top;

    bool init(LevelEditorLayer* editor) {
        if (!Popup::init(420, 280)) return false;
        m_editor = editor;
        this->setTitle("Objects");
        m_menu = CCMenu::create();
        m_menu->setPosition({0, 0});
        m_mainLayer->addChild(m_menu);

        m_slotLabel = addLabel(m_mainLayer, "", {210, 235}, .5f);
        addButton(m_menu, "<", {90, 235}, [this] { this->step(-1); });
        addButton(m_menu, ">", {330, 235}, [this] { this->step(1); });

        m_ids = TextInput::create(360, "Object IDs, e.g. 406,407", "chatFont.fnt");
        m_ids->setCommonFilter(CommonFilter::Any);
        m_ids->setMaxCharCount(200);
        m_ids->setPosition({210, 200});
        m_mainLayer->addChild(m_ids);

        addButton(m_menu, "Save IDs", {100, 165}, [this] { this->saveIds(); });
        addButton(m_menu, "Use selected objects", {275, 165}, [this] { this->useSelected(); });

        m_search = TextInput::create(260, "Search all objects: grass, gear...", "chatFont.fnt");
        m_search->setCommonFilter(CommonFilter::Any);
        m_search->setPosition({165, 128});
        m_mainLayer->addChild(m_search);
        addButton(m_menu, "Search", {350, 128}, [this] { this->search(); });

        m_results = addLabel(m_mainLayer, "", {210, 60}, .3f);
        this->refresh();
        return true;
    }

    void step(int d) {
        m_slot = (m_slot + d + SlotCount) % SlotCount;
        this->refresh();
    }

    void refresh() {
        auto& s = currentStyle();
        m_slotLabel->setString(fmt::format("Slot: {} ({})", SLOT_NAMES[m_slot], s.on[m_slot] ? "on" : "off").c_str());
        std::string text;
        for (int id : s.ids[m_slot]) text += (text.empty() ? "" : ",") + std::to_string(id);
        m_ids->setString(text);
    }

    void setSlot(std::vector<int> const& ids) {
        auto list = matjson::Value::array();
        for (int id : ids) list.push(id);
        auto slots = matjson::makeObject({});
        slots[SLOT_NAMES[m_slot]] = list;
        auto notes = patchStyle(currentStyle(), matjson::makeObject({{"slots", slots}}));
        saveStyle();
        this->refresh();
        notify(notes.empty() ? "Saved." : notes);
    }

    void saveIds() {
        std::vector<int> ids;
        std::string digits;
        for (char c : m_ids->getString() + ",") {
            if (std::isdigit((unsigned char)c)) digits += c;
            else if (!digits.empty()) {
                if (digits.size() < 6) ids.push_back(std::stoi(digits));
                digits.clear();
            }
        }
        this->setSlot(ids);
    }

    void useSelected() {
        std::set<int> unique;
        if (auto selected = m_editor->m_editorUI->getSelectedObjects())
            for (auto obj : CCArrayExt<GameObject*>(selected)) unique.insert(obj->m_objectID);
        if (unique.empty()) return notify("Select some objects in the editor first.");
        this->setSlot({unique.begin(), unique.end()});
    }

    // Searches every object the editor knows, by its sprite name.
    void search() {
        auto query = lower(m_search->getString());
        if (query.empty()) return;
        std::string out;
        int shown = 0, total = 0;
        for (auto& [id, frame] : ObjectToolbox::sharedState()->m_allKeys) {
            std::string name = frame;
            if (lower(name).find(query) == std::string::npos || !isDecorationID(id)) continue;
            total++;
            if (shown >= 12) continue;
            if (name.size() > 24) name.resize(24);
            out += fmt::format("{} {}{}", id, name, ++shown % 2 ? "    " : "\n");
        }
        m_results->setString(total ? fmt::format("{}\n({} matches)", out, total).c_str() : "No decoration matches.");
    }

public:
    static ObjectsPopup* create(LevelEditorLayer* editor) {
        auto ret = new ObjectsPopup();
        if (ret->init(editor)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

CCMenu* addMenu(CCNode* parent) {
    auto menu = CCMenu::create();
    menu->setPosition({0, 0});
    parent->addChild(menu);
    return menu;
}

void addPanel(CCNode* parent, CCPoint center, CCSize size) {
    auto panel = cocos2d::extension::CCScale9Sprite::create("square02_001.png");
    panel->setContentSize(size);
    panel->setPosition(center);
    panel->setOpacity(70);
    parent->addChild(panel, -1);
}

// ---- Options: everything adjustable about the current style ----
class OptionsPopup : public geode::Popup {
    CCNode* m_body = nullptr;

    bool setup() {
        if (!Popup::init(420, 280)) return false;
        this->setTitle("Style Options");
        this->rebuild();
        return true;
    }

    void rebuild() {
        if (m_body) m_body->removeFromParent();
        m_body = CCNode::create();
        m_mainLayer->addChild(m_body);
        auto menu = addMenu(m_body);
        auto& s = currentStyle();

        addPanel(m_body, {210, 195}, {390, 100});
        for (int i = 0; i < SlotCount; i++) {
            float x = 40.f + (i % 3) * 130, y = 228.f - (i / 3) * 32;
            auto toggle = CCMenuItemExt::createTogglerWithStandardSprites(.6f, [i](CCMenuItemToggler* t) {
                currentStyle().on[i] = !t->isToggled();  // state before the tap
                saveStyle();
            });
            toggle->toggle(s.on[i]);
            toggle->setPosition({x, y});
            menu->addChild(toggle);
            addLabel(m_body, SLOT_NAMES[i], {x + 18, y}, .4f)->setAnchorPoint({0, .5f});
        }

        // Spacing is shown reversed, so "+" always means more.
        this->row(menu, 125, "Deco amount", std::to_string(13 - s.spacing), [](int d) {
            currentStyle().spacing = std::clamp(currentStyle().spacing - d, 1, 12);
        });
        this->row(menu, 98, "Outline size", std::to_string((int)s.edgeWidth), [](int d) {
            currentStyle().edgeWidth = std::clamp(currentStyle().edgeWidth + d, 1.f, 8.f);
        });
        this->row(menu, 71, "Air filler", std::to_string(s.air), [](int d) {
            currentStyle().air = std::clamp(currentStyle().air + d, 1, 10);
        });
        this->row(menu, 44, "Background", s.scene, [](int d) {
            int i = 0;
            for (int k = 0; k < SceneCount; k++)
                if (currentStyle().scene == SCENE_NAMES[k]) i = k;
            currentStyle().scene = SCENE_NAMES[(i + d + SceneCount) % SceneCount];
        });
        addButton(menu, "Reset style", {210, 17}, [this] {
            for (auto& p : presets())
                if (p.name == currentStyle().name) currentStyle() = p;
            saveStyle();
            this->later();
        }, .5f);
    }

    template <class F>
    void row(CCMenu* menu, float y, char const* name, std::string const& value, F change) {
        addLabel(m_body, name, {40, y}, .4f)->setAnchorPoint({0, .5f});
        addLabel(m_body, value, {290, y}, .4f);
        auto step = [this, change](int d) {
            change(d);
            saveStyle();
            this->later();
        };
        addButton(menu, "-", {225, y}, [step] { step(-1); }, .5f);
        addButton(menu, "+", {355, y}, [step] { step(1); }, .5f);
    }

    // Rebuild on the next frame, so a button is never deleted inside its own callback.
    void later() {
        queueInMainThread([self = Ref<OptionsPopup>(this)] { self->rebuild(); });
    }

public:
    static OptionsPopup* create() {
        auto ret = new OptionsPopup();
        if (ret->setup()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

// ---- Colors: tap a swatch and the level updates right away ----
class ColorsPopup : public geode::Popup {
    LevelEditorLayer* m_editor = nullptr;
    TextInput* m_channel = nullptr;

    bool init(LevelEditorLayer* editor) {
        if (!Popup::init(420, 270)) return false;
        m_editor = editor;
        this->setTitle("Colors");
        auto menu = addMenu(m_mainLayer);
        addPanel(m_mainLayer, {210, 150}, {396, 160});
        for (int i = 0; i < PaintCount; i++) {
            float x = 55.f + (i % 5) * 77.5f, y = 195.f - (i / 5) * 75;
            auto c = currentStyle().colors[i];
            auto swatch = CCSprite::createWithSpriteFrameName("GJ_colorBtn_001.png");
            swatch->setColor({(GLubyte)c.r, (GLubyte)c.g, (GLubyte)c.b});
            auto button = CCMenuItemExt::createSpriteExtra(swatch, [this, i, swatch](CCMenuItemSpriteExtra*) {
                auto picker = ColorPickPopup::create(swatch->getColor());
                picker->setCallback([self = Ref<ColorsPopup>(this), i, target = Ref<CCSprite>(swatch)](ccColor4B const& c) {
                    currentStyle().colors[i] = {c.r, c.g, c.b};
                    target->setColor({c.r, c.g, c.b});
                    saveStyle();
                    applyColors(self->m_editor, currentStyle());
                });
                picker->show();
            });
            button->setPosition({x, y});
            menu->addChild(button);
            addLabel(m_mainLayer, PAINT_NAMES[i], {x, y - 29}, .35f);
        }

        addLabel(m_mainLayer, "Any level channel:", {80, 40}, .35f);
        m_channel = TextInput::create(80, "1-999", "chatFont.fnt");
        m_channel->setCommonFilter(CommonFilter::Uint);
        m_channel->setMaxCharCount(4);
        m_channel->setPosition({200, 40});
        m_mainLayer->addChild(m_channel);
        addButton(menu, "Edit channel", {320, 40}, [this] { this->editChannel(); }, .55f);
        return true;
    }

    void editChannel() {
        auto text = m_channel->getString();
        int id = text.empty() || text.size() > 4 ? 0 : std::stoi(text);
        if (id < 1 || id > 1014 || id == 1005 || id == 1006) return notify("Enter a color channel number first.");
        auto c = levelColor(m_editor, id);
        auto picker = ColorPickPopup::create(ccColor3B{(GLubyte)c.r, (GLubyte)c.g, (GLubyte)c.b});
        picker->setCallback([editor = m_editor, id](ccColor4B const& c) {
            setLevelColor(editor, id, {c.r, c.g, c.b});
        });
        picker->show();
    }

public:
    static ColorsPopup* create(LevelEditorLayer* editor) {
        auto ret = new ColorsPopup();
        if (ret->init(editor)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

// ---- AI chat. The AI edits style settings; placement stays rule based ----
std::string systemPrompt() {
    return
        "You configure a Geometry Dash auto-decoration mod. You never place objects or give coordinates. "
        "Reply with ONLY a JSON object: {\"reply\": short text, \"patch\": {...}}. "
        "patch may contain: preset (Modern, Glow Neon, Tech, Nature, Lava, Ice, Night City, Retro), name, "
        "colors {fill,edge,design,accent,glow,bg,ground,line,air,scene: [r,g,b]}, "
        "slots {fill,edge,design,top,hanging,center,backdrop,glow,air: [object ids]}, on {slot: bool}, "
        "spacing (1-12, higher is less deco), edgeWidth (1-8), bgTexture (1-59), groundTexture (1-22), air (1-10, floating filler amount), "
        "scene (none, stars, city, hills, clouds: background scenery behind the level). "
        "channels: {\"channel number\": [r,g,b]} edits any color channel of the level "
        "(1-999 custom, 1000 background, 1001 ground, 1002 line, 1004 object). "
        "extras: {hideLayout, hitboxes, fillers, parallax, pulse: bool} controls what Apply does. "
        "Slopes are covered by hitboxes, non-hitbox filling blocks by fillers, move triggers by parallax, "
        "pulse triggers by pulse. "
        "When asked for a background, set scene, colors bg/scene/ground and bgTexture. "
        "Only change what was asked. Only use object ids you are sure of; these are safe: "
        "fill/edge/air 211; block designs 1861-1885; grass 406-408,940-942; chains 41,106,107,110; "
        "clouds 129-131,222-224; pillars 450-452; cogwheels 85-87; wheels 137-139; "
        "cartwheels 180-182; geometric 394-396; fire 920,923,924; glow 503. "
        "Current style: " + styleToJson(currentStyle()).dump(matjson::NO_INDENTATION);
}

class ChatPopup : public geode::Popup {
    LevelEditorLayer* m_editor = nullptr;
    ScrollLayer* m_scroll = nullptr;
    TextInput* m_input = nullptr;
    async::TaskHolder<web::WebResponse> m_task;
    matjson::Value m_history = matjson::Value::array();

    bool init(LevelEditorLayer* editor) {
        if (!Popup::init(420, 280)) return false;
        m_editor = editor;
        this->setTitle("Deco AI");

        m_scroll = ScrollLayer::create({380, 160});
        m_scroll->setPosition({20, 80});
        m_scroll->m_contentLayer->setLayout(ScrollLayer::createDefaultListLayout(6.f));
        m_mainLayer->addChild(m_scroll);

        m_input = TextInput::create(300, "e.g. dark ice style, less deco", "chatFont.fnt");
        m_input->setCommonFilter(CommonFilter::Any);
        m_input->setMaxCharCount(300);
        m_input->setPosition({170, 55});
        m_mainLayer->addChild(m_input);

        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        m_mainLayer->addChild(menu);
        addButton(menu, "Send", {368, 55}, [this] { this->send(); });
        addButton(menu, "Make background", {125, 22}, [this] { this->send("make a background"); });
        addButton(menu, "Apply", {310, 22}, [this] { this->say(applyDeco(m_editor, currentStyle())); });
        addPanel(m_mainLayer, {210, 160}, {390, 168});

        bool online = !Mod::get()->getSettingValue<std::string>("ai-key").empty();
        this->say(online ? "AI: Describe the look you want, then press Apply."
                         : "AI: Offline mode. Try \"lava with blue background\". Add an API key in mod settings.");
        return true;
    }

    void say(std::string const& text) {
        auto area = SimpleTextArea::create(text, "chatFont.fnt", .6f, 370);
        m_scroll->m_contentLayer->addChild(area);
        m_scroll->m_contentLayer->updateLayout();
        // stay on the newest message once the list is taller than the window
        if (m_scroll->m_contentLayer->getContentHeight() > 160) m_scroll->m_contentLayer->setPositionY(0);
    }

    void remember(char const* role, std::string const& text) {
        m_history.push(matjson::makeObject({{"role", role}, {"content", text}}));
    }

    void send(std::string text = "") {
        if (text.empty()) text = m_input->getString();
        if (text.empty() || m_task.isPending()) return;
        m_input->setString("");
        this->say("You: " + text);

        auto mod = Mod::get();
        auto key = mod->getSettingValue<std::string>("ai-key");
        if (key.empty()) {
            ChannelColors channels;
            auto before = styleToJson(currentStyle()).dump(matjson::NO_INDENTATION);
            this->say("AI: " + runCommand(currentStyle(), text, &currentExtras(), &channels));
            saveStyle();
            saveExtras();
            if (before != styleToJson(currentStyle()).dump(matjson::NO_INDENTATION))
                applyColors(m_editor, currentStyle());
            for (auto& [id, color] : channels) setLevelColor(m_editor, id, color);
            return;
        }

        bool claude = mod->getSettingValue<std::string>("ai-provider") == "anthropic";
        auto url = mod->getSettingValue<std::string>("ai-url");
        if (url.empty())
            url = claude ? "https://api.anthropic.com/v1/messages" : "https://api.openai.com/v1/chat/completions";

        // Keep only recent turns, starting with a user message.
        auto messages = matjson::Value::array();
        std::vector<matjson::Value> past;
        for (auto& m : m_history) past.push_back(m);
        for (size_t i = past.size() > 8 ? past.size() - 8 : 0; i < past.size(); i++) messages.push(past[i]);
        if (!claude) {
            auto withSystem = matjson::Value::array();
            withSystem.push(matjson::makeObject({{"role", "system"}, {"content", systemPrompt()}}));
            for (auto& m : messages) withSystem.push(m);
            messages = withSystem;
        }
        messages.push(matjson::makeObject({{"role", "user"}, {"content", text}}));

        auto body = matjson::makeObject({{"model", mod->getSettingValue<std::string>("ai-model")}, {"messages", messages}});
        auto request = web::WebRequest();
        if (claude) {
            body["max_tokens"] = 1500;
            body["system"] = systemPrompt();
            request.header("x-api-key", key);
            request.header("anthropic-version", "2023-06-01");
        } else {
            request.header("Authorization", "Bearer " + key);
        }
        request.timeout(asp::Duration::fromSecs(60));
        request.bodyJSON(body);

        this->say("AI: thinking...");
        m_task.spawn(request.post(url), [this, text, claude](web::WebResponse response) {
            this->receive(text, claude, response);
        });
    }

    void receive(std::string const& asked, bool claude, web::WebResponse const& response) {
        auto json = response.json().unwrapOr(matjson::makeObject({}));
        if (!response.ok()) {
            std::string why;
            if (json.contains("error") && json["error"].contains("message"))
                why = json["error"]["message"].asString().unwrapOr("");
            return this->say(fmt::format("AI error {}: {}", response.code(), why));
        }
        std::string answer;
        if (claude && json.contains("content") && json["content"].isArray()) {
            for (auto& block : json["content"])
                if (block.contains("text")) answer += block["text"].asString().unwrapOr("");
        } else if (!claude && json.contains("choices") && json["choices"].isArray()) {
            for (auto& choice : json["choices"]) {
                if (choice.contains("message") && choice["message"].contains("content"))
                    answer = choice["message"]["content"].asString().unwrapOr("");
                break;
            }
        }

        auto start = answer.find('{');
        auto end = answer.rfind('}');
        if (start == std::string::npos || end == std::string::npos || end < start)
            return this->say("AI: " + (answer.empty() ? std::string("Empty reply.") : answer));
        auto parsed = matjson::parse(answer.substr(start, end - start + 1));
        if (!parsed) return this->say("AI: I couldn't read that reply. Try again.");
        auto result = parsed.unwrap();

        std::string notes;
        if (result.contains("patch")) {
            auto const& patch = result["patch"];
            notes = patchStyle(currentStyle(), patch);
            // Color changes show in the level right away, without pressing Apply.
            if (patch.contains("colors") || patch.contains("preset")) applyColors(m_editor, currentStyle());
            this->applyPatchExtras(patch);
        }
        saveStyle();
        this->remember("user", asked);
        this->remember("assistant", answer);
        auto reply = result.contains("reply") ? result["reply"].asString().unwrapOr("Done.") : std::string("Done.");
        this->say("AI: " + reply + " " + notes);
    }

    void applyPatchExtras(matjson::Value const& patch) {
        if (patch.contains("extras") && patch["extras"].isObject()) {
            auto& e = currentExtras();
            auto flag = [&](char const* key, bool& value) {
                if (patch["extras"].contains(key)) value = patch["extras"][key].asBool().unwrapOr(value);
            };
            flag("hideLayout", e.hideLayout);
            flag("hitboxes", e.hitboxes);
            flag("fillers", e.fillers);
            flag("parallax", e.parallax);
            flag("pulse", e.pulse);
            saveExtras();
        }
        if (!patch.contains("channels") || !patch["channels"].isObject()) return;
        for (auto& value : patch["channels"]) {
            auto key = value.getKey().value_or("");
            if (key.empty() || key.size() > 4 || key.find_first_not_of("0123456789") != std::string::npos) continue;
            if (!value.isArray()) continue;
            std::vector<int> n;
            for (auto& item : value) n.push_back(std::clamp((int)item.asInt().unwrapOr(0), 0, 255));
            if (n.size() == 3) setLevelColor(m_editor, std::stoi(key), {n[0], n[1], n[2]});
        }
    }

public:
    static ChatPopup* create(LevelEditorLayer* editor) {
        auto ret = new ChatPopup();
        if (ret->init(editor)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

// ---- Main menu ----
class MenuPopup : public geode::Popup {
    LevelEditorLayer* m_editor = nullptr;
    CCNode* m_body = nullptr;
    std::string m_shown;  // what the menu currently displays
    bool m_rebuilding = false;

    bool init(LevelEditorLayer* editor) {
        if (!Popup::init(450, 290)) return false;
        m_editor = editor;
        this->setTitle("Smart Auto Deco");
        this->rebuild();
        this->scheduleUpdate();
        return true;
    }

    static std::string signature() {
        auto& e = currentExtras();
        return styleToJson(currentStyle()).dump(matjson::NO_INDENTATION) +
               fmt::format("{}{}{}{}{}", e.hideLayout, e.hitboxes, e.fillers, e.parallax, e.pulse);
    }

    // Picks up changes made by the AI chat or the other windows.
    void update(float) override {
        if (!m_rebuilding && signature() != m_shown) this->rebuild();
    }

    void wide(CCMenu* menu, char const* text, CCPoint pos, int width, float height,
              char const* texture, std::function<void()> action) {
        auto sprite = ButtonSprite::create(text, width, 0, .6f, true, "bigFont.fnt", texture, height);
        auto button = CCMenuItemExt::createSpriteExtra(
            sprite, [action](CCMenuItemSpriteExtra*) { action(); });
        button->setPosition(pos);
        menu->addChild(button);
    }

    void chip(CCPoint pos, Rgb c) {
        auto square = CCLayerColor::create(
            {(GLubyte)c.r, (GLubyte)c.g, (GLubyte)c.b, 255}, 14, 14);
        square->setPosition({pos.x - 7, pos.y - 7});
        m_body->addChild(square, 2);
    }

    void rebuild() {
        m_rebuilding = false;
        m_shown = signature();
        if (m_body) m_body->removeFromParent();
        m_body = CCNode::create();
        m_mainLayer->addChild(m_body);
        auto menu = addMenu(m_body);
        auto& s = currentStyle();

        // Left: style cards with a color preview.
        addPanel(m_body, {118, 158}, {212, 178});
        addLabel(m_body, "STYLE", {118, 236}, .4f);
        auto list = presets();
        for (int i = 0; i < (int)list.size(); i++) {
            float x = 66.f + (i % 2) * 104, y = 208.f - (i / 2) * 38;
            auto name = list[i].name;
            this->wide(menu, name.c_str(), {x, y}, 98, 28,
                       name == s.name ? "GJ_button_02.png" : "GJ_button_05.png",
                       [this, name] {
                           saveStyle();  // keep edits to the style being left
                           loadPreset(name);
                           this->later();
                       });
        }

        // Right: what Apply does.
        addPanel(m_body, {332, 158}, {208, 178});
        addLabel(m_body, "WHEN APPLYING", {332, 236}, .4f);
        auto& e = currentExtras();
        std::pair<char const*, bool*> switches[] = {
            {"Hide layout blocks", &e.hideLayout}, {"Slopes & hitboxes", &e.hitboxes},
            {"Filling blocks", &e.fillers}, {"Moving background", &e.parallax},
            {"Color pulses", &e.pulse}};
        float y = 210;
        for (auto& [text, value] : switches) {
            auto toggle = CCMenuItemExt::createTogglerWithStandardSprites(.55f, [target = value](CCMenuItemToggler* t) {
                *target = !t->isToggled();  // state before the tap
                saveExtras();
            });
            toggle->toggle(*value);
            toggle->setPosition({250, y});
            menu->addChild(toggle);
            addLabel(m_body, text, {268, y}, .35f)->setAnchorPoint({0, .5f});
            y -= 25;
        }
        // Colors of the chosen style.
        int i = 0;
        for (int paint : {FillCol, EdgeCol, DesignCol, AccentCol, GlowCol, BgCol, GroundCol, LineCol})
            this->chip({270.f + 18 * i++, 82}, s.colors[paint]);

        // Bottom: tools, then the main actions.
        this->wide(menu, "Colors", {62, 50}, 92, 26, "GJ_button_04.png",
                   [this] { ColorsPopup::create(m_editor)->show(); });
        this->wide(menu, "Options", {168, 50}, 92, 26, "GJ_button_04.png",
                   [] { OptionsPopup::create()->show(); });
        this->wide(menu, "Objects", {274, 50}, 92, 26, "GJ_button_04.png",
                   [this] { ObjectsPopup::create(m_editor)->show(); });
        this->wide(menu, "AI chat", {386, 50}, 96, 26, "GJ_button_03.png",
                   [this] { ChatPopup::create(m_editor)->show(); });
        this->wide(menu, "APPLY DECO", {158, 20}, 180, 30, "GJ_button_01.png",
                   [this] { notify(applyDeco(m_editor, currentStyle())); });
        this->wide(menu, "Remove", {352, 20}, 100, 30, "GJ_button_06.png",
                   [this] { notify(removeDeco(m_editor)); });
    }

    // Rebuild on the next frame, so a button is never deleted inside its own callback.
    void later() {
        m_rebuilding = true;
        queueInMainThread([self = Ref<MenuPopup>(this)] { self->rebuild(); });
    }

public:
    static MenuPopup* create(LevelEditorLayer* editor) {
        auto ret = new MenuPopup();
        if (ret->init(editor)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

}  // namespace

void openMenu(LevelEditorLayer* editor) {
    MenuPopup::create(editor)->show();
}

}  // namespace deco
