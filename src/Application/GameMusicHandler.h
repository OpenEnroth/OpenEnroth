#pragma once

#include "Library/Platform/Proxy/ProxyOpenGLContext.h"

/**
 * Keeps the music going by updating it with every frame that's drawn, loading screens included.
 */
class GameMusicHandler : private ProxyOpenGLContext {
 private:
    friend class PlatformIntrospection; // Give access to private bases.

    virtual void swapBuffers() override;
};
