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

// ---- Colors: tap a swatch to edit it ----
class ColorsPopup : public geode::Popup {
    bool setup() {
        if (!Popup::init(420, 250)) return false;
        this->setTitle("Colors");
        auto menu = addMenu(m_mainLayer);
        for (int i = 0; i < PaintCount; i++) {
            float x = 55.f + (i % 5) * 77.5f, y = 165.f - (i / 5) * 80;
            auto c = currentStyle().colors[i];
            ccColor3B color = {(GLubyte)c.r, (GLubyte)c.g, (GLubyte)c.b};
            auto swatch = CCSprite::createWithSpriteFrameName("GJ_colorBtn_001.png");
            swatch->setColor(color);
            auto button = CCMenuItemExt::createSpriteExtra(swatch, [i, swatch](CCMenuItemSpriteExtra*) {
                auto now = swatch->getColor();
                auto picker = ColorPickPopup::create(now);
                picker->setCallback([i, target = Ref<CCSprite>(swatch)](ccColor4B const& c) {
                    currentStyle().colors[i] = {c.r, c.g, c.b};
                    target->setColor({c.r, c.g, c.b});
                    saveStyle();
                });
                picker->show();
            });
            button->setPosition({x, y});
            menu->addChild(button);
            addLabel(m_mainLayer, PAINT_NAMES[i], {x, y - 30}, .35f);
        }
        addLabel(m_mainLayer, "Press Apply to update the level", {210, 30}, .3f);
        return true;
    }

public:
    static ColorsPopup* create() {
        auto ret = new ColorsPopup();
        if (ret->setup()) {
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
            this->say("AI: " + runCommand(currentStyle(), text));
            saveStyle();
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
        if (result.contains("patch")) notes = patchStyle(currentStyle(), result["patch"]);
        saveStyle();
        this->remember("user", asked);
        this->remember("assistant", answer);
        auto reply = result.contains("reply") ? result["reply"].asString().unwrapOr("Done.") : std::string("Done.");
        this->say("AI: " + reply + " " + notes);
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
    CCLabelBMFont* m_name = nullptr;
    int m_index = -1;

    bool init(LevelEditorLayer* editor) {
        if (!Popup::init(360, 240)) return false;
        m_editor = editor;
        this->setTitle("Smart Auto Deco");
        this->scheduleUpdate();
        auto menu = addMenu(m_mainLayer);

        addPanel(m_mainLayer, {180, 190}, {320, 36});
        m_name = addLabel(m_mainLayer, currentStyle().name, {180, 190}, .6f);
        addButton(menu, "<", {45, 190}, [this] { this->choose(-1); });
        addButton(menu, ">", {315, 190}, [this] { this->choose(1); });
        addLabel(m_mainLayer, "Select blocks first, or nothing for the whole level", {180, 160}, .25f);

        addButton(menu, "Options", {65, 125}, [] { OptionsPopup::create()->show(); });
        addButton(menu, "Colors", {180, 125}, [] { ColorsPopup::create()->show(); });
        addButton(menu, "Objects", {295, 125}, [this] { ObjectsPopup::create(m_editor)->show(); });
        addButton(menu, "AI chat", {180, 85}, [this] { ChatPopup::create(m_editor)->show(); });
        addButton(menu, "Apply", {110, 35}, [this] { notify(applyDeco(m_editor, currentStyle())); }, .8f);
        addButton(menu, "Remove deco", {255, 35}, [this] { notify(removeDeco(m_editor)); });
        return true;
    }

    // The AI chat can change the style while this menu is open.
    void update(float) override {
        if (currentStyle().name != m_name->getString()) m_name->setString(currentStyle().name.c_str());
    }

    void choose(int d) {
        auto list = presets();
        int n = (int)list.size();
        if (m_index < 0) {
            m_index = 0;
            for (int i = 0; i < n; i++)
                if (list[i].name == currentStyle().name) m_index = i;
        }
        m_index = (m_index + d + n) % n;
        saveStyle();  // keep edits to the style being left
        loadPreset(list[m_index].name);
        m_name->setString(currentStyle().name.c_str());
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
