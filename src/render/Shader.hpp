#pragma once
#include "core/Math.hpp"
#include "render/gl.hpp"

namespace vox {

class Shader {
public:
    Shader() = default;
    ~Shader();
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    // Compiles and links (the #version line is added automatically); throws std::runtime_error with the GL log on failure.
    void build(const char* vertexSrc, const char* fragmentSrc);

    void use() const;
    void setMat4(const char* name, const Mat4& m) const;
    void setVec3(const char* name, const Vec3& v) const;
    void setFloat(const char* name, float f) const;

private:
    gl::GLuint program_ = 0;
};

} // namespace vox
