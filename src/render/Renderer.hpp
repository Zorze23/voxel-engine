#pragma once
#include "core/Chunk.hpp"
#include "core/Math.hpp"
#include "core/World.hpp"
#include "render/Shader.hpp"
#include "render/gl.hpp"

#include <cstddef>
#include <unordered_map>
#include <vector>

namespace vox {

struct FrameStats {
    int chunksDrawn = 0;
    int chunksCulled = 0;
    int drawCalls = 0;
    size_t facesDrawn = 0;
};

struct Fog {
    Vec3 color;
    float start;
    float end;
};

// Owns GPU buffers for chunk meshes and draws them with frustum culling.
class Renderer {
public:
    void init();
    void shutdown();

    void uploadChunk(const MeshResult& r);
    void removeChunk(ChunkPos p);

    FrameStats drawWorld(const Mat4& viewProj, const Vec3& camPos, const Fog& fog);

    // Draws GL_LINES from interleaved xyz+rgb floats (block outline, crosshair).
    void drawLines(const std::vector<float>& verts, const Mat4& viewProj, bool depthTest);

    size_t gpuChunks() const { return chunks_.size(); }
    size_t totalFaces() const { return totalFaces_; }
    size_t totalNaiveFaces() const { return totalNaive_; }

private:
    struct GpuChunk {
        gl::GLuint vao = 0, vbo = 0, ebo = 0;
        gl::GLsizei indexCount = 0;
        size_t faces = 0, naive = 0;
    };

    std::unordered_map<ChunkPos, GpuChunk, ChunkPosHash> chunks_;
    Shader shader_;
    gl::GLuint lineVao_ = 0, lineVbo_ = 0;
    size_t totalFaces_ = 0, totalNaive_ = 0;
};

} // namespace vox
