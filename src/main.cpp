#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

#include "popups.hpp"

using namespace geode::prelude;

// Coloca o botao "Deco IA" no topo do editor de niveis.
class $modify(AutoDecoEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto menu = CCMenu::create();
        menu->setID("deco-ia-menu"_spr);
        menu->setPosition(ccp(winSize.width / 2.f, winSize.height - 24.f));

        auto spr = ButtonSprite::create("Deco IA");
        spr->setScale(0.6f);
        auto btn = CCMenuItemExt::createSpriteExtra(spr, [this](CCMenuItemSpriteExtra*) {
            deco::openFromEditor(this);
        });
        btn->setID("deco-ia-button"_spr);
        menu->addChild(btn);

        this->addChild(menu, 100);
        return true;
    }
};
