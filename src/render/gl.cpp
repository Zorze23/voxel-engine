#include "render/gl.hpp"

#include <cstdio>

#ifndef __EMSCRIPTEN__ // the web build uses the browser's WebGL directly

namespace vox::gl {

#define VOX_GL_DEFINE(ret, name, ...) PFN_##name name = nullptr;
VOX_GL_FUNCTIONS(VOX_GL_DEFINE)
#undef VOX_GL_DEFINE

bool loadGL(LoadProc load) {
    bool ok = true;
#define VOX_GL_LOAD(ret, name, ...)                                   \
    name = reinterpret_cast<PFN_##name>(load(#name));                 \
    if (!name) {                                                      \
        std::fprintf(stderr, "Missing OpenGL function: %s\n", #name); \
        ok = false;                                                   \
    }
    VOX_GL_FUNCTIONS(VOX_GL_LOAD)
#undef VOX_GL_LOAD
    return ok;
}

} // namespace vox::gl

#endif
