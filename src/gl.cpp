#define GLAD_API_CALL
#include "gl.hpp"

#ifdef GEODE_IS_ANDROID
#include <EGL/egl.h>
#endif

struct CastableFuncPtr {
    void* ptr;

    template <typename T>
    operator T() {
        return (T)ptr;
    }
};

static bool loaded = false;

inline void* glGetProcAddressRaw(const char* name) {
#ifdef GEODE_IS_WINDOWS
    return (void*)wglGetProcAddress(name);
#elif defined(GEODE_IS_ANDROID)
    return (void*)eglGetProcAddress(name);
#else
    return nullptr;
#endif
}

inline CastableFuncPtr glGetProcAddress(const char* name) {
    return (CastableFuncPtr)glGetProcAddressRaw(name);
}

bool hasLoadedNewerOpenGLFunctions() {
    return loaded;
}

void loadNewerOpenGLFunctions() {
    glMultiDrawElementsIndirect = glGetProcAddress("glMultiDrawElementsIndirect");
    glMultiDrawArraysIndirect = glGetProcAddress("glMultiDrawArraysIndirect");
    glDispatchCompute = glGetProcAddress("glDispatchCompute");
    glSpecializeShader = glGetProcAddress("glSpecializeShader");
    glGetProgramResourceIndex = glGetProcAddress("glGetProgramResourceIndex");
    glShaderStorageBlockBinding = glGetProcAddress("glShaderStorageBlockBinding");

#ifdef GEODE_IS_ANDROID
    // GLES 3.x entry points (see gl.hpp). All core in ES 3.0 / 3.1,
    // except the two noted fallbacks below.
    glBindBufferBase = glGetProcAddress("glBindBufferBase");
    glBindBufferRange = glGetProcAddress("glBindBufferRange");
    glMapBufferRange = glGetProcAddress("glMapBufferRange");
    glFlushMappedBufferRange = glGetProcAddress("glFlushMappedBufferRange");
    glGetInteger64v = glGetProcAddress("glGetInteger64v");
    glGetUniformBlockIndex = glGetProcAddress("glGetUniformBlockIndex");
    glUniformBlockBinding = glGetProcAddress("glUniformBlockBinding");
    glUniform1ui = glGetProcAddress("glUniform1ui");
    glGenQueries = glGetProcAddress("glGenQueries");
    glDeleteQueries = glGetProcAddress("glDeleteQueries");
    glBeginQuery = glGetProcAddress("glBeginQuery");
    glEndQuery = glGetProcAddress("glEndQuery");

    // Not core in GLES; only the EXT_disjoint_timer_query variant exists.
    glGetQueryObjecti64v = glGetProcAddress("glGetQueryObjecti64v");
    if (!glGetQueryObjecti64v)
        glGetQueryObjecti64v = glGetProcAddress("glGetQueryObjecti64vEXT");

    // Not core in GLES; only GL_EXT_multi_draw_indirect (...EXT) exists.
    if (!glMultiDrawElementsIndirect)
        glMultiDrawElementsIndirect = glGetProcAddress("glMultiDrawElementsIndirectEXT");
    if (!glMultiDrawArraysIndirect)
        glMultiDrawArraysIndirect = glGetProcAddress("glMultiDrawArraysIndirectEXT");
#endif

    loaded = true;
}

static int storedVAO;

void storeVAO() {
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &storedVAO);
}

void restoreVAO() {
    glBindVertexArray(storedVAO);
}
