#include "Geode/cocos/CCDirector.h"
#include <Geode/platform/cplatform.h>
#include "Renderer.hpp"
#include <decomp/PlayLayer.hpp>
#include <decomp/GJBaseGameLayer.hpp>
#include "../cl.hpp"
#include "OverdrawView.hpp"
#include "../HotKey.hpp"

using namespace geode::prelude;

static bool newPlayLayer = false;

// static CCLabelBMFont* fpsLabel = nullptr;
// static float fpsUpdateTimer = 0.0f;

#include <Geode/modify/PlayLayer.hpp>
class $modify(MyPlayLayer, PlayLayer) {
    void setupHasCompleted() {
        newPlayLayer = true;
        PlayLayer::setupHasCompleted();
        newPlayLayer = false;
    }

    bool init(GJGameLevel *level, bool dontCreateObjects) {
        bool ret = PlayLayer::init(level, dontCreateObjects);
        if (ret) {
            auto view = OverdrawView::create();
            if (view) {
                m_objectLayer->addChild(view->getPreDrawNode(), -10000);
                m_objectLayer->addChild(view, 10000);
                addChild(view->getText(), 10000);
            }

/*
            float x = 5;//;

            fpsUpdateTimer = 0.0f;
            fpsLabel = CCLabelBMFont::create("4645 FPS", "bigFont.fnt");
            fpsLabel->setAnchorPoint({0, 1});
            fpsLabel->setPosition({x + CCDirector::get()->getWinSize().width / 2, CCDirector::get()->getWinSize().height});
            fpsLabel->setScale(1.5);
            addChild(fpsLabel);
            
            auto label = CCLabelBMFont::create("Vanilla", "bigFont.fnt");
            label->setAnchorPoint({0, 0});
            label->setPosition({x, 3});
            label->setScale(1.2);
            addChild(label);
            
            label = CCLabelBMFont::create("Bismuth mod", "bigFont.fnt");
            label->setAnchorPoint({0, 0});
            label->setPosition({x + CCDirector::get()->getWinSize().width / 2, 3});
            label->setScale(1.2);
            addChild(label);

            auto box = CCLayerColor::create();
            box->ignoreAnchorPointForPosition(false);
            box->setAnchorPoint({1, 0});
            box->setPosition({CCDirector::get()->getWinSize().width, 0});
            box->setColor({0, 0, 0});
            addChild(box);
*/
        }
        return ret;
    }

    // This gets called from inside PlayLayer::setupHasCompleted()
    void resetLevel() {
        if (newPlayLayer) {
            auto batchLayer = this->m_objectLayer;
            if (!batchLayer) {
                log::error("failed to attach renderer: batch layer not found");
                return;
            }

            auto renderer = Renderer::create(this, m_objects);
            if (renderer)
                batchLayer->addChild(renderer, -100000);
        }

        auto renderer = Renderer::get();
        if (renderer)
            renderer->reset();

        PlayLayer::resetLevel();
    }

    void updateVisibility(float dt) {
        auto renderer = Renderer::get();
        if (renderer && renderer->useOptimizations()) {
            ((decomp_PlayLayer*)this)->optimized_updateVisibility(dt);
            return;
        }

        PlayLayer::updateVisibility(dt);

        if (renderer)
            Renderer::get()->audioScale = m_player1->m_audioScale;
    }

    CheckpointObject* createCheckpoint() {
        CheckpointObject* ret = PlayLayer::createCheckpoint();

        auto renderer = Renderer::get();
        if (renderer)
            renderer->getGroupManager().storeCheckpoint(ret);
        
        return ret;
    }

    void loadFromCheckpoint(CheckpointObject* object) {
        PlayLayer::loadFromCheckpoint(object);

        auto renderer = Renderer::get();
        if (renderer)
            renderer->getGroupManager().restoreCheckpoint(object);
    }

    void checkForEnd() {
        auto renderer = Renderer::get();
        if (renderer && renderer->useOptimizations() && m_endPortal)
            m_endPortal->updateEndPos(false);

        PlayLayer::checkForEnd();
    }
};

#include <Geode/modify/CheckpointObject.hpp>
class $modify(MyCheckpointObject, CheckpointObject) {
    struct Fields {
        CheckpointObject* checkpoint;
        ~Fields() {
            auto renderer = Renderer::get();
            if (renderer)
                renderer->getGroupManager().removeCheckpoint(checkpoint);
        }
    };

    bool init() {
        if (!CheckpointObject::init()) return false;
        m_fields.self()->checkpoint = this;
        return true;
    }
};

static void removeDecoObjects(CCArray* array) {
    for (u32 i = 0; i < array->count();) {
        auto object = (GameObject*)array->objectAtIndex(i);
        if (object->m_objectType == GameObjectType::Decoration)
            array->removeObjectAtIndex(i);
        else
            i++;
    }
}

#include <Geode/modify/GJBaseGameLayer.hpp>
class $modify(RendererGJBaseGameLayer, GJBaseGameLayer) {
    void update(float dt) {
/*
        auto director = CCDirector::get();
        int fps = lroundf(director->m_uFrames / director->m_fFpsAccumDt);

        fpsUpdateTimer += director->getDeltaTime();

        while (fpsUpdateTimer >= 0.1f) {
            fpsUpdateTimer -= 0.1f;
            if (fpsLabel && fps != 0)
                fpsLabel->setString(fmt::format("{} FPS", fps).c_str());
        }

        if (director->m_pFPSNode)
            director->m_pFPSNode->setVisible(false);
*/

        GJBaseGameLayer::update(dt);

        auto renderer = Renderer::get();
        if (renderer)
            renderer->update(dt);
    }

    void processMoveActions() {
        auto renderer = Renderer::get();
        if (renderer == nullptr) {
            GJBaseGameLayer::processMoveActions();
            return;
        }

        i32 objectsMoved = 0;

        m_effectManager->processMoveCalculations();
        for (auto node : m_effectManager->m_unkVector6c0) {
            if (node->m_unk0d0)
                continue;

            int groupId = node->getTag();

            renderer->getGroupManager().moveGroup(groupId, node->m_unk038, node->m_unk040);

            if (renderer->useOptimizations()) {
                auto objects = renderer->getGroupManager().getVanillaRotateGroup(groupId);
                objectsMoved += objects.size();

                float moveX = node->m_unk038;
                float moveY = node->m_unk040;

                for (auto object : objects) {
                    if (!object->m_isDecoration2 && object->m_unk4C4 != m_gameState.m_commandIndex) {
                        object->m_unk4C4 = m_gameState.m_commandIndex;

                        object->m_lastPosition.x = object->m_positionX;
                        object->m_lastPosition.y = object->m_positionY;
                        object->dirtifyObjectRect();
                    }

                    if (moveX != 0.0 && !object->m_tempOffsetXRelated)
                        object->m_positionX += moveX;
                    if (moveY != 0.0)
                        object->m_positionY += moveY;
                        
                    object->dirtifyObjectPos();
                    updateObjectSection(object);
                }
            } else {
                CCArray* objects = getStaticGroup(groupId);
                if (objects) {
                    moveObjects(objects, node->m_unk038, node->m_unk040, 0);
                    objectsMoved += objects->count();
                }

                objects = getOptimizedGroup(groupId);
                if (objects) {
                    moveObjects(objects, node->m_unk090, node->m_unk098, 0);
                    objectsMoved += objects->count();
                }
            }
        }

        renderer->setDebugTextEntry("Physics objects moved", std::to_string(objectsMoved));
    }

    void siphon_processRotationActions() {
        auto renderer = Renderer::get();
        if (renderer == nullptr) {
            GJBaseGameLayer::processRotationActions();
            return;
        }

        i32 objectsRotated = 0;

        auto eman = m_effectManager;
        for (auto cmdObj : eman->m_unkVector5b0) {
            if (cmdObj->m_someInterpValue1RelatedFalse)
                continue;

            i32 targetId = cmdObj->m_targetGroupID;
            i32 centerId = cmdObj->m_centerGroupID;

            auto centerObject = tryGetMainObject(centerId);
            auto staticGroup = getStaticGroup(targetId);

            auto group = getGroup(targetId);
            if (group)
                objectsRotated += group->count();

            float rotation;
            if (staticGroup->count() != 0)
                rotation = cmdObj->m_someInterpValue1RelatedOne - cmdObj->m_someInterpValue1RelatedZero;
            else
                rotation = cmdObj->m_someInterpValue2RelatedOne - cmdObj->m_someInterpValue2RelatedZero;

            if (rotation == 0.0 && !cmdObj->m_finishRelated)
                continue;

            if (centerObject == nullptr)
                renderer->getGroupManager().rotateGroup(targetId, rotation, cmdObj->m_lockObjectRotation);
            else {
                auto pos = centerObject->getUnmodifiedPosition();
                renderer->getGroupManager().rotateGroup(targetId, rotation, cmdObj->m_lockObjectRotation, ccPointToGLM(pos));

                auto it = m_effectManager->m_unkMap618.find(targetId);
                CCPoint extraMove = {0, 0};

                if (it != m_effectManager->m_unkMap618.end()) {
                    if (staticGroup->count() != 0)
                        extraMove = ccp(it->second->m_unk090, it->second->m_unk098);
                    else
                        extraMove = ccp(it->second->m_unk038, it->second->m_unk040);
                }

                if (extraMove != ccp(0, 0))
                    renderer->getGroupManager().moveGroup(targetId, extraMove.x, extraMove.y);
            }
        }

        renderer->setDebugTextEntry("Physics objects rotated", std::to_string(objectsRotated));

        ((decomp_GJBaseGameLayer*)this)->processRotationActions();
    }

    void processRotationActions() {
        auto renderer = Renderer::get();
        if (renderer == nullptr) {
            GJBaseGameLayer::processRotationActions();
            return;
        }

        if (renderer->useOptimizations())
            ((decomp_GJBaseGameLayer*)this)->optimized_processRotationActions();
        else
            siphon_processRotationActions();
    }

    void siphon_processFollowActions() {
        auto renderer = Renderer::get();

        for (auto node : m_effectManager->m_unkVector6d8) {
            i32 targetGroupId = node->getTag();
            i32 followGroupId = node->m_unk074;

            auto mainObject = tryGetMainObject(followGroupId);
            if (mainObject == nullptr)
                continue;

            double moveX = 0.0, moveY = 0.0;
            if (mainObject->m_unk4C4 == m_gameState.m_commandIndex) {
                moveX = (mainObject->m_positionX - mainObject->m_lastPosition.x) * node->m_unk080; // followXMod
                moveY = (mainObject->m_positionY - mainObject->m_lastPosition.y) * node->m_unk088; // followYMod
            }

            renderer->getGroupManager().moveGroup(targetGroupId, moveX, moveY);
        }

        GJBaseGameLayer::processFollowActions();
    }

    void processFollowActions() {
        auto renderer = Renderer::get();
        if (!renderer) {
            GJBaseGameLayer::processFollowActions();
            return;
        }

        if (renderer->useOptimizations())
            ((decomp_GJBaseGameLayer*)this)->optimized_processFollowActions();
        else
            siphon_processFollowActions();
    }

    void toggleGroup(int id, bool activate) {
        GJBaseGameLayer::toggleGroup(id, activate);
        auto renderer = Renderer::get();
        if (renderer)
            renderer->getGroupManager().toggleGroup(id, activate);
    }
};

#include <Geode/modify/CCDisplayLinkDirector.hpp>
class $modify(RendererCCDisplayLinkDirector, CCDisplayLinkDirector) {
    void mainLoop() {
        auto ren = Renderer::get();
        if (!ren) {
            CCDisplayLinkDirector::mainLoop();
            return;
        }

        CCDisplayLinkDirector::mainLoop();
    }
};

class OnMenuLoad;

OnMenuLoad* menuLoad = nullptr;
static bool hasAlreadyDoneMenuLoad = false;

class OnMenuLoad : public CCNode {
public:
    void showLoadAlerts() {
        if (!isOpenGLAtLeastVersion(4, 3)) {
            std::string version = (const char*)glGetString(GL_VERSION);
            std::transform(version.begin(), version.end(), version.begin(), [](char ch) { return std::tolower(ch); });

            if (version.find("reviangle") != std::string::npos) {
                FLAlertLayer::create(
                    "Bismuth error!",
                    "You are using ReviANGLE which does not supply the required OpenGL version 4.3\n"
                    "Disable ReviANGLE and try again.",
                    "Ok"
                )->show();
                return;
            }

            FLAlertLayer::create(
                "Bismuth error!",
#ifdef GEODE_IS_ANDROID
                "Your GPU does not support the required OpenGL ES 3.1!\n"
#else
                "Your GPU does not support the required OpenGL 4.3!\n"
#endif
                "Make sure your GPU drivers are updated.",
                "Ok"
            )->show();
            return;
        }

        if (getGPUCoreCount() == -1) {
            FLAlertLayer::create(
                "No core count!",
                "Bismuth could not find the core count of your GPU!\n"
                "This is likely due to your GPU being AMD which is a hassle to get the core count of.\n"
                "Make sure you search up your *GPU* core count, go to Bismuth settings, and set it there.\n",
                "Ok"
            )->show();
        }

        if (isIntelGPU()) {
            FLAlertLayer::create(
                "Bismuth warning!",
                "Bismuth is unstable and likely very slow on Intel integrated GPUs!\n",
                "Ok"
            )->show();
        }
    }

    void onLoad() {
        showLoadAlerts();
        
        this->release();
        menuLoad = nullptr;
    }
};

#include <Geode/modify/LoadingLayer.hpp>
class $modify(MyLoadingLayer, LoadingLayer) {
    void loadAssets() {
        LoadingLayer::loadAssets();
        if (m_loadStep == 14 && !m_fromRefresh && !hasAlreadyDoneMenuLoad) {
            hasAlreadyDoneMenuLoad = true;
            menuLoad = new OnMenuLoad;
            menuLoad->retain();
            CCDirector::get()->getActionManager()->addAction(
                CCSequence::create(
                    CCDelayTime::create(0.1f),
                    CCCallFunc::create(menuLoad, callfunc_selector(OnMenuLoad::onLoad)),
                    NULL
                ),
                menuLoad,
                false
            );
        }
    }
};

#include <Geode/modify/LevelEditorLayer.hpp>
class $modify(MyLevelEditorLayer, LevelEditorLayer) {
    bool init(GJGameLevel* level, bool noUI) {
        bool ret = LevelEditorLayer::init(level, noUI);
        if (ret) {
            auto view = OverdrawView::create();
            if (view) {
                m_objectLayer->addChild(view->getPreDrawNode(), -10000);
                m_objectLayer->addChild(view, 10000);

                m_editorUI->addChild(view->getText(), 10000);
                view->getText()->setPosition({44, 116});
            }
        }
        return ret;
    }
};#include "Geode/cocos/CCDirector.h"
#include <Geode/platform/cplatform.h>
#include "Renderer.hpp"
#include <decomp/PlayLayer.hpp>
#include <decomp/GJBaseGameLayer.hpp>
#include "../cl.hpp"
#include "OverdrawView.hpp"
#include "../HotKey.hpp"

using namespace geode::prelude;

static bool newPlayLayer = false;

// static CCLabelBMFont* fpsLabel = nullptr;
// static float fpsUpdateTimer = 0.0f;

#include <Geode/modify/PlayLayer.hpp>
class $modify(MyPlayLayer, PlayLayer) {
    void setupHasCompleted() {
        newPlayLayer = true;
        PlayLayer::setupHasCompleted();
        newPlayLayer = false;
    }

    bool init(GJGameLevel *level, bool dontCreateObjects) {
        bool ret = PlayLayer::init(level, dontCreateObjects);
        if (ret) {
            auto view = OverdrawView::create();
            if (view) {
                m_objectLayer->addChild(view->getPreDrawNode(), -10000);
                m_objectLayer->addChild(view, 10000);
                addChild(view->getText(), 10000);
            }

/*
            float x = 5;//;

            fpsUpdateTimer = 0.0f;
            fpsLabel = CCLabelBMFont::create("4645 FPS", "bigFont.fnt");
            fpsLabel->setAnchorPoint({0, 1});
            fpsLabel->setPosition({x + CCDirector::get()->getWinSize().width / 2, CCDirector::get()->getWinSize().height});
            fpsLabel->setScale(1.5);
            addChild(fpsLabel);
            
            auto label = CCLabelBMFont::create("Vanilla", "bigFont.fnt");
            label->setAnchorPoint({0, 0});
            label->setPosition({x, 3});
            label->setScale(1.2);
            addChild(label);
            
            label = CCLabelBMFont::create("Bismuth mod", "bigFont.fnt");
            label->setAnchorPoint({0, 0});
            label->setPosition({x + CCDirector::get()->getWinSize().width / 2, 3});
            label->setScale(1.2);
            addChild(label);

            auto box = CCLayerColor::create();
            box->ignoreAnchorPointForPosition(false);
            box->setAnchorPoint({1, 0});
            box->setPosition({CCDirector::get()->getWinSize().width, 0});
            box->setColor({0, 0, 0});
            addChild(box);
*/
        }
        return ret;
    }

    // This gets called from inside PlayLayer::setupHasCompleted()
    void resetLevel() {
        if (newPlayLayer) {
            auto batchLayer = this->m_objectLayer;
            if (!batchLayer) {
                log::error("failed to attach renderer: batch layer not found");
                return;
            }

            auto renderer = Renderer::create(this, m_objects);
            if (renderer)
                batchLayer->addChild(renderer, -100000);
        }

        auto renderer = Renderer::get();
        if (renderer)
            renderer->reset();

        PlayLayer::resetLevel();
    }

    void updateVisibility(float dt) {
        auto renderer = Renderer::get();
        if (renderer && renderer->useOptimizations()) {
            ((decomp_PlayLayer*)this)->optimized_updateVisibility(dt);
            return;
        }

        PlayLayer::updateVisibility(dt);

        if (renderer)
            Renderer::get()->audioScale = m_player1->m_audioScale;
    }

    CheckpointObject* createCheckpoint() {
        CheckpointObject* ret = PlayLayer::createCheckpoint();

        auto renderer = Renderer::get();
        if (renderer)
            renderer->getGroupManager().storeCheckpoint(ret);
        
        return ret;
    }

    void loadFromCheckpoint(CheckpointObject* object) {
        PlayLayer::loadFromCheckpoint(object);

        auto renderer = Renderer::get();
        if (renderer)
            renderer->getGroupManager().restoreCheckpoint(object);
    }

    void checkForEnd() {
        auto renderer = Renderer::get();
        if (renderer && renderer->useOptimizations() && m_endPortal)
            m_endPortal->updateEndPos(false);

        PlayLayer::checkForEnd();
    }
};

#include <Geode/modify/CheckpointObject.hpp>
class $modify(MyCheckpointObject, CheckpointObject) {
    struct Fields {
        CheckpointObject* checkpoint;
        ~Fields() {
            auto renderer = Renderer::get();
            if (renderer)
                renderer->getGroupManager().removeCheckpoint(checkpoint);
        }
    };

    bool init() {
        if (!CheckpointObject::init()) return false;
        m_fields.self()->checkpoint = this;
        return true;
    }
};

static void removeDecoObjects(CCArray* array) {
    for (u32 i = 0; i < array->count();) {
        auto object = (GameObject*)array->objectAtIndex(i);
        if (object->m_objectType == GameObjectType::Decoration)
            array->removeObjectAtIndex(i);
        else
            i++;
    }
}

#include <Geode/modify/GJBaseGameLayer.hpp>
class $modify(RendererGJBaseGameLayer, GJBaseGameLayer) {
    void update(float dt) {
/*
        auto director = CCDirector::get();
        int fps = lroundf(director->m_uFrames / director->m_fFpsAccumDt);

        fpsUpdateTimer += director->getDeltaTime();

        while (fpsUpdateTimer >= 0.1f) {
            fpsUpdateTimer -= 0.1f;
            if (fpsLabel && fps != 0)
                fpsLabel->setString(fmt::format("{} FPS", fps).c_str());
        }

        if (director->m_pFPSNode)
            director->m_pFPSNode->setVisible(false);
*/

        GJBaseGameLayer::update(dt);

        auto renderer = Renderer::get();
        if (renderer)
            renderer->update(dt);
    }

    void processMoveActions() {
        auto renderer = Renderer::get();
        if (renderer == nullptr) {
            GJBaseGameLayer::processMoveActions();
            return;
        }

        i32 objectsMoved = 0;

        m_effectManager->processMoveCalculations();
        for (auto node : m_effectManager->m_unkVector6c0) {
            if (node->m_unk0d0)
                continue;

            int groupId = node->getTag();

            renderer->getGroupManager().moveGroup(groupId, node->m_unk038, node->m_unk040);

            if (renderer->useOptimizations()) {
                auto objects = renderer->getGroupManager().getVanillaRotateGroup(groupId);
                objectsMoved += objects.size();

                float moveX = node->m_unk038;
                float moveY = node->m_unk040;

                for (auto object : objects) {
                    if (!object->m_isDecoration2 && object->m_unk4C4 != m_gameState.m_commandIndex) {
                        object->m_unk4C4 = m_gameState.m_commandIndex;

                        object->m_lastPosition.x = object->m_positionX;
                        object->m_lastPosition.y = object->m_positionY;
                        object->dirtifyObjectRect();
                    }

                    if (moveX != 0.0 && !object->m_tempOffsetXRelated)
                        object->m_positionX += moveX;
                    if (moveY != 0.0)
                        object->m_positionY += moveY;
                        
                    object->dirtifyObjectPos();
                    updateObjectSection(object);
                }
            } else {
                CCArray* objects = getStaticGroup(groupId);
                if (objects) {
                    moveObjects(objects, node->m_unk038, node->m_unk040, 0);
                    objectsMoved += objects->count();
                }

                objects = getOptimizedGroup(groupId);
                if (objects) {
                    moveObjects(objects, node->m_unk090, node->m_unk098, 0);
                    objectsMoved += objects->count();
                }
            }
        }

        renderer->setDebugTextEntry("Physics objects moved", std::to_string(objectsMoved));
    }

    void siphon_processRotationActions() {
        auto renderer = Renderer::get();
        if (renderer == nullptr) {
            GJBaseGameLayer::processRotationActions();
            return;
        }

        i32 objectsRotated = 0;

        auto eman = m_effectManager;
        for (auto cmdObj : eman->m_unkVector5b0) {
            if (cmdObj->m_someInterpValue1RelatedFalse)
                continue;

            i32 targetId = cmdObj->m_targetGroupID;
            i32 centerId = cmdObj->m_centerGroupID;

            auto centerObject = tryGetMainObject(centerId);
            auto staticGroup = getStaticGroup(targetId);

            auto group = getGroup(targetId);
            if (group)
                objectsRotated += group->count();

            float rotation;
            if (staticGroup->count() != 0)
                rotation = cmdObj->m_someInterpValue1RelatedOne - cmdObj->m_someInterpValue1RelatedZero;
            else
                rotation = cmdObj->m_someInterpValue2RelatedOne - cmdObj->m_someInterpValue2RelatedZero;

            if (rotation == 0.0 && !cmdObj->m_finishRelated)
                continue;

            if (centerObject == nullptr)
                renderer->getGroupManager().rotateGroup(targetId, rotation, cmdObj->m_lockObjectRotation);
            else {
                auto pos = centerObject->getUnmodifiedPosition();
                renderer->getGroupManager().rotateGroup(targetId, rotation, cmdObj->m_lockObjectRotation, ccPointToGLM(pos));

                auto it = m_effectManager->m_unkMap618.find(targetId);
                CCPoint extraMove = {0, 0};

                if (it != m_effectManager->m_unkMap618.end()) {
                    if (staticGroup->count() != 0)
                        extraMove = ccp(it->second->m_unk090, it->second->m_unk098);
                    else
                        extraMove = ccp(it->second->m_unk038, it->second->m_unk040);
                }

                if (extraMove != ccp(0, 0))
                    renderer->getGroupManager().moveGroup(targetId, extraMove.x, extraMove.y);
            }
        }

        renderer->setDebugTextEntry("Physics objects rotated", std::to_string(objectsRotated));

        ((decomp_GJBaseGameLayer*)this)->processRotationActions();
    }

    void processRotationActions() {
        auto renderer = Renderer::get();
        if (renderer == nullptr) {
            GJBaseGameLayer::processRotationActions();
            return;
        }

        if (renderer->useOptimizations())
            ((decomp_GJBaseGameLayer*)this)->optimized_processRotationActions();
        else
            siphon_processRotationActions();
    }

    void siphon_processFollowActions() {
        auto renderer = Renderer::get();

        for (auto node : m_effectManager->m_unkVector6d8) {
            i32 targetGroupId = node->getTag();
            i32 followGroupId = node->m_unk074;

            auto mainObject = tryGetMainObject(followGroupId);
            if (mainObject == nullptr)
                continue;

            double moveX = 0.0, moveY = 0.0;
            if (mainObject->m_unk4C4 == m_gameState.m_commandIndex) {
                moveX = (mainObject->m_positionX - mainObject->m_lastPosition.x) * node->m_unk080; // followXMod
                moveY = (mainObject->m_positionY - mainObject->m_lastPosition.y) * node->m_unk088; // followYMod
            }

            renderer->getGroupManager().moveGroup(targetGroupId, moveX, moveY);
        }

        GJBaseGameLayer::processFollowActions();
    }

    void processFollowActions() {
        auto renderer = Renderer::get();
        if (!renderer) {
            GJBaseGameLayer::processFollowActions();
            return;
        }

        if (renderer->useOptimizations())
            ((decomp_GJBaseGameLayer*)this)->optimized_processFollowActions();
        else
            siphon_processFollowActions();
    }

    void toggleGroup(int id, bool activate) {
        GJBaseGameLayer::toggleGroup(id, activate);
        auto renderer = Renderer::get();
        if (renderer)
            renderer->getGroupManager().toggleGroup(id, activate);
    }
};

#include <Geode/modify/CCDisplayLinkDirector.hpp>
class $modify(RendererCCDisplayLinkDirector, CCDisplayLinkDirector) {
    void mainLoop() {
        auto ren = Renderer::get();
        if (!ren) {
            CCDisplayLinkDirector::mainLoop();
            return;
        }

        CCDisplayLinkDirector::mainLoop();
    }
};

class OnMenuLoad;

OnMenuLoad* menuLoad = nullptr;
static bool hasAlreadyDoneMenuLoad = false;

class OnMenuLoad : public CCNode {
public:
    void showLoadAlerts() {
        if (!isOpenGLAtLeastVersion(4, 3)) {
            std::string version = (const char*)glGetString(GL_VERSION);
            std::transform(version.begin(), version.end(), version.begin(), [](char ch) { return std::tolower(ch); });

            if (version.find("reviangle") != std::string::npos) {
                FLAlertLayer::create(
                    "Bismuth error!",
                    "You are using ReviANGLE which does not supply the required OpenGL version 4.3\n"
                    "Disable ReviANGLE and try again.",
                    "Ok"
                )->show();
                return;
            }

            FLAlertLayer::create(
                "Bismuth error!",
#ifdef GEODE_IS_ANDROID
                "Your GPU does not support the required OpenGL ES 3.1!\n"
#else
                "Your GPU does not support the required OpenGL 4.3!\n"
#endif
                "Make sure your GPU drivers are updated.",
                "Ok"
            )->show();
            return;
        }

        if (getGPUCoreCount() == -1) {
            FLAlertLayer::create(
                "No core count!",
                "Bismuth could not find the core count of your GPU!\n"
                "This is likely due to your GPU being AMD which is a hassle to get the core count of.\n"
                "Make sure you search up your *GPU* core count, go to Bismuth settings, and set it there.\n",
                "Ok"
            )->show();
        }

        if (isIntelGPU()) {
            FLAlertLayer::create(
                "Bismuth warning!",
                "Bismuth is unstable and likely very slow on Intel integrated GPUs!\n",
                "Ok"
            )->show();
        }
    }

    void onLoad() {
        showLoadAlerts();
        
        this->release();
        menuLoad = nullptr;
    }
};

#include <Geode/modify/LoadingLayer.hpp>
class $modify(MyLoadingLayer, LoadingLayer) {
    void loadAssets() {
        LoadingLayer::loadAssets();
        if (m_loadStep == 14 && !m_fromRefresh && !hasAlreadyDoneMenuLoad) {
            hasAlreadyDoneMenuLoad = true;
            menuLoad = new OnMenuLoad;
            menuLoad->retain();
            CCDirector::get()->getActionManager()->addAction(
                CCSequence::create(
                    CCDelayTime::create(0.1f),
                    CCCallFunc::create(menuLoad, callfunc_selector(OnMenuLoad::onLoad)),
                    NULL
                ),
                menuLoad,
                false
            );
        }
    }
};

#include <Geode/modify/LevelEditorLayer.hpp>
class $modify(MyLevelEditorLayer, LevelEditorLayer) {
    bool init(GJGameLevel* level, bool noUI) {
        bool ret = LevelEditorLayer::init(level, noUI);
        if (ret) {
            auto view = OverdrawView::create();
            if (view) {
                m_objectLayer->addChild(view->getPreDrawNode(), -10000);
                m_objectLayer->addChild(view, 10000);

                m_editorUI->addChild(view->getText(), 10000);
                view->getText()->setPosition({44, 116});
            }
        }
        return ret;
    }
};
