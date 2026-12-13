#include "render/Shader.hpp"

#include <stdexcept>
#include <string>

namespace vox {
using namespace gl;

namespace {
GLuint compile(GLenum type, const char* body) {
    // Prepend the right #version line: GLSL 330 on desktop, GLSL ES 300 on the web.
    const std::string full = std::string(VOX_GLSL_HEADER) + body;
    const char* src = full.c_str();
    const GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        glDeleteShader(s);
        throw std::runtime_error(std::string("Shader compile error:\n") + log);
    }
    return s;
}
} // namespace

Shader::~Shader() {
    if (program_) glDeleteProgram(program_);
}

void Shader::build(const char* vertexSrc, const char* fragmentSrc) {
    const GLuint vs = compile(GL_VERTEX_SHADER, vertexSrc);
    const GLuint fs = compile(GL_FRAGMENT_SHADER, fragmentSrc);
    program_ = glCreateProgram();
    glAttachShader(program_, vs);
    glAttachShader(program_, fs);
    glLinkProgram(program_);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(program_, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(program_, sizeof(log), nullptr, log);
        throw std::runtime_error(std::string("Shader link error:\n") + log);
    }
}

void Shader::use() const { glUseProgram(program_); }

void Shader::setMat4(const char* name, const Mat4& m) const {
    glUniformMatrix4fv(glGetUniformLocation(program_, name), 1, GL_FALSE, m.m);
}
void Shader::setVec3(const char* name, const Vec3& v) const {
    glUniform3f(glGetUniformLocation(program_, name), v.x, v.y, v.z);
}
void Shader::setFloat(const char* name, float f) const {
    glUniform1f(glGetUniformLocation(program_, name), f);
}

} // namespace vox
