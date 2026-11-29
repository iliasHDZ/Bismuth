#include "Geode/cocos/CCDirector.h"
#include <Geode/platform/cplatform.h>
#ifdef GEODE_IS_ANDROID
#include "Geode/cocos/platform/android/CCGL.h"
#else
#include "Geode/cocos/platform/win32/CCGL.h"
#endif
#include "Renderer.hpp"
#include <Geode/binding/Standalones.hpp>
#include <cstddef>

using namespace geode::prelude;

DifferenceMode::~DifferenceMode() {
    destroyFramebuffers();
}

void DifferenceMode::drawSceneHook() {
#ifdef GEODE_IS_ANDROID
    // getWindowedSize only exists on Windows; the frame size is the
    // equivalent pixel size on Android (used to size framebuffers).
    auto currentSize = CCDirector::get()->getOpenGLView()->getFrameSize();
#else
    auto currentSize = CCDirector::get()->getOpenGLView()->getWindowedSize();
#endif

    if (lastSize != currentSize) {
        prepare(currentSize.width, currentSize.height);
        lastSize = currentSize;
    }

    bool prevEnabled = renderer.isEnabled();

    renderer.setEnabled(false);
    glBindFramebuffer(GL_FRAMEBUFFER, vanillaFramebuffer);
    glClear(GL_COLOR_BUFFER_BIT);
    kmGLPushMatrix();
    CCDirector::get()->getRunningScene()->visit();
    kmGLPopMatrix();

    if (!Renderer::get())
        return;
    
    renderer.setEnabled(true);
    glBindFramebuffer(GL_FRAMEBUFFER, bismuthFramebuffer);
    glClear(GL_COLOR_BUFFER_BIT);
    kmGLPushMatrix();
    CCDirector::get()->getRunningScene()->visit();
    kmGLPopMatrix();

    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    if (!Renderer::get())
        return;

    storeVAO();

    shader->use();
    shader->setTexture(shader->location("u_vanillaFrame"), 0, vanillaTexture);
    shader->setTexture(shader->location("u_bismuthFrame"), 1, bismuthTexture);
    shader->setFloat("u_intensity", intensity);
    shader->setFloat("u_backdropIntensity", backdropIntensity);

    ccGLBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    drawFullscreenQuad();

    restoreVAO();

    CCDirector::get()->getOpenGLView()->swapBuffers();
}

static u32 createFramebufferTexture(u32 width, u32 height) {
    u32 texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_MIRRORED_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_MIRRORED_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return texture;
}

static u32 createColorFramebuffer(u32 colorTextureAttachment) {
    u32 fb;
    glGenFramebuffers(1, &fb);
    glBindFramebuffer(GL_FRAMEBUFFER, fb);
    glBindTexture(GL_TEXTURE_2D, colorTextureAttachment);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTextureAttachment, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return fb;
}

void DifferenceMode::prepare(u32 width, u32 height) {
    destroyFramebuffers();

    vanillaTexture     = createFramebufferTexture(width, height);
    vanillaFramebuffer = createColorFramebuffer(vanillaTexture);
    bismuthTexture     = createFramebufferTexture(width, height);
    bismuthFramebuffer = createColorFramebuffer(bismuthTexture);

    if (!shader)
        shader = Shader::create("fullscreen.vert", "differenceMode.frag");
}

void DifferenceMode::destroyFramebuffers() {
    if (vanillaFramebuffer) glDeleteFramebuffers(1, &vanillaFramebuffer);
    if (bismuthFramebuffer) glDeleteFramebuffers(1, &bismuthFramebuffer);
    if (vanillaTexture) glDeleteTextures(1, &vanillaTexture);
    if (bismuthTexture) glDeleteTextures(1, &bismuthTexture);
    vanillaFramebuffer = 0;
    bismuthFramebuffer = 0;
    vanillaTexture = 0;
    bismuthTexture = 0;
}

#include <Geode/modify/CCDirector.hpp>
class $modify(DifferenceModeCCDirector, CCDirector) {
    void drawScene() {
        DifferenceMode* diffMode = nullptr;
        auto renderer = Renderer::get();
        if (renderer)
            diffMode = renderer->getDifferenceMode();

        if (!diffMode) {
            CCDirector::drawScene();
            return;
        }

        calculateDeltaTime();
        if (!m_bPaused)
            m_pScheduler->update(m_fDeltaTime);
        if (m_pNextScene)
            setNextScene();
        m_uTotalFrames++;

        auto oldDT = m_fDeltaTime;
        m_fDeltaTime = 0.0f;
        diffMode->drawSceneHook();
        m_fDeltaTime = oldDT;
    }
};
