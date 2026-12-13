#pragma once
// Minimal OpenGL 3.3 core function loader, written by hand instead of using
// GLAD/GLEW. Every function the engine uses is listed once in VOX_GL_FUNCTIONS;
// the macro generates the pointer declarations, definitions and loading code.
#include <cstddef>

#ifdef __EMSCRIPTEN__
// Web build: the browser provides WebGL 2 (OpenGL ES 3.0) directly, no loader needed.
#include <GLES3/gl3.h>

namespace vox::gl {
using ::GLbitfield;
using ::GLboolean;
using ::GLchar;
using ::GLenum;
using ::GLfloat;
using ::GLint;
using ::GLsizei;
using ::GLsizeiptr;
using ::GLubyte;
using ::GLuint;
using LoadProc = void* (*)(const char* name);
inline bool loadGL(LoadProc) { return true; }
} // namespace vox::gl

#define VOX_GLSL_HEADER "#version 300 es\nprecision highp float;\n"

#else // desktop OpenGL 3.3 core

#define VOX_GLSL_HEADER "#version 330 core\n"

#if defined(_WIN32) && !defined(__CYGWIN__)
#define VOX_APIENTRY __stdcall
#else
#define VOX_APIENTRY
#endif

namespace vox::gl {

using GLenum = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLfloat = float;
using GLboolean = unsigned char;
using GLbitfield = unsigned int;
using GLchar = char;
using GLubyte = unsigned char;
using GLsizeiptr = std::ptrdiff_t;

constexpr GLbitfield GL_COLOR_BUFFER_BIT = 0x00004000;
constexpr GLbitfield GL_DEPTH_BUFFER_BIT = 0x00000100;
constexpr GLenum GL_DEPTH_TEST = 0x0B71;
constexpr GLenum GL_CULL_FACE = 0x0B44;
constexpr GLenum GL_BACK = 0x0405;
constexpr GLenum GL_CCW = 0x0901;
constexpr GLenum GL_FRONT_AND_BACK = 0x0408;
constexpr GLenum GL_LINE = 0x1B01;
constexpr GLenum GL_FILL = 0x1B02;
constexpr GLenum GL_LINES = 0x0001;
constexpr GLenum GL_TRIANGLES = 0x0004;
constexpr GLenum GL_UNSIGNED_INT = 0x1405;
constexpr GLenum GL_FLOAT = 0x1406;
constexpr GLboolean GL_FALSE = 0;
constexpr GLboolean GL_TRUE = 1;
constexpr GLenum GL_ARRAY_BUFFER = 0x8892;
constexpr GLenum GL_ELEMENT_ARRAY_BUFFER = 0x8893;
constexpr GLenum GL_STATIC_DRAW = 0x88E4;
constexpr GLenum GL_DYNAMIC_DRAW = 0x88E8;
constexpr GLenum GL_FRAGMENT_SHADER = 0x8B30;
constexpr GLenum GL_VERTEX_SHADER = 0x8B31;
constexpr GLenum GL_COMPILE_STATUS = 0x8B81;
constexpr GLenum GL_LINK_STATUS = 0x8B82;
constexpr GLenum GL_RENDERER = 0x1F01;
constexpr GLenum GL_VERSION = 0x1F02;

#define VOX_GL_FUNCTIONS(X)                                                                  \
    X(void, glClearColor, GLfloat, GLfloat, GLfloat, GLfloat)                                \
    X(void, glClear, GLbitfield)                                                             \
    X(void, glEnable, GLenum)                                                                \
    X(void, glDisable, GLenum)                                                               \
    X(void, glViewport, GLint, GLint, GLsizei, GLsizei)                                      \
    X(void, glCullFace, GLenum)                                                              \
    X(void, glFrontFace, GLenum)                                                             \
    X(void, glPolygonMode, GLenum, GLenum)                                                   \
    X(void, glLineWidth, GLfloat)                                                            \
    X(void, glDrawArrays, GLenum, GLint, GLsizei)                                            \
    X(void, glDrawElements, GLenum, GLsizei, GLenum, const void*)                            \
    X(const GLubyte*, glGetString, GLenum)                                                   \
    X(void, glGenVertexArrays, GLsizei, GLuint*)                                             \
    X(void, glBindVertexArray, GLuint)                                                       \
    X(void, glDeleteVertexArrays, GLsizei, const GLuint*)                                    \
    X(void, glGenBuffers, GLsizei, GLuint*)                                                  \
    X(void, glBindBuffer, GLenum, GLuint)                                                    \
    X(void, glBufferData, GLenum, GLsizeiptr, const void*, GLenum)                           \
    X(void, glDeleteBuffers, GLsizei, const GLuint*)                                         \
    X(void, glVertexAttribPointer, GLuint, GLint, GLenum, GLboolean, GLsizei, const void*)   \
    X(void, glEnableVertexAttribArray, GLuint)                                               \
    X(GLuint, glCreateShader, GLenum)                                                        \
    X(void, glShaderSource, GLuint, GLsizei, const GLchar* const*, const GLint*)             \
    X(void, glCompileShader, GLuint)                                                         \
    X(void, glGetShaderiv, GLuint, GLenum, GLint*)                                           \
    X(void, glGetShaderInfoLog, GLuint, GLsizei, GLsizei*, GLchar*)                          \
    X(void, glDeleteShader, GLuint)                                                          \
    X(GLuint, glCreateProgram, void)                                                         \
    X(void, glAttachShader, GLuint, GLuint)                                                  \
    X(void, glLinkProgram, GLuint)                                                           \
    X(void, glGetProgramiv, GLuint, GLenum, GLint*)                                          \
    X(void, glGetProgramInfoLog, GLuint, GLsizei, GLsizei*, GLchar*)                         \
    X(void, glDeleteProgram, GLuint)                                                         \
    X(void, glUseProgram, GLuint)                                                            \
    X(GLint, glGetUniformLocation, GLuint, const GLchar*)                                    \
    X(void, glUniformMatrix4fv, GLint, GLsizei, GLboolean, const GLfloat*)                   \
    X(void, glUniform3f, GLint, GLfloat, GLfloat, GLfloat)                                   \
    X(void, glUniform1f, GLint, GLfloat)

#define VOX_GL_DECLARE(ret, name, ...)                       \
    using PFN_##name = ret(VOX_APIENTRY*)(__VA_ARGS__);      \
    extern PFN_##name name;
VOX_GL_FUNCTIONS(VOX_GL_DECLARE)
#undef VOX_GL_DECLARE

using LoadProc = void* (*)(const char* name);

// Resolves every function above. Returns false (and prints which) if any is missing.
bool loadGL(LoadProc load);

} // namespace vox::gl

#endif // __EMSCRIPTEN__
