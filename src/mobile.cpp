#ifdef GEODE_IS_MOBILE

#include "utils.hpp"
#include "mobile.hpp"
#include "settings.hpp"

#include <algorithm>

#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

AndroidZoomLayer* AndroidZoomLayer::instance = nullptr;

AndroidZoomLayer* AndroidZoomLayer::create(CCNode* sceneLayer) {
    if (!sceneLayer) {
        log::error("Zoooom: sceneLayer is null!");
        return nullptr;
    }

    if (instance) {
        closeActive(false, false);
    }

    auto layer = new AndroidZoomLayer();

    if (layer && layer->init(sceneLayer)) {
        layer->autorelease();
        instance = layer;
        return layer;
    }

    delete layer;
    log::error("Zoooom: failed to initialize AndroidZoomLayer!");
    return nullptr;
}

void AndroidZoomLayer::closeActive(bool resetView, bool restorePauseLayer) {
    if (instance) {
        instance->close(resetView, restorePauseLayer);
    }
}

bool AndroidZoomLayer::init(CCNode* sceneLayer) {
    if (!CCLayer::init() || !sceneLayer) {
        return false;
    }

    auto playLayer = sceneLayer->getChildByID("PlayLayer");
    auto pauseLayer = sceneLayer->getChildByID("PauseLayer");

    if (!playLayer || !pauseLayer) {
        log::error("Zoooom: PlayLayer or PauseLayer not found!");
        return false;
    }

    auto director = CCDirector::sharedDirector();
    if (!director) return false;

    auto dispatcher = director->getTouchDispatcher();
    if (!dispatcher) return false;

    m_backMenu = CCMenu::create();
    if (!m_backMenu) return false;

    m_backMenu->ignoreAnchorPointForPosition(false);
    m_backMenu->setContentSize(ccp(0, 0));
    m_backMenu->setPosition(ccp(0, director->getWinSize().height));
    m_backMenu->setID("back-menu");

    auto backSpr = CCSprite::createWithSpriteFrameName(
        "GJ_arrow_03_001.png"
    );

    if (!backSpr) {
        m_backMenu = nullptr;
        return false;
    }

    backSpr->setOpacity(100);

    auto backBtn = CCMenuItemSpriteExtra::create(
        backSpr,
        this,
        menu_selector(AndroidZoomLayer::onBackButton)
    );

    if (!backBtn) {
        m_backMenu = nullptr;
        return false;
    }

    backBtn->setPosition(ccp(24, -23));
    backBtn->setSizeMult(1.15f);

    m_backMenu->addChild(backBtn);
    this->addChild(m_backMenu);

    this->setID("AndroidZoomLayer"_spr);
    this->setZOrder(1000);

    sceneLayer->addChild(this);

    pauseLayer->setVisible(false);

    this->setTouchPriority(-250);
    this->setTouchEnabled(true);

    m_backMenu->setTouchPriority(dispatcher->getTargetPrio());
    dispatcher->registerForcePrio(m_backMenu, 2, true);

    log::info("Zoooom: AndroidZoomLayer initialized!");
    return true;
}

CCNode* AndroidZoomLayer::getSceneLayer() {
    return this->getParent();
}

CCNode* AndroidZoomLayer::getPlayLayer() {
    auto sceneLayer = getSceneLayer();
    return sceneLayer ? sceneLayer->getChildByID("PlayLayer") : nullptr;
}

CCNode* AndroidZoomLayer::getPauseLayer() {
    auto sceneLayer = getSceneLayer();
    return sceneLayer ? sceneLayer->getChildByID("PauseLayer") : nullptr;
}

void AndroidZoomLayer::registerWithTouchDispatcher() {
    auto director = CCDirector::sharedDirector();
    if (!director) return;

    auto dispatcher = director->getTouchDispatcher();
    if (!dispatcher) return;

    dispatcher->addTargetedDelegate(this, getTouchPriority(), true);
}

void AndroidZoomLayer::onExit() {
    if (m_backMenu) {
        if (auto dispatcher = CCTouchDispatcher::get()) {
            dispatcher->unregisterForcePrio(m_backMenu);
        }
        m_backMenu = nullptr;
    }

    m_touches.clear();
    m_isZooming = false;
    m_ZoomAnchor = ccp(0, 0);

    if (instance == this) {
        instance = nullptr;
    }

    CCLayer::onExit();
}

void AndroidZoomLayer::close(bool resetView, bool restorePauseLayer) {
    if (resetView) {
        if (auto playLayer = getPlayLayer()) {
            playLayer->setScale(1.0f);
            playLayer->setPosition(ccp(0, 0));
        }
    }

    if (restorePauseLayer) {
        if (auto pauseLayer = getPauseLayer()) {
            pauseLayer->setVisible(true);
        }
    }

    if (getParent()) {
        removeFromParentAndCleanup(true);
    }
}

void AndroidZoomLayer::onBackButton(CCObject* sender) {
    close(true, true);
}

bool AndroidZoomLayer::ccTouchBegan(CCTouch* touch, CCEvent* event) {
    if (!touch) return false;

    m_touches.push_back(touch);

    if (m_touches.size() > 1 && !m_isZooming) {
        m_isZooming = true;
        m_ZoomAnchor = getAnchorPoint(m_touches[0], m_touches[1]);
    }

    return true;
}

void AndroidZoomLayer::ccTouchMoved(CCTouch* touch, CCEvent* event) {
    auto playLayer = getPlayLayer();

    if (!playLayer) {
        close(false, false);
        return;
    }

    if (m_touches.empty()) return;

    if (m_touches.size() == 1) {
        auto delta = m_touches[0]->getDelta();
        auto pos = playLayer->getPosition();

        playLayer->setPosition(pos.x + delta.x, pos.y + delta.y);
        clampPlayLayerPos(playLayer);
    }
    else {
        if (!m_isZooming) return;

        CCTouch* movingTouch = m_touches[0];
        CCTouch* anchoredTouch = m_touches[1];

        if (touch != movingTouch && touch != anchoredTouch) return;

        if (touch == anchoredTouch) {
            movingTouch = m_touches[1];
            anchoredTouch = m_touches[0];
        }

        auto newAnchor = getAnchorPoint(movingTouch, anchoredTouch);
        auto deltaAnchor = ccpSub(newAnchor, m_ZoomAnchor);

        m_ZoomAnchor = newAnchor;

        auto pos = playLayer->getPosition();
        playLayer->setPosition(
            pos.x + deltaAnchor.x,
            pos.y + deltaAnchor.y
        );

        auto delta = movingTouch->getDelta();
        auto displacement = ccpSub(
            movingTouch->getLocation(),
            anchoredTouch->getLocation()
        );

        float scaleDelta =
            displacement.normalize().dot(delta) / 100.0f;

        zoomPlayLayer(playLayer, scaleDelta, m_ZoomAnchor);
        clampPlayLayerPos(playLayer);
    }
}

void AndroidZoomLayer::ccTouchEnded(CCTouch* touch, CCEvent* event) {
    removeTouchEvent(touch, event);
}

void AndroidZoomLayer::ccTouchCancelled(CCTouch* touch, CCEvent* event) {
    removeTouchEvent(touch, event);
}

void AndroidZoomLayer::removeTouchEvent(CCTouch* touch, CCEvent* event) {
    m_touches.erase(
        std::remove(m_touches.begin(), m_touches.end(), touch),
        m_touches.end()
    );

    if (m_touches.size() < 2) {
        m_isZooming = false;
        m_ZoomAnchor = ccp(0, 0);
    }
}

CCPoint AndroidZoomLayer::getAnchorPoint(
    CCTouch* movingTouch,
    CCTouch* anchoredTouch
) {
    if (!movingTouch || !anchoredTouch) return ccp(0, 0);

    auto a = movingTouch->getLocation();
    auto b = anchoredTouch->getLocation();

    return ccp((a.x + b.x) / 2, (a.y + b.y) / 2);
}

// PauseLayer hook
class $modify(AndroidZoomPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        log::info("Zoooom: customSetup called!");

        auto director = CCDirector::sharedDirector();

        if (!director) {
            log::error("Zoooom: director is null!");
            return;
        }

        auto winSize = director->getWinSize();

        auto sprite = CircleButtonSprite::createWithSprite(
            "zoom_button.png"_spr,
            1.0f,
            CircleBaseColor::Green,
            CircleBaseSize::MediumAlt
        );

        if (!sprite) {
            log::error("Zoooom: sprite creation failed!");
            return;
        }

        auto button = CCMenuItemSpriteExtra::create(
            sprite,
            this,
            menu_selector(AndroidZoomPauseLayer::onZoomButton)
        );

        if (!button) {
            log::error("Zoooom: button creation failed!");
            return;
        }

        // Уменьшаем готовую кнопку
        button->setScale(0.60f);

        button->setID("zoom-button"_spr);
        button->setVisible(true);
        button->setOpacity(255);
        button->setPosition(ccp(0, 0));

        auto menu = CCMenu::create();

        if (!menu) {
            log::error("Zoooom: menu creation failed!");
            return;
        }

        menu->setID("zoom-button-menu"_spr);

        // Сдвигаем кнопку левее и ниже
        menu->setPosition(
            ccp(
                winSize.width - 45.f,
                winSize.height / 2.f - 80.f
            )
        );

        menu->addChild(button);
        this->addChild(menu, 999);

        log::info(
            "Zoooom: zoom button added at {}, {}",
            winSize.width - 45.f,
            winSize.height / 2.f - 80.f
        );
    }

    void onZoomButton(CCObject* sender) {
        auto sceneLayer = this->getParent();

        if (!sceneLayer) {
            log::error("Zoooom: sceneLayer is null!");
            return;
        }

        AndroidZoomLayer::create(sceneLayer);
    }
};

// PlayLayer hook
class $modify(AndroidZoomPlayLayer, PlayLayer) {
    void levelComplete() {
        AndroidZoomLayer::closeActive(false, false);
        PlayLayer::levelComplete();
    }

    void onQuit() {
        AndroidZoomLayer::closeActive(false, false);
        PlayLayer::onQuit();
    }

    void onExit() {
        AndroidZoomLayer::closeActive(false, false);
        PlayLayer::onExit();
    }
};

#endif // GEODE_IS_MOBILE
