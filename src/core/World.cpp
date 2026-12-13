#include "core/World.hpp"

#include <algorithm>
#include <cmath>

namespace vox {

World::World(uint32_t seed, int renderRadius, size_t threads)
    : gen_(seed), radius_(renderRadius), pool_(threads) {
    const int r = radius_ + 1;
    for (int dz = -r; dz <= r; ++dz)
        for (int dx = -r; dx <= r; ++dx) offsets_.emplace_back(dx, dz);
    std::sort(offsets_.begin(), offsets_.end(), [](auto a, auto b) {
        return a.first * a.first + a.second * a.second < b.first * b.first + b.second * b.second;
    });
}

void World::update(float camX, float camZ) {
    const ChunkPos center{floorDiv(int(std::floor(camX)), CX), floorDiv(int(std::floor(camZ)), CZ)};

    // 0. On the web build jobs run here, a few milliseconds per frame (no-op on desktop).
    pool_.pump(6.0);

    // 1. Collect finished background work.
    std::vector<std::shared_ptr<Chunk>> gens;
    std::vector<MeshResult> meshes;
    {
        std::lock_guard<std::mutex> lock(doneMutex_);
        gens.swap(genDone_);
        meshes.swap(meshDone_);
    }
    for (auto& c : gens) {
        genPending_.erase(c->pos);
        if (chebyshev(c->pos, center) > radius_ + 2) continue; // player moved away
        const ChunkPos p = c->pos;
        Entry e;
        e.chunk = std::move(c);
        e.version = nextVersion_++;
        chunks_[p] = std::move(e);
    }
    for (auto& m : meshes) {
        auto it = chunks_.find(m.pos);
        if (it == chunks_.end()) continue;           // unloaded meanwhile
        it->second.meshPending = false;
        if (m.version != it->second.version) continue; // stale (chunk edited since)
        it->second.meshed = true;
        ready_.push_back(std::move(m));
    }

    // 2. Unload far chunks.
    for (auto it = chunks_.begin(); it != chunks_.end();) {
        if (chebyshev(it->first, center) > radius_ + 2) {
            const ChunkPos p = it->first;
            unloaded_.push_back(p);
            ready_.erase(std::remove_if(ready_.begin(), ready_.end(),
                                        [&](const MeshResult& r) { return r.pos == p; }),
                         ready_.end());
            it = chunks_.erase(it);
        } else {
            ++it;
        }
    }

    // 3. Schedule generation (radius + 1) and meshing (radius), nearest first.
    for (const auto& [dx, dz] : offsets_) {
        const ChunkPos p{center.x + dx, center.z + dz};
        if (!chunks_.count(p) && !genPending_.count(p)) {
            genPending_.insert(p);
            pool_.submit([this, p] {
                auto c = std::make_shared<Chunk>();
                c->pos = p;
                gen_.generate(*c);
                std::lock_guard<std::mutex> lock(doneMutex_);
                genDone_.push_back(std::move(c));
            });
        }
    }
    for (const auto& [dx, dz] : offsets_) {
        if (std::max(std::abs(dx), std::abs(dz)) > radius_) continue;
        const ChunkPos p{center.x + dx, center.z + dz};
        auto it = chunks_.find(p);
        if (it == chunks_.end()) continue;
        Entry& e = it->second;
        if (!e.meshed && !e.meshPending && neighborsLoaded(p)) scheduleMesh(p, e);
    }
}

bool World::neighborsLoaded(ChunkPos p) const {
    for (int dz = -1; dz <= 1; ++dz)
        for (int dx = -1; dx <= 1; ++dx)
            if (!chunks_.count({p.x + dx, p.z + dz})) return false;
    return true;
}

void World::scheduleMesh(ChunkPos p, Entry& e) {
    Neighborhood n;
    for (int dz = -1; dz <= 1; ++dz)
        for (int dx = -1; dx <= 1; ++dx) n.chunks[dx + 1][dz + 1] = chunks_.at({p.x + dx, p.z + dz}).chunk;

    e.meshPending = true;
    const uint64_t version = e.version;
    pool_.submit([this, n, p, version] {
        MeshResult r{p, meshChunk(n), version};
        std::lock_guard<std::mutex> lock(doneMutex_);
        meshDone_.push_back(std::move(r));
    });
}

void World::invalidate(ChunkPos p) {
    auto it = chunks_.find(p);
    if (it == chunks_.end()) return;
    it->second.version = nextVersion_++;
    it->second.meshed = false;
    if (neighborsLoaded(p)) scheduleMesh(p, it->second);
}

std::vector<MeshResult> World::takeReadyMeshes(size_t maxCount) {
    std::vector<MeshResult> out;
    while (!ready_.empty() && out.size() < maxCount) {
        out.push_back(std::move(ready_.front()));
        ready_.pop_front();
    }
    return out;
}

std::vector<ChunkPos> World::takeUnloaded() {
    std::vector<ChunkPos> out;
    out.swap(unloaded_);
    return out;
}

Block World::getBlock(int wx, int wy, int wz) const {
    if (wy < 0 || wy >= CY) return Block::Air;
    auto it = chunks_.find({floorDiv(wx, CX), floorDiv(wz, CZ)});
    if (it == chunks_.end()) return Block::Air;
    return it->second.chunk->get(floorMod(wx, CX), wy, floorMod(wz, CZ));
}

bool World::setBlock(int wx, int wy, int wz, Block b) {
    if (wy < 0 || wy >= CY) return false;
    const ChunkPos cp{floorDiv(wx, CX), floorDiv(wz, CZ)};
    auto it = chunks_.find(cp);
    if (it == chunks_.end()) return false;

    const int lx = floorMod(wx, CX), lz = floorMod(wz, CZ);
    if (it->second.chunk->get(lx, wy, lz) == b) return false;

    // Copy-on-write: background mesh jobs may still be reading the old chunk.
    auto copy = std::make_shared<Chunk>(*it->second.chunk);
    copy->set(lx, wy, lz, b);
    it->second.chunk = std::move(copy);

    // Remesh this chunk, plus any neighbour that shares the edited border/corner.
    for (int dz = -1; dz <= 1; ++dz)
        for (int dx = -1; dx <= 1; ++dx) {
            if ((dx == -1 && lx != 0) || (dx == 1 && lx != CX - 1)) continue;
            if ((dz == -1 && lz != 0) || (dz == 1 && lz != CZ - 1)) continue;
            invalidate({cp.x + dx, cp.z + dz});
        }
    return true;
}

} // namespace vox
