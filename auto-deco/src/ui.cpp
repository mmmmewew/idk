#include "engine.hpp"
#include "commands.hpp"
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/EditorUI.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/ObjectToolbox.hpp>
#include <Geode/ui/Notification.hpp>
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

// ---- AI chat. The AI edits style settings; placement stays rule based ----
std::string systemPrompt() {
    return
        "You configure a Geometry Dash auto-decoration mod. You never place objects or give coordinates. "
        "Reply with ONLY a JSON object: {\"reply\": short text, \"patch\": {...}}. "
        "patch may contain: preset (Modern, Glow Neon, Tech, Nature, Lava, Ice, Night City, Retro), name, "
        "colors {fill,edge,design,accent,glow,bg,ground,line: [r,g,b]}, "
        "slots {fill,edge,design,top,hanging,center,backdrop,glow: [object ids]}, on {slot: bool}, "
        "spacing (1-12, higher is less deco), edgeWidth (1-8), bgTexture (1-59), groundTexture (1-22). "
        "Only change what was asked. Only use object ids you are sure of; these are safe: "
        "fill/edge 211; block designs 1861-1885; grass 406-408,940-942; chains 41,106,107,110; "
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
        addButton(menu, "Apply", {210, 22}, [this] { this->say(applyDeco(m_editor, currentStyle())); });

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

    void send() {
        std::string text = m_input->getString();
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
        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        m_mainLayer->addChild(menu);

        m_name = addLabel(m_mainLayer, currentStyle().name, {180, 180}, .65f);
        addButton(menu, "<", {50, 180}, [this] { this->choose(-1); });
        addButton(menu, ">", {310, 180}, [this] { this->choose(1); });
        addLabel(m_mainLayer, "Select blocks first, or nothing for the whole level", {180, 150}, .25f);

        addButton(menu, "Apply", {110, 115}, [this] { notify(applyDeco(m_editor, currentStyle())); }, .8f);
        addButton(menu, "Remove deco", {255, 115}, [this] { notify(removeDeco(m_editor)); });
        addButton(menu, "Objects", {110, 65}, [this] { ObjectsPopup::create(m_editor)->show(); });
        addButton(menu, "AI chat", {250, 65}, [this] { ChatPopup::create(m_editor)->show(); });
        return true;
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
        currentStyle() = list[m_index];
        saveStyle();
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

void openChat(LevelEditorLayer* editor) {
    ChatPopup::create(editor)->show();
}

}  // namespace deco
