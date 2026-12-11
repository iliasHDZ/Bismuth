#include "GJBaseGameLayer.hpp"
#include "../renderer/Renderer.hpp"
#include "../profiler.hpp"

using namespace geode::prelude;

void decomp_GJBaseGameLayer::moveObjects(cocos2d::CCArray* objects, double moveX, double moveY, bool unused) {
    if (objects == nullptr)
        return;

    for (auto object : CCArrayExt<GameObject*>(objects)) {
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

    updateDisabledObjectsLastPos(objects);
}

void decomp_GJBaseGameLayer::processMoveActions() {
    m_effectManager->processMoveCalculations();
    for (auto node : m_effectManager->m_unkVector6c0) {
        if (node->m_unk0d0)
            continue;

        int groupId = node->getTag();
        CCArray* objects = getStaticGroup(groupId);
        if (objects)
            moveObjects(objects, node->m_moveX, node->m_moveY, node->m_uIndexInArray == 13); // index in array thing is unused

        objects = getOptimizedGroup(groupId);
        if (objects)
            moveObjects(objects, node->m_optimizedMoveX, node->m_optimizedMoveY, node->m_uIndexInArray == 13); // index in array thing is unused
    }
}

void decomp_GJBaseGameLayer::processRotationActions() {
    float objLayerScaleX = m_objectLayer->getScaleX();
    float objLayerScaleY = m_objectLayer->getScaleY();
    CCPoint objLayerPos = m_objectLayer->getPosition();

    m_objectLayer->setScale(1.0f);
    m_objectLayer->setPosition(CCPointZero);

    for (auto& [_, gcos] : m_effectManager->m_unkMap5c8) {
        for (auto gco : gcos)
            gco->m_stepStamp = m_gameState.m_commandIndex;
    }

    for (auto gco : m_effectManager->m_unkVector5b0) {
        if (gco->m_stepStamp != m_gameState.m_commandIndex)
            continue;

        if (gco->m_someInterpValue1RelatedFalse)
            continue;

        GameObject* mainObject = tryGetMainObject(gco->m_centerGroupID);
        CCArray* staticGroup = getStaticGroup(gco->m_targetGroupID);

        CCArray* objectsToRotate = getOptimizedGroup(gco->m_targetGroupID);

        float rotation;
        bool ignoreStaticGroups;

        if (staticGroup->count() != 0) {
            objectsToRotate = getGroup(gco->m_targetGroupID);
            rotation = gco->m_someInterpValue1RelatedOne - gco->m_someInterpValue1RelatedZero;
            ignoreStaticGroups = false;
        } else {
            rotation = gco->m_someInterpValue2RelatedOne - gco->m_someInterpValue2RelatedZero;
            ignoreStaticGroups = true;
        }

        if (rotation == 0.0f && !gco->m_finishRelated)
            continue;

        gco->m_someInterpValue1RelatedFalse = true;

        float localRotation = rotation;
        if (gco->m_lockObjectRotation)
            localRotation = 0.0f;

        claimRotationAction(
            gco->m_targetGroupID,
            gco->m_centerGroupID,
            rotation,
            localRotation,
            ignoreStaticGroups,
            true
        );

        if (mainObject) {
            CCPoint centerPoint = mainObject->getUnmodifiedPosition();
            CCPoint claimedMove = claimMoveAction(gco->m_targetGroupID, ignoreStaticGroups);

            m_areaTransformNode->setPosition(centerPoint);
            m_areaTransformNode->setScaleX(1.0f);
            m_areaTransformNode->setScaleY(1.0f);
            m_areaScaleNode->setScaleX(1.0f);
            m_areaScaleNode->setScaleY(1.0f);
            m_areaTransformNode->setSkewX(0.0f);
            m_areaTransformNode->setSkewY(0.0f);
            m_areaSkewNode->setSkewX(0.0f);
            m_areaSkewNode->setSkewY(0.0f);
            m_areaTransformNode->setRotation(rotation);
            prepareTransformParent(false);

            CCAffineTransform transform1 = m_areaTransformNode->nodeToWorldTransform();
            CCAffineTransform transform2 = m_areaSkewNode->nodeToWorldTransform();
            // Huh? Was was the line above for?
            // I've just noticed it doesn't get used as well lmao
            transform2 = m_areaScaleNode->nodeToWorldTransform();

            m_areaTransformNode2->setScaleX(1.0f);
            m_areaTransformNode2->setScaleY(1.0f);
            m_areaTransformNode2->setSkewX(0.0f);
            m_areaTransformNode2->setSkewY(0.0f);
            m_areaTransformNode2->setRotation(0.0f);

            for (auto object : CCArrayExt<GameObject*, false>(objectsToRotate)) {
                if (!object) continue;

                object->m_unk4fb = gco->m_finishRelated;
                if (!object->m_isDecoration2 && object->m_unk4C4 != m_gameState.m_commandIndex) {
                    object->m_lastPosition.x = object->m_positionX;
                    object->m_lastPosition.y = object->m_positionY;
                    object->m_unk4C4 = m_gameState.m_commandIndex;
                    object->dirtifyObjectRect();
                }

                object->m_isDirty = true;
                object->m_isUnmodifiedPosDirty = true;
            
                CCPoint centerToObject = ccp(
                    object->m_positionX - object->m_positionXOffset - centerPoint.x,
                    object->m_positionY - object->m_positionYOffset - centerPoint.y
                );

                CCPoint rotatedCenterToObject = CCPointApplyAffineTransform(centerToObject, transform1);

                object->m_positionX += rotatedCenterToObject.x + claimedMove.x - object->m_positionX + object->m_positionXOffset;
                object->m_positionY += rotatedCenterToObject.y + claimedMove.y - object->m_positionY + object->m_positionYOffset;

                if (localRotation != 0.0f && object->m_canRotateFree) {
                    object->m_rotationXOffset += localRotation;
                    object->m_rotationYOffset += localRotation;
                    object->addRotation(localRotation);
                    if (object->m_objectType != GameObjectType::Decoration && !object->m_shouldUseOuterOb)
                        object->calculateOrientedBox();
                }
                this->updateObjectSection(object);
            }
        } else if (localRotation != 0.0f) {
            for (auto object : CCArrayExt<GameObject*, false>(objectsToRotate)) {
                if (!object || !object->m_canRotateFree) continue;

                object->m_rotationXOffset += localRotation;
                object->m_rotationYOffset += localRotation;
                object->addRotation(localRotation);
                if (object->m_objectType != GameObjectType::Decoration) {
                    object->m_isObjectRectDirty = true;
                    object->m_isOrientedBoxDirty = true;
                    if (!object->m_shouldUseOuterOb)
                        object->calculateOrientedBox();
                }
            }
        }
    }
    m_objectLayer->setScaleX(objLayerScaleX);
    m_objectLayer->setScaleY(objLayerScaleY);
    m_objectLayer->setPosition(objLayerPos);
}

void decomp_GJBaseGameLayer::optimized_processRotationActions() {
    PROFILER_SCOPE("optimized_processRotationActions");

    float objLayerScaleX = m_objectLayer->getScaleX();
    float objLayerScaleY = m_objectLayer->getScaleY();
    CCPoint objLayerPos = m_objectLayer->getPosition();

    m_objectLayer->setScale(1.0f);
    m_objectLayer->setPosition(CCPointZero);

    for (auto& [_, gcos] : m_effectManager->m_unkMap5c8) {
        for (auto gco : gcos)
            gco->m_stepStamp = m_gameState.m_commandIndex;
    }

    i32 objectsRotated = 0;

    for (auto gco : m_effectManager->m_unkVector5b0) {
        if (gco->m_stepStamp != m_gameState.m_commandIndex)
            continue;

        if (gco->m_someInterpValue1RelatedFalse)
            continue;

        GameObject* mainObject = tryGetMainObject(gco->m_centerGroupID);

        GroupManager& groupManager = Renderer::get()->getGroupManager();

        auto objectsToRotate = groupManager.getVanillaRotateGroup(gco->m_targetGroupID);
        // auto objectsToRotateArray = getOptimizedGroup(gco->m_targetGroupID);

        objectsRotated += objectsToRotate.size();

        CCArray* staticGroup = getStaticGroup(gco->m_targetGroupID);

        float rotation;
        bool ignoreStaticGroups;

        if (staticGroup->count() != 0) {
            // objectsToRotateArray = getGroup(gco->m_targetGroupID);
            rotation = gco->m_someInterpValue1RelatedOne - gco->m_someInterpValue1RelatedZero;
            ignoreStaticGroups = false;
        } else {
            rotation = gco->m_someInterpValue2RelatedOne - gco->m_someInterpValue2RelatedZero;
            ignoreStaticGroups = true;
        }

        // CCArrayExt<GameObject*, false> objectsToRotate = objectsToRotateArray;

        if (rotation == 0.0f && !gco->m_finishRelated)
            continue;

        float localRotation = rotation;
        if (gco->m_lockObjectRotation)
            localRotation = 0.0f;

        int targetId = gco->m_targetGroupID;
        int centerId = gco->m_centerGroupID;

        gco->m_someInterpValue1RelatedFalse = true;

        claimRotationAction(
            gco->m_targetGroupID,
            gco->m_centerGroupID,
            rotation,
            localRotation,
            ignoreStaticGroups,
            true
        );

        if (!mainObject)
            groupManager.rotateGroup(gco->m_targetGroupID, rotation, gco->m_lockObjectRotation);
        else {
            auto pos = mainObject->getUnmodifiedPosition();
            groupManager.rotateGroup(gco->m_targetGroupID, rotation, gco->m_lockObjectRotation, ccPointToGLM(pos));
        }

        if (objectsToRotate.empty())
            continue;

        if (mainObject) {
            CCPoint centerPoint = mainObject->getUnmodifiedPosition();
            CCPoint claimedMove = claimMoveAction(gco->m_targetGroupID, ignoreStaticGroups);

            if (claimedMove != ccp(0, 0))
                groupManager.moveGroup(gco->m_targetGroupID, claimedMove.x, claimedMove.y);

            m_areaTransformNode->setPosition(centerPoint);
            m_areaTransformNode->setScaleX(1.0f);
            m_areaTransformNode->setScaleY(1.0f);
            m_areaScaleNode->setScaleX(1.0f);
            m_areaScaleNode->setScaleY(1.0f);
            m_areaTransformNode->setSkewX(0.0f);
            m_areaTransformNode->setSkewY(0.0f);
            m_areaSkewNode->setSkewX(0.0f);
            m_areaSkewNode->setSkewY(0.0f);
            m_areaTransformNode->setRotation(rotation);
            prepareTransformParent(false);

            CCAffineTransform transform1 = m_areaTransformNode->nodeToWorldTransform();
            CCAffineTransform transform2 = m_areaSkewNode->nodeToWorldTransform();
            // Huh? Was was the line above for?
            // I've just noticed it doesn't get used as well lmao
            transform2 = m_areaScaleNode->nodeToWorldTransform();

            m_areaTransformNode2->setScaleX(1.0f);
            m_areaTransformNode2->setScaleY(1.0f);
            m_areaTransformNode2->setSkewX(0.0f);
            m_areaTransformNode2->setSkewY(0.0f);
            m_areaTransformNode2->setRotation(0.0f);

            for (auto object : objectsToRotate) {
                if (!object) continue;

                object->m_unk4fb = gco->m_finishRelated;
                if (!object->m_isDecoration2 && object->m_unk4C4 != m_gameState.m_commandIndex) {
                    object->m_lastPosition.x = object->m_positionX;
                    object->m_lastPosition.y = object->m_positionY;
                    object->m_unk4C4 = m_gameState.m_commandIndex;
                    object->dirtifyObjectRect();
                }

                object->m_isDirty = true;
                object->m_isUnmodifiedPosDirty = true;
            
                CCPoint centerToObject = ccp(
                    object->m_positionX - object->m_positionXOffset - centerPoint.x,
                    object->m_positionY - object->m_positionYOffset - centerPoint.y
                );

                CCPoint rotatedCenterToObject = CCPointApplyAffineTransform(centerToObject, transform1);

                object->m_positionX += rotatedCenterToObject.x + claimedMove.x - object->m_positionX + object->m_positionXOffset;
                object->m_positionY += rotatedCenterToObject.y + claimedMove.y - object->m_positionY + object->m_positionYOffset;

                if (localRotation != 0.0f && object->m_canRotateFree) {
                    object->m_rotationXOffset += localRotation;
                    object->m_rotationYOffset += localRotation;
                    object->addRotation(localRotation);
                    if (object->m_objectType != GameObjectType::Decoration && !object->m_shouldUseOuterOb)
                        object->calculateOrientedBox();
                }
                this->updateObjectSection(object);
            }
        } else if (localRotation != 0.0f) {
            for (auto object : objectsToRotate) {
                if (!object || !object->m_canRotateFree) continue;

                object->m_rotationXOffset += localRotation;
                object->m_rotationYOffset += localRotation;
                object->addRotation(localRotation);
                if (object->m_objectType != GameObjectType::Decoration) {
                    object->m_isObjectRectDirty = true;
                    object->m_isOrientedBoxDirty = true;
                    if (!object->m_shouldUseOuterOb)
                        object->calculateOrientedBox();
                }
            }
        }
    }
    m_objectLayer->setScaleX(objLayerScaleX);
    m_objectLayer->setScaleY(objLayerScaleY);
    m_objectLayer->setPosition(objLayerPos);

    Renderer::get()->setDebugTextEntry("Physics objects rotated", std::to_string(objectsRotated));
}

void decomp_GJBaseGameLayer::processFollowActions() {
    for (auto node : m_effectManager->m_unkVector6d8) {
        auto targetObjects = getGroup(node->getTag());
        auto followObject = tryGetMainObject(node->m_unk074);

        if (!followObject)
            continue;

        float lastPosX = followObject->m_lastPosition.x;
        float lastPosY = followObject->m_lastPosition.y;

        if (followObject->m_unk4C4 != m_gameState.m_commandIndex) {
            lastPosX = followObject->m_positionX;
            lastPosY = followObject->m_positionY;
            followObject->m_unk4C4 = m_gameState.m_commandIndex;
            followObject->dirtifyObjectRect();
        }

        node->m_moveX = (followObject->m_positionX - lastPosX) * node->m_followModX;
        node->m_moveY = (followObject->m_positionY - lastPosY) * node->m_followModY;

        bool isMoveX = node->m_moveX != 0.0f;
        bool isMoveY = node->m_moveY != 0.0f;

        if (
            isMoveX ||
            isMoveY ||
            node->m_unk078 ||
            followObject->m_unk4fb &&
            m_effectManager->wasFollowing(node->getTag(), node->m_unk074)
        ) {
            GroupCommandObject2* gco = node->m_groupObject;
            if (gco) {
                gco->m_currentXOffset += node->m_moveX;
                gco->m_currentYOffset += node->m_moveY;
            }

            m_effectManager->setFollowing(node->getTag(), node->m_unk074, isMoveX || isMoveY);

            m_followedCount += targetObjects->count();

            for (auto object : CCArrayExt<GameObject*, false>(targetObjects)) {
                if (!object) break;

                if (!object->m_isDecoration2 && object->m_unk4C4 != m_gameState.m_commandIndex) {
                    object->m_lastPosition.x = object->m_positionX;
                    object->m_lastPosition.y = object->m_positionY;
                    object->m_unk4C4 = m_gameState.m_commandIndex;
                    object->dirtifyObjectRect();
                }

                if (isMoveY)
                    object->m_positionY += node->m_moveY;
                object->dirtifyObjectPos();
                if (isMoveX)
                    object->m_positionX += node->m_moveX;

                updateObjectSection(object);
            }

            updateDisabledObjectsLastPos(targetObjects);
        }
    }
}

void decomp_GJBaseGameLayer::optimized_processFollowActions() {
    for (auto node : m_effectManager->m_unkVector6d8) {
        auto targetObjects = getGroup(node->getTag());
        auto followObject = tryGetMainObject(node->m_unk074);

        if (!followObject)
            continue;

        float lastPosX = followObject->m_lastPosition.x;
        float lastPosY = followObject->m_lastPosition.y;

        if (followObject->m_unk4C4 != m_gameState.m_commandIndex) {
            lastPosX = followObject->m_positionX;
            lastPosY = followObject->m_positionY;
            followObject->m_unk4C4 = m_gameState.m_commandIndex;
            followObject->dirtifyObjectRect();
        }

        node->m_moveX = (followObject->m_positionX - lastPosX) * node->m_followModX;
        node->m_moveY = (followObject->m_positionY - lastPosY) * node->m_followModX;

        bool isMoveX = node->m_moveX != 0.0f;
        bool isMoveY = node->m_moveY != 0.0f;

        if (
            isMoveX ||
            isMoveY ||
            node->m_unk078 ||
            followObject->m_unk4fb &&
            m_effectManager->wasFollowing(node->getTag(), node->m_unk074)
        ) {
            GroupCommandObject2* gco = node->m_groupObject;
            if (gco) {
                gco->m_currentXOffset += node->m_moveX;
                gco->m_currentYOffset += node->m_moveY;
            }

            m_effectManager->setFollowing(node->getTag(), node->m_unk074, isMoveX || isMoveY);

            m_followedCount += targetObjects->count();

            auto renderer = Renderer::get();

            renderer->getGroupManager().moveGroup(node->getTag(), node->m_moveX, node->m_moveY);

            auto reducedTargetObjects = renderer->getGroupManager().getVanillaRotateGroup(node->getTag());

            for (auto object : reducedTargetObjects) {
                if (!object) break;

                if (!object->m_isDecoration2 && object->m_unk4C4 != m_gameState.m_commandIndex) {
                    object->m_lastPosition.x = object->m_positionX;
                    object->m_lastPosition.y = object->m_positionY;
                    object->m_unk4C4 = m_gameState.m_commandIndex;
                    object->dirtifyObjectRect();
                }

                if (isMoveY)
                    object->m_positionY += node->m_moveY;
                object->dirtifyObjectPos();
                if (isMoveX)
                    object->m_positionX += node->m_moveX;

                updateObjectSection(object);
            }

            updateDisabledObjectsLastPos(targetObjects);
        }
    }
}

void decomp_GJBaseGameLayer::processPlayerFollowActions(float dt) {
    
}

// UNTESTED
void decomp_GJBaseGameLayer::processMoveActionsStep(float dt, bool visibleFrame) {
    m_unked0 = 0;
    m_disabledObjectsCount = 0;
    m_unked8 = 0;
    m_areaObjectsCount = 0;

    for (auto& action : m_gameState.m_dynamicMoveActions) {
        auto node = m_effectManager->tryGetMoveCommandNode(action.m_trigger->m_targetGroupID);
        if (node) node->m_unk0d1 = false;
    }

    processDynamicObjectActions(1, dt);
    processTransformActions(visibleFrame);
    processRotationActions();
    processDynamicObjectActions(0, dt);
    processMoveActions();
    processPlayerFollowActions(dt);
    processAdvancedFollowActions(dt);
    processFollowActions();
    processAreaActions(dt, visibleFrame);
    
    if (m_isEditor) {
        for (int i = 0; i < m_disabledObjectsCount; ++i)
            m_disabledObjects[i]->quickUpdatePosition();
    }
}

#define kMaxCameraBounds 10000000.0f

void decomp_GJBaseGameLayer::optimized_preUpdateVisibility(float dt) {
    CCSize winSize = CCDirector::sharedDirector()->getWinSize();

    CCPoint camPos = m_gameState.m_cameraLastPosition;
    float zoom = m_gameState.m_cameraZoom;

    if (m_isEditor && !m_started) {
        zoom = m_objectLayer->getScale();
        camPos = -m_objectLayer->getPosition() * (1.f / zoom);

        if (m_gameState.m_cameraShakeEnabled) {
            camPos -= m_gameState.m_cameraShakeOffset;
        }
    }

    float scaledScreenWidth = winSize.width / zoom;
    float scaledScreenHeight = winSize.height / zoom;

    m_cameraWidth = scaledScreenWidth;
    m_cameraHeight = scaledScreenHeight;
    m_halfCameraWidth = scaledScreenWidth / 2;
    m_cameraUnzoomedX = m_gameState.m_cameraLastPosition.x + winSize.width / 2;
    m_activeObjectsCount = 0;

    CCRect viewRect = CCRectMake(camPos.x, camPos.y, scaledScreenWidth, scaledScreenHeight);

    // calculate difference when camera is rotated
    if (m_gameState.m_cameraAngle == 0.f) {
        m_cameraWidthOffset = 0.f;
        m_cameraHeightOffset = 0.f;
        m_cameraUnzoomedHeightOffset = 0.f;
        m_targetCameraHeightOffset = 0.f;
    }
    else {
        if (m_calculateTargetHeightOffset) {
            m_cameraObb2->calculateWithCenter(
                ccp(winSize.width / 2, winSize.height / 2),
                viewRect.size.width,
                viewRect.size.height,
                CC_DEGREES_TO_RADIANS(m_gameState.m_targetCameraAngle)
            );

            m_targetCameraHeightOffset = m_cameraObb2->getBoundingRect().size.height - viewRect.size.height;
            m_calculateTargetHeightOffset = false;
        }
        
        m_cameraObb2->calculateWithCenter(
            ccp(winSize.width / 2, winSize.height / 2),
            viewRect.size.width,
            viewRect.size.height,
            CC_DEGREES_TO_RADIANS(m_gameState.m_cameraAngle)
        );

        CCRect camBounds = m_cameraObb2->getBoundingRect();

        m_cameraUnzoomedHeightOffset = camBounds.size.height - viewRect.size.height;
        m_cameraWidthOffset = (camBounds.size.width - viewRect.size.width) * zoom;
        m_cameraHeightOffset = (camBounds.size.height - viewRect.size.height) * zoom;
    }

    bool rotated = m_gameState.m_cameraAngle != 0.f;
    if (m_groundLayer->m_cameraRotated != rotated) {

        m_groundLayer->m_cameraRotated = rotated;
        m_groundLayer2->m_cameraRotated = rotated;
        m_groundLayer->scaleGround(m_groundLayer->getScaleX());
        m_groundLayer2->scaleGround(m_groundLayer2->getScaleX());
    }

    // scale view rect and update ground shadows if camera is tilted
    if (m_gameState.m_cameraAngle != 0.f && m_cameraWidthOffset != 0.f) {
        updateGroundShadows();
        float scaledCameraWidthOffset = m_cameraWidthOffset / zoom;
        float scaledCameraHeightOffset = m_cameraHeightOffset / zoom;

        viewRect.origin.x -= scaledCameraWidthOffset / 2;
        viewRect.origin.y -= scaledCameraHeightOffset / 2;
        viewRect.size.width += scaledCameraWidthOffset;
        viewRect.size.height += scaledCameraHeightOffset;

        m_updateGroundShadows = true; // applies next frame if camera is straight
    }
    else if (m_updateGroundShadows) {
        m_groundLayer->updateShadowXPos(0.f, 0.f);
        m_groundLayer->updateShadows();
        m_groundLayer2->updateShadowXPos(0.f, 0.f);
        m_groundLayer2->updateShadows();
        m_updateGroundShadows = false;
    }

    float camRight = viewRect.getMaxX();
    float camLeft = viewRect.getMinX();
    float camTop = viewRect.getMaxY();
    float camBottom = viewRect.getMinY();

    // camera bounds cap at 10,000,000 (kMaxCameraBounds)
    m_leftSectionIndex = std::max(floorf(std::min(camLeft, kMaxCameraBounds) * m_sectionXFactor) - 1.f, 0.0f);
    m_rightSectionIndex = std::max(ceilf(std::min(camRight, kMaxCameraBounds) * m_sectionXFactor) + 1.f, 0.0f);
    m_bottomSectionIndex = std::max(floorf(std::min(camBottom, kMaxCameraBounds) * m_sectionYFactor) - 1.f, 0.0f);
    m_topSectionIndex = std::max(ceilf(std::min(camTop, kMaxCameraBounds) * m_sectionYFactor) + 1.f, 0.0f);
}

void decomp_GJBaseGameLayer::processTransformActions(bool visibleFrame) {
    float storedScaleX = m_objectLayer->getScaleX();
    float storedScaleY = m_objectLayer->getScaleY();
    CCPoint storedPosition = m_objectLayer->getPosition();

    m_objectLayer->setScale(1.0f);
    m_objectLayer->setPosition(CCPointZero);

    for (auto command : m_effectManager->m_unkVector600) {
        GameObject* centerObject = tryGetMainObject(command->m_centerGroupID);

        CCArray* group = getOptimizedGroup(command->m_targetGroupID);

        bool optimizedOnly = false;
        if (getStaticGroup(command->m_targetGroupID)->count() > 0)
            group = getGroup(command->m_targetGroupID);
        else
            optimizedOnly = true;

        m_scaledCount += group->count();

        float interValue0, interValue1;

        if (optimizedOnly) {
            interValue0 = command->m_someInterpValue2RelatedOne;
            interValue1 = command->m_someInterpValue2RelatedZero;
        } else {
            interValue0 = command->m_someInterpValue1RelatedOne;
            interValue1 = command->m_someInterpValue1RelatedZero;
        }

        double skewX = command->m_transformTriggerProperty450;
        double skewY = command->m_transformTriggerProperty451;

        visibleFrame = visibleFrame ||
                       command->m_someInterpValue2RelatedTrue ||
                       command->m_finishRelated;

        if (interValue0 != interValue1 || command->m_finishRelated) {
            double scaleXNormalized = command->m_targetScaleX - 1.0f;
            double scaleYNormalized = command->m_targetScaleY - 1.0f;

            double scaleX0 = scaleXNormalized * interValue0 + 1.0f;
            double scaleY0 = scaleYNormalized * interValue0 + 1.0f;

            double scaleX1, scaleY1;
            if (command->m_someInterpValue1Related == 0.0f) {
                scaleX1 = scaleXNormalized * interValue1 + 1.0f;
                scaleY1 = scaleYNormalized * interValue1 + 1.0f;
            } else {
                scaleX1 = command->m_someInterpValue1Related;
                scaleY1 = command->m_someInterpValue2Related;
            }

            scaleX0 = std::max(fabs(scaleX0), 0.01) * glm::sign(scaleX0);
            scaleX1 = std::max(fabs(scaleX1), 0.01) * glm::sign(scaleX1);
            scaleY0 = std::max(fabs(scaleY0), 0.01) * glm::sign(scaleY0);
            scaleY1 = std::max(fabs(scaleY1), 0.01) * glm::sign(scaleY1);

            if (centerObject) {
                CCPoint center = centerObject->getUnmodifiedPosition();
                float centerRotation = command->m_relativeRotation ? centerObject->getRotationX() : 0.0f;

                float rotation = 0.0f, rotationOffset = 0.0f;
                claimRotationAction(
                    command->m_targetGroupID,
                    command->m_centerGroupID,
                    rotation,
                    rotationOffset,
                    optimizedOnly,
                    false
                );

                CCPoint moveOffset = claimMoveAction(command->m_targetGroupID, optimizedOnly);

                m_areaTransformNode->setPosition(center);
                m_areaTransformNode->setScaleX(scaleX0);
                m_areaTransformNode->setScaleY(scaleY0);
                m_areaScaleNode->setScaleX(1.0f / scaleX1);
                m_areaScaleNode->setScaleY(1.0f / scaleY1);
                m_areaTransformNode->setSkewX(skewX * interValue0);
                m_areaTransformNode->setSkewY(skewY * interValue0);
                m_areaSkewNode->setSkewX(-(skewX * interValue1));
                m_areaSkewNode->setSkewY(-(skewY * interValue1));
                m_areaTransformNode->setRotation(centerRotation + rotation);
                m_areaRotateNode->setRotation(-centerRotation);

                prepareTransformParent(true);

                auto _unused0 = m_areaTransformNode->nodeToWorldTransform();
                auto _unused1 = m_areaSkewNode->nodeToWorldTransform();
                auto _unused2 = m_areaScaleNode->nodeToWorldTransform();

                CCAffineTransform transform = m_areaRotateNode->nodeToWorldTransform();

                for (auto object : CCArrayExt<GameObject*, false>(group)) {
                    if (!object) continue;

                    float objX = object->m_positionX - object->m_positionXOffset;
                    float objY = object->m_positionY - object->m_positionYOffset;

                    if (!object->m_isDecoration2) {
                        if (object->m_unk4CC != m_gameState.m_commandIndex) {
                            object->m_unk4CC = m_gameState.m_commandIndex;
                            object->m_customScaleX = object->m_scaleX;
                            object->m_customScaleY = object->m_scaleY;
                            object->dirtifyObjectRect();
                        }
                        if (object->m_unk4C4 != m_gameState.m_commandIndex) {
                            object->m_unk4C4 = m_gameState.m_commandIndex;
                            object->m_lastPosition = ccp(object->m_positionX, object->m_positionY);
                            object->dirtifyObjectRect();
                        }
                    }

                    object->m_isDirty = true;
                    object->m_isUnmodifiedPosDirty = true;

                    m_areaTransformNode2->setPosition(ccp(objX - center.x, objY - center.y));

                    m_areaTransformNode2->setScaleX(object->m_scaleX - object->m_unk2BC);
                    m_areaTransformNode2->setScaleY(object->m_scaleY - object->m_unk2C0);

                    float rotationX = object->m_startRotationX + object->m_rotationXOffset - object->m_unk2A8;
                    float rotationY = object->m_startRotationY + object->m_rotationYOffset - object->m_unk2B0;
                    m_areaTransformNode2->setRotationX(rotationX);
                    m_areaTransformNode2->setRotationY(rotationY);
                
                    CCAffineTransform objectTransform = m_areaTransformNode2->nodeToParentTransform();
                    CCAffineTransform finalTransform = CCAffineTransformConcat(objectTransform, transform);

                    object->m_positionX += finalTransform.tx + moveOffset.x - objX;
                    object->m_positionY += finalTransform.ty + moveOffset.y - objY;

                    object->m_positionX = std::clamp(object->m_positionX, -10000000.0, 10000000.0);
                    object->m_positionY = std::clamp(object->m_positionY, -10000000.0, 10000000.0);

                    if (command->m_onlyMove) {
                        if (rotationOffset != 0.0f)
                            object->fastRotateObject(rotationOffset);
                    } else {
                        float a = finalTransform.a, b = finalTransform.b;
                        float c = finalTransform.c, d = finalTransform.d;

                        float finalScaleX = sqrtf(a * a + b * b);
                        float finalScaleY = sqrtf(c * c + d * d);

                        float finalRotationX = CC_RADIANS_TO_DEGREES(atan2f(d, c)) - 90.0f;
                        float finalRotationY = CC_RADIANS_TO_DEGREES(atan2f(b, a));

                        object->m_rotationXOffset -= finalRotationX + rotationX;
                        object->m_rotationYOffset -= finalRotationY + rotationY;

                        object->setRRotation(0.0f);

                        if (object->m_objectType != GameObjectType::Decoration && !object->m_shouldUseOuterOb)
                            object->calculateOrientedBox();

                        object->addToCustomScaleX(finalScaleX - object->m_scaleX + object->m_unk2BC);
                        object->addToCustomScaleY(finalScaleY - object->m_scaleY + object->m_unk2C0);

                        if (visibleFrame)
                            object->setRScale(1.0f);
                    }
                    updateObjectSection(object);
                }
                updateDisabledObjectsLastPos(group);
            } else if (!command->m_onlyMove) {
                for (auto object : CCArrayExt<GameObject*, false>(group)) {
                    if (!object) continue;

                    if (!object->m_isDecoration2 && object->m_unk4CC != m_gameState.m_commandIndex) {
                        object->m_unk4CC = m_gameState.m_commandIndex;
                        object->m_customScaleX = object->m_scaleX;
                        object->m_customScaleY = object->m_scaleY;
                        object->dirtifyObjectRect();
                    }

                    object->m_isDirty = true;
                    object->addToCustomScaleX(object->m_scaleX * (scaleX0 / scaleX1) - object->m_scaleX);
                    object->addToCustomScaleY(object->m_scaleY * (scaleY0 / scaleY1) - object->m_scaleY);
                    if (visibleFrame)
                        object->setRScale(1.0f);
                }
            }
        }
    }
    m_objectLayer->setScaleX(storedScaleX);
    m_objectLayer->setScaleY(storedScaleY);
    m_objectLayer->setPosition(storedPosition);
}

inline static void transformObject(
    GJBaseGameLayer* layer,
    GameObject* object,
    GroupCommandObject2* command,
    const CCPoint& center,
    const CCAffineTransform& transform,
    const CCPoint& moveOffset,
    float rotationOffset,
    bool visibleFrame
) {
    float objX = object->m_positionX - object->m_positionXOffset;
    float objY = object->m_positionY - object->m_positionYOffset;

    if (!object->m_isDecoration2) {
        if (object->m_unk4CC != layer->m_gameState.m_commandIndex) {
            object->m_unk4CC = layer->m_gameState.m_commandIndex;
            object->m_customScaleX = object->m_scaleX;
            object->m_customScaleY = object->m_scaleY;
            object->dirtifyObjectRect();
        }
        if (object->m_unk4C4 != layer->m_gameState.m_commandIndex) {
            object->m_unk4C4 = layer->m_gameState.m_commandIndex;
            object->m_lastPosition = ccp(object->m_positionX, object->m_positionY);
            object->dirtifyObjectRect();
        }
    }

    object->m_isDirty = true;
    object->m_isUnmodifiedPosDirty = true;

    layer->m_areaTransformNode2->setPosition(ccp(objX - center.x, objY - center.y));

    layer->m_areaTransformNode2->setScaleX(object->m_scaleX - object->m_unk2BC);
    layer->m_areaTransformNode2->setScaleY(object->m_scaleY - object->m_unk2C0);

    float rotationX = object->m_startRotationX + object->m_rotationXOffset - object->m_unk2A8;
    float rotationY = object->m_startRotationY + object->m_rotationYOffset - object->m_unk2B0;
    layer->m_areaTransformNode2->setRotationX(rotationX);
    layer->m_areaTransformNode2->setRotationY(rotationY);

    CCAffineTransform objectTransform = layer->m_areaTransformNode2->nodeToParentTransform();
    CCAffineTransform finalTransform = CCAffineTransformConcat(objectTransform, transform);

    object->m_positionX += finalTransform.tx + moveOffset.x - objX;
    object->m_positionY += finalTransform.ty + moveOffset.y - objY;

    object->m_positionX = std::clamp(object->m_positionX, -10000000.0, 10000000.0);
    object->m_positionY = std::clamp(object->m_positionY, -10000000.0, 10000000.0);

    if (command->m_onlyMove) {
        if (rotationOffset != 0.0f)
            object->fastRotateObject(rotationOffset);
    } else {
        float a = finalTransform.a, b = finalTransform.b;
        float c = finalTransform.c, d = finalTransform.d;

        float finalScaleX = sqrtf(a * a + b * b);
        float finalScaleY = sqrtf(c * c + d * d);

        float finalRotationX = CC_RADIANS_TO_DEGREES(atan2f(d, c)) - 90.0f;
        float finalRotationY = CC_RADIANS_TO_DEGREES(atan2f(b, a));

        object->m_rotationXOffset -= finalRotationX + rotationX;
        object->m_rotationYOffset -= finalRotationY + rotationY;

        object->setRRotation(0.0f);

        if (object->m_objectType != GameObjectType::Decoration && !object->m_shouldUseOuterOb)
            object->calculateOrientedBox();

        object->addToCustomScaleX(finalScaleX - object->m_scaleX + object->m_unk2BC);
        object->addToCustomScaleY(finalScaleY - object->m_scaleY + object->m_unk2C0);

        if (visibleFrame)
            object->setRScale(1.0f);
    }
    
    layer->updateObjectSection(object);
}

inline static void transformObjectNonCenter(
    GJBaseGameLayer* layer,
    GameObject* object,
    float scaleX,
    float scaleY,
    bool visibleFrame
) {
    if (!object->m_isDecoration2 && object->m_unk4CC != layer->m_gameState.m_commandIndex) {
        object->m_unk4CC = layer->m_gameState.m_commandIndex;
        object->m_customScaleX = object->m_scaleX;
        object->m_customScaleY = object->m_scaleY;
        object->dirtifyObjectRect();
    }

    object->m_isDirty = true;
    object->addToCustomScaleX(object->m_scaleX * scaleX - object->m_scaleX);
    object->addToCustomScaleY(object->m_scaleY * scaleY - object->m_scaleY);
    if (visibleFrame)
        object->setRScale(1.0f);
}

void decomp_GJBaseGameLayer::optimized_processTransformActions(bool visibleFrame) {
    float storedScaleX = m_objectLayer->getScaleX();
    float storedScaleY = m_objectLayer->getScaleY();
    CCPoint storedPosition = m_objectLayer->getPosition();

    m_objectLayer->setScale(1.0f);
    m_objectLayer->setPosition(CCPointZero);

    i32 objectsScaled = 0;

    for (auto command : m_effectManager->m_unkVector600) {
        GameObject* centerObject = tryGetMainObject(command->m_centerGroupID);

        CCArray* group = getOptimizedGroup(command->m_targetGroupID);

        bool optimizedOnly = false;
        if (getStaticGroup(command->m_targetGroupID)->count() > 0)
            group = getGroup(command->m_targetGroupID);
        else
            optimizedOnly = true;

        m_scaledCount += group->count();

        float interValue0, interValue1;

        if (optimizedOnly) {
            interValue0 = command->m_someInterpValue2RelatedOne;
            interValue1 = command->m_someInterpValue2RelatedZero;
        } else {
            interValue0 = command->m_someInterpValue1RelatedOne;
            interValue1 = command->m_someInterpValue1RelatedZero;
        }

        double skewX = command->m_transformTriggerProperty450;
        double skewY = command->m_transformTriggerProperty451;

        visibleFrame = visibleFrame ||
                       command->m_someInterpValue2RelatedTrue ||
                       command->m_finishRelated;

        if (interValue0 != interValue1 || command->m_finishRelated) {
            double scaleXNormalized = command->m_targetScaleX - 1.0f;
            double scaleYNormalized = command->m_targetScaleY - 1.0f;

            double scaleX0 = scaleXNormalized * interValue0 + 1.0f;
            double scaleY0 = scaleYNormalized * interValue0 + 1.0f;

            double scaleX1, scaleY1;
            if (command->m_someInterpValue1Related == 0.0f) {
                scaleX1 = scaleXNormalized * interValue1 + 1.0f;
                scaleY1 = scaleYNormalized * interValue1 + 1.0f;
            } else {
                scaleX1 = command->m_someInterpValue1Related;
                scaleY1 = command->m_someInterpValue2Related;
            }

            scaleX0 = std::max(fabs(scaleX0), 0.01) * glm::sign(scaleX0);
            scaleX1 = std::max(fabs(scaleX1), 0.01) * glm::sign(scaleX1);
            scaleY0 = std::max(fabs(scaleY0), 0.01) * glm::sign(scaleY0);
            scaleY1 = std::max(fabs(scaleY1), 0.01) * glm::sign(scaleY1);

            auto renderer = Renderer::get();

            if (renderer && renderer->useOptimizations())
                objectsScaled += renderer->getGroupManager().getVanillaRotateGroup(command->m_targetGroupID).size();
            else
                objectsScaled += group->count();

            if (centerObject) {
                CCPoint center = centerObject->getUnmodifiedPosition();
                float centerRotation = command->m_relativeRotation ? centerObject->getRotationX() : 0.0f;

                float rotation = 0.0f, rotationOffset = 0.0f;
                claimRotationAction(
                    command->m_targetGroupID,
                    command->m_centerGroupID,
                    rotation,
                    rotationOffset,
                    optimizedOnly,
                    false
                );

                CCPoint moveOffset = claimMoveAction(command->m_targetGroupID, optimizedOnly);

                m_areaTransformNode->setPosition(center);
                m_areaTransformNode->setScaleX(scaleX0);
                m_areaTransformNode->setScaleY(scaleY0);
                m_areaScaleNode->setScaleX(1.0f / scaleX1);
                m_areaScaleNode->setScaleY(1.0f / scaleY1);
                m_areaTransformNode->setSkewX(skewX * interValue0);
                m_areaTransformNode->setSkewY(skewY * interValue0);
                m_areaSkewNode->setSkewX(-(skewX * interValue1));
                m_areaSkewNode->setSkewY(-(skewY * interValue1));
                m_areaTransformNode->setRotation(centerRotation + rotation);
                m_areaRotateNode->setRotation(-centerRotation);

                prepareTransformParent(true);
                
                auto renderer = Renderer::get();
                if (renderer) {
                    auto groupId = command->m_targetGroupID;
                    auto& gman = renderer->getGroupManager();
                    
                    gman.rotateGroup(groupId, -centerRotation, command->m_onlyMove, ccPointToGLM(center));
                    gman.scaleGroup(groupId, { 1.0f / scaleX1, 1.0f / scaleY1 }, command->m_onlyMove, ccPointToGLM(center));
                    gman.scaleGroup(groupId, { scaleX0, scaleY0 }, command->m_onlyMove, ccPointToGLM(center));
                    gman.rotateGroup(groupId, centerRotation + rotation, command->m_onlyMove, ccPointToGLM(center));

                    if (moveOffset != ccp(0, 0))
                        renderer->getGroupManager().moveGroup(groupId, moveOffset.x, moveOffset.y);
                }
                

                auto _unused0 = m_areaTransformNode->nodeToWorldTransform();
                auto _unused1 = m_areaSkewNode->nodeToWorldTransform();
                auto _unused2 = m_areaScaleNode->nodeToWorldTransform();

                CCAffineTransform transform = m_areaRotateNode->nodeToWorldTransform();

                if (renderer && renderer->useOptimizations()) {
                    for (auto object : renderer->getGroupManager().getVanillaRotateGroup(command->m_targetGroupID))
                        transformObject(this, object, command, center, transform, moveOffset, rotationOffset, visibleFrame);
                } else {
                    for (auto object : CCArrayExt<GameObject*, false>(group)) {
                        if (!object) continue;

                        transformObject(this, object, command, center, transform, moveOffset, rotationOffset, visibleFrame);
                    }
                }
                updateDisabledObjectsLastPos(group);
            } else if (!command->m_onlyMove) {
                auto renderer = Renderer::get();
                if (renderer)
                    renderer->getGroupManager().scaleGroup(command->m_targetGroupID, { scaleX0 / scaleX1, scaleY0 / scaleY1 }, false);

                if (renderer && renderer->useOptimizations()) {
                    for (auto object : renderer->getGroupManager().getVanillaRotateGroup(command->m_targetGroupID))
                        transformObjectNonCenter(this, object, scaleX0 / scaleX1, scaleY0 / scaleY1, visibleFrame);
                } else {
                    for (auto object : CCArrayExt<GameObject*, false>(group)) {
                        if (!object) continue;

                        transformObjectNonCenter(this, object, scaleX0 / scaleX1, scaleY0 / scaleY1, visibleFrame);
                    }
                }
            }
        }
    }
    m_objectLayer->setScaleX(storedScaleX);
    m_objectLayer->setScaleY(storedScaleY);
    m_objectLayer->setPosition(storedPosition);

    auto renderer = Renderer::get();
    if (renderer)
        renderer->setDebugTextEntry("Physics objects scaled", std::to_string(objectsScaled));
}
