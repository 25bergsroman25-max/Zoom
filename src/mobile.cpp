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

// Creates the Android zoom layer
AndroidZoomLayer* AndroidZoomLayer::create(CCNode* sceneLayer) {
    if (!sceneLayer) {
        geode::log::error("Zoooom: sceneLayer is null!");
        return nullptr;
    }

    if (instance) {
        geode::log::info("Zoooom: closing existing zoom layer.");
        closeActive(false, false);
    }

    auto layer = new AndroidZoomLayer();

    if (layer && layer->init(sceneLayer)) {
        layer->autorelease();
        instance = layer;
        return layer;
    }

    delete layer;
    geode::log::error("Zoooom: failed to initialize AndroidZoomLayer!");

    return nullptr;
}

void AndroidZoomLayer::closeActive(
    bool resetView,
    bool restorePauseLayer
) {
    if (instance) {
        instance->close(resetView, restorePauseLayer);
    }
}

// Initializes the zoom layer
bool AndroidZoomLayer::init(CCNode* sceneLayer) {
    if (!CCLayer::init()) {
        return false;
    }

    if (!sceneLayer) {
        geode::log::error("Zoooom: sceneLayer is null!");
        return false;
    }

    if (sceneLayer->getChildByID("AndroidZoomLayer"_spr)) {
        geode::log::error("Zoooom: AndroidZoomLayer already exists!");
        return false;
    }

    auto playLayer = sceneLayer->getChildByID("PlayLayer");
    if (!playLayer) {
        geode::log::error("Zoooom: PlayLayer not found!");
        return false;
    }

    auto pauseLayer = sceneLayer->getChildByID("PauseLayer");
    if (!pauseLayer) {
        geode::log::error("Zoooom: PauseLayer not found!");
        return false;
    }

    auto director = CCDirector::sharedDirector();
    if (!director) {
        geode::log::error("Zoooom: CCDirector is null!");
        return false;
    }

    auto dispatcher = director->getTouchDispatcher();
    if (!dispatcher) {
        geode::log::error("Zoooom: Touch dispatcher is null!");
        return false;
    }

    // Create back menu
    m_backMenu = CCMenu::create();

    if (!m_backMenu) {
        geode::log::error("Zoooom: Failed to create back menu!");
        return false;
    }

    m_backMenu->ignoreAnchorPointForPosition(false);
    m_backMenu->setContentSize(ccp(0, 0));
    m_backMenu->setPositionX(0);
    m_backMenu->setPositionY(director->getWinSize().height);
    m_backMenu->setID("back-menu");

    // Create back button sprite
    auto backSpr = CCSprite::createWithSpriteFrameName(
        "GJ_arrow_03_001.png"
    );

    if (!backSpr) {
        geode::log::error("Zoooom: Failed to create back sprite!");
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
        geode::log::error("Zoooom: Failed to create back button!");
        m_backMenu = nullptr;
        return false;
    }

    backBtn->setPosition(ccp(24, -23));
    backBtn->setSizeMult(1.15f);

    m_backMenu->addChild(backBtn);
    this->addChild(m_backMenu);

    this->setID("AndroidZoomLayer"_spr);
    this->setZOrder(11);

    // Add layer to scene
    sceneLayer->addChild(this);

    // Hide original pause menu
    pauseLayer->setVisible(false);

    // Enable touch handling
    this->setTouchPriority(-250);
    this->setTouchEnabled(true);

    m_backMenu->setTouchPriority(dispatcher->getTargetPrio());

    dispatcher->registerForcePrio(m_backMenu, 2, true);

    geode::log::info("Zoooom: AndroidZoomLayer initialized!");

    return true;
}

// Returns scene layer
CCNode* AndroidZoomLayer::getSceneLayer() {
    return this->getParent();
}

// Returns PlayLayer
CCNode* AndroidZoomLayer::getPlayLayer() {
    auto sceneLayer = this->getSceneLayer();

    if (sceneLayer) {
        return sceneLayer->getChildByID("PlayLayer");
    }

    return nullptr;
}

// Returns PauseLayer
CCNode* AndroidZoomLayer::getPauseLayer() {
    auto sceneLayer = this->getSceneLayer();

    if (sceneLayer) {
        return sceneLayer->getChildByID("PauseLayer");
    }

    return nullptr;
}

// Registers touch dispatcher
void AndroidZoomLayer::registerWithTouchDispatcher() {
    auto director = CCDirector::sharedDirector();

    if (!director) {
        return;
    }

    auto dispatcher = director->getTouchDispatcher();

    if (!dispatcher) {
        return;
    }

    dispatcher->addTargetedDelegate(
        this,
        this->getTouchPriority(),
        true
    );
}

// Cleans up layer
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

    if (AndroidZoomLayer::instance == this) {
        AndroidZoomLayer::instance = nullptr;
    }

    CCLayer::onExit();
}

// Closes zoom layer
void AndroidZoomLayer::close(
    bool resetView,
    bool restorePauseLayer
) {
    if (resetView) {
        if (auto playLayer = this->getPlayLayer()) {
            playLayer->setScale(1.0f);
            playLayer->setPosition(ccp(0, 0));
        }
    }

    if (restorePauseLayer) {
        if (auto pauseLayer = this->getPauseLayer()) {
            pauseLayer->setVisible(true);
        }
    }

    if (this->getParent()) {
        this->removeFromParentAndCleanup(true);
    }
}

// Back button
void AndroidZoomLayer::onBackButton(CCObject* sender) {
    this->close(true, true);
}

// Touch began
bool AndroidZoomLayer::ccTouchBegan(
    CCTouch* pTouch,
    CCEvent* pEvent
) {
    if (!pTouch) {
        return false;
    }

    m_touches.push_back(pTouch);

    if (m_touches.size() > 1 && !m_isZooming) {
        m_isZooming = true;

        m_ZoomAnchor = getAnchorPoint(
            m_touches[0],
            m_touches[1]
        );
    }

    return true;
}

// Touch moved
void AndroidZoomLayer::ccTouchMoved(
    CCTouch* pTouch,
    CCEvent* pEvent
) {
    auto playLayer = this->getPlayLayer();

    if (!playLayer) {
        this->close(false, false);
        return;
    }

    if (m_touches.empty()) {
        return;
    }

    if (m_touches.size() == 1) {
        CCTouch* touch = m_touches[0];

        CCPoint delta = touch->getDelta();
        CCPoint pos = playLayer->getPosition();

        playLayer->setPosition(
            pos.x + delta.x,
            pos.y + delta.y
        );

        clampPlayLayerPos(playLayer);
    }
    else {
        if (!m_isZooming) {
            return;
        }

        CCTouch* movingTouch = m_touches[0];
        CCTouch* anchoredTouch = m_touches[1];

        if (pTouch != movingTouch && pTouch != anchoredTouch) {
            return;
        }

        if (pTouch == anchoredTouch) {
            movingTouch = m_touches[1];
            anchoredTouch = m_touches[0];
        }

        CCPoint newAnchor = getAnchorPoint(
            movingTouch,
            anchoredTouch
        );

        CCPoint deltaAnchor = ccpSub(
            newAnchor,
            m_ZoomAnchor
        );

        m_ZoomAnchor = newAnchor;

        CCPoint pos = playLayer->getPosition();

        playLayer->setPosition(
            pos.x + deltaAnchor.x,
            pos.y + deltaAnchor.y
        );

        CCPoint delta = movingTouch->getDelta();

        CCPoint touchDisplacement = ccpSub(
            movingTouch->getLocation(),
            anchoredTouch->getLocation()
        );

        float scaleDelta =
            touchDisplacement.normalize().dot(delta) / 100.0f;

        zoomPlayLayer(
            playLayer,
            scaleDelta,
            m_ZoomAnchor
        );

        clampPlayLayerPos(playLayer);
    }
}

// Touch ended
void AndroidZoomLayer::ccTouchEnded(
    CCTouch* pTouch,
    CCEvent* pEvent
) {
    removeTouchEvent(pTouch, pEvent);
}

// Touch cancelled
void AndroidZoomLayer::ccTouchCancelled(
    CCTouch* pTouch,
    CCEvent* pEvent
) {
    removeTouchEvent(pTouch, pEvent);
}

// Removes touch event
void AndroidZoomLayer::removeTouchEvent(
    CCTouch* pTouch,
    CCEvent* pEvent
) {
    m_touches.erase(
        std::remove(
            m_touches.begin(),
            m_touches.end(),
            pTouch
        ),
        m_touches.end()
    );

    if (m_touches.size() < 2) {
        m_isZooming = false;
        m_ZoomAnchor = ccp(0, 0);
    }
}

// Calculates zoom anchor
CCPoint AndroidZoomLayer::getAnchorPoint(
    CCTouch* movingTouch,
    CCTouch* anchoredTouch
) {
    if (!movingTouch || !anchoredTouch) {
        return ccp(0, 0);
    }

    auto movingTouchPos = movingTouch->getLocation();
    auto anchoredTouchPos = anchoredTouch->getLocation();

    return ccp(
        (movingTouchPos.x + anchoredTouchPos.x) / 2,
        (movingTouchPos.y + anchoredTouchPos.y) / 2
    );
}

// Android pause menu hook
class $modify(AndroidZoomPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto rightButtonMenu = this->getChildByID(
            "right-button-menu"
        );

        if (!rightButtonMenu) {
            geode::log::error(
                "Zoooom: right-button-menu not found!"
            );
            return;
        }

        // Avoid creating duplicate buttons
        if (rightButtonMenu->getChildByID("zoom-button"_spr)) {
            geode::log::info(
                "Zoooom: zoom button already exists!"
            );
            return;
        }

        auto zoomButtonSprite = CircleButtonSprite::createWithSprite(
            "zoom_button.png"_spr,
            1.0f,
            CircleBaseColor::Green,
            CircleBaseSize::MediumAlt
        );

        if (!zoomButtonSprite) {
            geode::log::error(
                "Zoooom: failed to create zoom button sprite!"
            );
            return;
        }

        if (auto topNode = zoomButtonSprite->getTopNode()) {
            topNode->setScale(1.0f);
        }

        zoomButtonSprite->setScale(0.6f);

        auto zoomButton = CCMenuItemSpriteExtra::create(
            zoomButtonSprite,
            this,
            menu_selector(AndroidZoomPauseLayer::onZoomButton)
        );

        if (!zoomButton) {
            geode::log::error(
                "Zoooom: failed to create zoom button!"
            );
            return;
        }

        zoomButton->setID("zoom-button"_spr);

        // Add button to menu
        rightButtonMenu->addChild(zoomButton);

        // Update layout
        rightButtonMenu->updateLayout();

        // Log button position and menu size
        auto pos = zoomButton->getPosition();
        auto menuSize = rightButtonMenu->getContentSize();

        geode::log::info(
            "Zoooom: button position: {}, {}; menu size: {}, {}",
            pos.x, pos.y, menuSize.width, menuSize.height
        );

        // Make sure button is visible
        zoomButton->setVisible(true);
        zoomButton->setOpacity(255);

        geode::log::info(
            "Zoooom: zoom button added to pause menu!"
        );
    }

    void onZoomButton(CCObject* sender) {
        auto sceneLayer = this->getParent();

        if (!sceneLayer) {
            geode::log::error(
                "Zoooom: PauseLayer parent is null!"
            );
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
