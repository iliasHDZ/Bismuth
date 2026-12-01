#include <Geode/Enums.hpp>
#include <Geode/Geode.hpp>
#include <Geode/binding/EffectGameObject.hpp>
#include "PlayLayer.hpp"
#include <ObjectUtils.hpp>
#include "GJBaseGameLayer.hpp"
#include <renderer/Renderer.hpp>

#define COLOR_BG  1000
#define COLOR_P1  1005
#define COLOR_P2  1006
#define COLOR_LBG 1007

#define OBJECT_BREAKABLE_BLOCK 143

using namespace geode::prelude;

void decomp_PlayLayer::optimized_updateVisibility(float dt) {
    if (shouldDebugDraw())
        preUpdateVisibility(dt);
    else
        ((decomp_GJBaseGameLayer*)this)->optimized_preUpdateVisibility(dt);

    m_effectManager->processColors();
    m_effectManager->calculateLightBGColor(m_effectManager->activeColorForIndex(COLOR_P1));

    float audioScale;
    if (m_skipAudioStep)
        audioScale = FMODAudioEngine::sharedEngine()->getMeteringValue();
    else
        audioScale = m_audioEffectsLayer->m_audioScale;
    
    if (m_isSilent || (m_isPracticeMode && !m_practiceMusicSync))
        audioScale = 0.5;

    Renderer::get()->audioScale = audioScale;

    m_player1->m_audioScale = audioScale;
    m_player2->m_audioScale = audioScale;

    // TODO: Cull checkpoints and end portal!

    for (auto checkpoint : CCArrayExt<CheckpointObject*, false>(m_checkpointArray))
        checkpoint->getObject()->activateObject();

    if (m_endPortal)
        m_endPortal->activateObject();

    if (shouldDebugDraw()) {
        for (int index = 0; index < m_activeObjectsCount; index++) {
            GameObject* object = m_activeObjects[index];
            if (object->m_objectType != GameObjectType::Decoration) {
                object->activateObject();
                object->setOpacity(0);
            }
        }
        updateDebugDraw();
    }
}

void decomp_PlayLayer::decomp_applyEnterEffect(GameObject* object, int enterType, bool isRight) {
    float& enterAngle = object->m_unk3D8;

    CCPoint position = m_enterEffectPosition;

    float distance;
    if (isRight)
        distance = m_gameState.m_cameraLastPosition.x + m_cameraWidth - position.x;
    else
        distance = position.x - m_gameState.m_cameraLastPosition.x;

    float progress = clampf(distance / 70.f, 0.f, 1.f);
    bool finished = object->m_ignoreEnter || progress == 1.f;
    short& activeType = isRight ? object->m_enterType : object->m_exitType;
    bool canScale = !object->m_usesAudioScale || object->m_hasNoAudioScale;

    if (activeType != -1 && !(enterType == -14 && activeType != -14)) {
        if (finished) {
            object->m_unk3E8 = true;
            activeType = -1;
        }
    } else {
        if (finished) {
            if (object->getPosition() != m_enterEffectPosition)
                object->setPosition(m_enterEffectPosition);

            if (object->m_unk3E8) {
                object->m_unk3E8 = false;
                if (canScale) {
                    object->setRScaleX(1.f);
                    object->setRScaleY(1.f);
                }
            }
            return;
        }

        activeType = enterType;

        switch (enterType) {
            case -13:
            case -12: {
                CCSize winSize = CCDirector::sharedDirector()->getWinSize();
                bool above = m_enterEffectPosition.y > m_gameState.m_cameraLastPosition.y + winSize.height * 0.5f;
                enterAngle = above ? 180.f : 0.f;
                if (enterType == -13)
                    enterAngle += 180.f;
                break;
            }
            case -11:
                enterAngle = ((float)rand() / 32767.f * 2.f - 1.f) * 180.f;
                break;
            case -10:
            case -9: {
                CCSize winSize = CCDirector::sharedDirector()->getWinSize();
                bool above = m_enterEffectPosition.y > m_gameState.m_cameraLastPosition.y + winSize.height * 0.5f;
                if (enterType == -10)
                    enterAngle = above ? -135.f : -45.f;
                else
                    enterAngle = above ?  135.f :  45.f;
                break;
            }
            default:
                break;
        }
    }

    float offset = (1.f - progress) * 100.f;

    switch (activeType) {
        case -13: case -12: case -11: case -10: case -9: {
            CCPoint dir = ccpForAngle(CC_DEGREES_TO_RADIANS(enterAngle - 90.f));
            object->setPosition(m_enterEffectPosition + CCPoint(dir.x * offset, dir.y * offset));
            break;
        }
        case -8: object->setPosition(m_enterEffectPosition + CCPoint( offset, 0.f)); break;
        case -7: object->setPosition(m_enterEffectPosition + CCPoint(-offset, 0.f)); break;
        case -6: object->setPosition(m_enterEffectPosition + CCPoint(0.f, -offset)); break;
        case -5: object->setPosition(m_enterEffectPosition + CCPoint(0.f,  offset)); break;

        case -4: {
            if (canScale) {
                float scale = (1.f - progress) * 0.75f + 1.f;
                object->setRScaleX(scale);
                object->setRScaleY(scale);
            }
            object->setPosition(m_enterEffectPosition);
            goto checkEnd;
        }
        case -3: {
            if (canScale) {
                object->setRScaleX(progress);
                object->setRScaleY(progress);
            }
            object->setPosition(m_enterEffectPosition);
            goto checkEnd;
        }

        default:
            object->setPosition(m_enterEffectPosition);
            break;
    }

    if (canScale) {
        object->setRScaleX(1.f);
        object->setRScaleY(1.f);
    }

checkEnd:
    if (progress == 0.f) {
        object->m_unk3E8 = true;
        activeType = -1;
    }
}
