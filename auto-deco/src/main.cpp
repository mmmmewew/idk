#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include "engine.hpp"

using namespace geode::prelude;

class $modify(SmartDecoUI, EditorUI) {
    struct Fields {
        CCMenu* menu = nullptr;
    };

    bool init(LevelEditorLayer* editor) {
        if (!EditorUI::init(editor)) return false;
        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        menu->setID("smart-deco-menu"_spr);

        auto sprite = ButtonSprite::create("Deco");
        sprite->setScale(.5f);
        auto button = CCMenuItemExt::createSpriteExtra(
            sprite, [editor](CCMenuItemSpriteExtra*) { deco::openMenu(editor); });
        auto size = CCDirector::get()->getWinSize();
        button->setPosition({
            size.width * Mod::get()->getSettingValue<int64_t>("button-x") / 100.f,
            size.height * Mod::get()->getSettingValue<int64_t>("button-y") / 100.f});
        menu->addChild(button);

        this->addChild(menu, 100);
        m_fields->menu = menu;
        return true;
    }

    // Hide the button whenever the editor hides its own UI.
    void setDecoVisible(bool visible) {
        if (m_fields->menu) m_fields->menu->setVisible(visible);
    }
    void showUI(bool show) {
        EditorUI::showUI(show);
        this->setDecoVisible(show);
    }
    void onPlaytest(CCObject* sender) {
        EditorUI::onPlaytest(sender);
        this->setDecoVisible(false);
    }
    void onStopPlaytest(CCObject* sender) {
        EditorUI::onStopPlaytest(sender);
        this->setDecoVisible(true);
    }
};
