#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include "engine.hpp"

using namespace geode::prelude;

class $modify(SmartDecoUI, EditorUI) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorUI::init(editor)) return false;
        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        menu->setID("smart-deco-menu"_spr);
        auto size = CCDirector::get()->getWinSize();
        auto add = [&](char const* text, float y, auto callback) {
            auto sprite = ButtonSprite::create(text);
            sprite->setScale(.45f);
            auto button = CCMenuItemExt::createSpriteExtra(
                sprite, [callback](CCMenuItemSpriteExtra*) { callback(); });
            button->setPosition({size.width - 35, y});
            menu->addChild(button);
        };
        add("Deco", size.height - 105, [editor] { deco::openMenu(editor); });
        add("AI", size.height - 132, [editor] { deco::openChat(editor); });
        this->addChild(menu, 100);
        return true;
    }
};
