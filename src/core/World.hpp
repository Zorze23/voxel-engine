#pragma once
#include "core/Chunk.hpp"
#include "core/Mesher.hpp"
#include "core/TerrainGenerator.hpp"
#include "core/ThreadPool.hpp"

#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace vox {

struct MeshResult {
    ChunkPos pos;
    MeshData mesh;
    uint64_t version = 0;
};

// Owns all loaded chunks and streams them around the player:
//   1. chunks within (radius + 1) are generated on worker threads
//   2. chunks within radius whose 8 neighbours exist are meshed on worker threads
//   3. finished meshes are handed to the renderer; far chunks are unloaded
// All public methods are called from the main thread only.
class World {
public:
    World(uint32_t seed, int renderRadius, size_t threads = 0);

    // Call once per frame with the camera position.
    void update(float camX, float camZ);

    // Finished meshes ready for GPU upload (at most maxCount per call).
    std::vector<MeshResult> takeReadyMeshes(size_t maxCount);

    // Chunks that were unloaded since last call; the renderer should free them.
    std::vector<ChunkPos> takeUnloaded();

    Block getBlock(int wx, int wy, int wz) const;
    bool setBlock(int wx, int wy, int wz, Block b); // false if chunk not loaded / no change

    int heightAt(int wx, int wz) const { return gen_.heightAt(wx, wz); }
    int renderRadius() const { return radius_; }
    size_t loadedChunks() const { return chunks_.size(); }
    size_t workerThreads() const { return pool_.size(); }
    size_t pendingJobs() { return pool_.pending(); }

    // Test/benchmark helper: block until all background jobs have finished.
    void waitIdle() { pool_.waitIdle(); }

private:
    struct Entry {
        std::shared_ptr<const Chunk> chunk;
        uint64_t version = 0;    // bumped whenever this chunk's mesh becomes outdated
        bool meshPending = false;
        bool meshed = false;
    };

    bool neighborsLoaded(ChunkPos p) const;
    void scheduleMesh(ChunkPos p, Entry& e);
    void invalidate(ChunkPos p);

    TerrainGenerator gen_;
    int radius_;
    std::vector<std::pair<int, int>> offsets_; // (dx, dz) sorted nearest-first

    std::unordered_map<ChunkPos, Entry, ChunkPosHash> chunks_;
    std::unordered_set<ChunkPos, ChunkPosHash> genPending_;
    uint64_t nextVersion_ = 1;

    // Results produced by worker threads, guarded by doneMutex_.
    std::mutex doneMutex_;
    std::vector<std::shared_ptr<Chunk>> genDone_;
    std::vector<MeshResult> meshDone_;

    std::deque<MeshResult> ready_;
    std::vector<ChunkPos> unloaded_;

    ThreadPool pool_; // declared last: destroyed first, so no job outlives the data above
};

} // namespace vox
