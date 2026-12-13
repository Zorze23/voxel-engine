#include "render/Renderer.hpp"

namespace vox {
using namespace gl;

namespace {

const char* kVertexShader = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aColor;
uniform mat4 uViewProj;
uniform vec3 uCamPos;
out vec3 vColor;
out float vDist;
void main() {
    vColor = aColor;
    vDist = length(aPos - uCamPos);
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
)";

const char* kFragmentShader = R"(#version 330 core
in vec3 vColor;
in float vDist;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogEnd;
out vec4 FragColor;
void main() {
    float f = clamp((vDist - uFogStart) / (uFogEnd - uFogStart), 0.0, 1.0);
    // Gamma-correct output so AO gradients look smooth.
    vec3 c = pow(mix(vColor, uFogColor, f), vec3(1.0 / 1.15));
    FragColor = vec4(c, 1.0);
}
)";

void setupVertexLayout() {
    const GLsizei stride = kFloatsPerVertex * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(0));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
}

} // namespace

void Renderer::init() {
    shader_.build(kVertexShader, kFragmentShader);
    glGenVertexArrays(1, &lineVao_);
    glGenBuffers(1, &lineVbo_);
    glBindVertexArray(lineVao_);
    glBindBuffer(GL_ARRAY_BUFFER, lineVbo_);
    setupVertexLayout();
    glBindVertexArray(0);
}

void Renderer::shutdown() {
    for (auto& [pos, c] : chunks_) {
        glDeleteVertexArrays(1, &c.vao);
        glDeleteBuffers(1, &c.vbo);
        glDeleteBuffers(1, &c.ebo);
    }
    chunks_.clear();
    glDeleteVertexArrays(1, &lineVao_);
    glDeleteBuffers(1, &lineVbo_);
}

void Renderer::uploadChunk(const MeshResult& r) {
    GpuChunk& c = chunks_[r.pos];
    if (c.vao == 0) {
        glGenVertexArrays(1, &c.vao);
        glGenBuffers(1, &c.vbo);
        glGenBuffers(1, &c.ebo);
        glBindVertexArray(c.vao);
        glBindBuffer(GL_ARRAY_BUFFER, c.vbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, c.ebo);
        setupVertexLayout();
    } else {
        glBindVertexArray(c.vao);
        glBindBuffer(GL_ARRAY_BUFFER, c.vbo);
    }
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(r.mesh.vertices.size() * sizeof(float)),
                 r.mesh.vertices.data(), GL_STATIC_DRAW);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(r.mesh.indices.size() * sizeof(uint32_t)),
                 r.mesh.indices.data(), GL_STATIC_DRAW);
    glBindVertexArray(0);

    totalFaces_ -= c.faces;
    totalNaive_ -= c.naive;
    c.indexCount = GLsizei(r.mesh.indices.size());
    c.faces = r.mesh.faces;
    c.naive = r.mesh.naiveFaces();
    totalFaces_ += c.faces;
    totalNaive_ += c.naive;
}

void Renderer::removeChunk(ChunkPos p) {
    auto it = chunks_.find(p);
    if (it == chunks_.end()) return;
    glDeleteVertexArrays(1, &it->second.vao);
    glDeleteBuffers(1, &it->second.vbo);
    glDeleteBuffers(1, &it->second.ebo);
    totalFaces_ -= it->second.faces;
    totalNaive_ -= it->second.naive;
    chunks_.erase(it);
}

FrameStats Renderer::drawWorld(const Mat4& viewProj, const Vec3& camPos, const Fog& fog) {
    FrameStats stats;
    const Frustum frustum = Frustum::fromMatrix(viewProj);

    shader_.use();
    shader_.setMat4("uViewProj", viewProj);
    shader_.setVec3("uCamPos", camPos);
    shader_.setVec3("uFogColor", fog.color);
    shader_.setFloat("uFogStart", fog.start);
    shader_.setFloat("uFogEnd", fog.end);

    for (const auto& [pos, c] : chunks_) {
        if (c.indexCount == 0) continue;
        const Vec3 mn{float(pos.x * CX), 0.0f, float(pos.z * CZ)};
        const Vec3 mx{mn.x + CX, float(CY), mn.z + CZ};
        if (!frustum.intersectsAabb(mn, mx)) {
            ++stats.chunksCulled;
            continue;
        }
        glBindVertexArray(c.vao);
        glDrawElements(GL_TRIANGLES, c.indexCount, GL_UNSIGNED_INT, nullptr);
        ++stats.chunksDrawn;
        ++stats.drawCalls;
        stats.facesDrawn += c.faces;
    }
    glBindVertexArray(0);
    return stats;
}

void Renderer::drawLines(const std::vector<float>& verts, const Mat4& viewProj, bool depthTest) {
    if (verts.empty()) return;
    if (!depthTest) glDisable(GL_DEPTH_TEST);
    shader_.use();
    shader_.setMat4("uViewProj", viewProj);
    shader_.setVec3("uCamPos", Vec3{});
    shader_.setFloat("uFogStart", 1e9f); // no fog on overlays
    shader_.setFloat("uFogEnd", 2e9f);
    glBindVertexArray(lineVao_);
    glBindBuffer(GL_ARRAY_BUFFER, lineVbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(verts.size() * sizeof(float)), verts.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINES, 0, GLsizei(verts.size() / kFloatsPerVertex));
    glBindVertexArray(0);
    if (!depthTest) glEnable(GL_DEPTH_TEST);
}

} // namespace vox
