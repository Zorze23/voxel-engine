// voxbench: headless benchmark. Prints the numbers that go on the resume.
//   usage: voxbench [radius=12] [threads=auto] [seed=1337]
#include "core/Chunk.hpp"
#include "core/Mesher.hpp"
#include "core/TerrainGenerator.hpp"
#include "core/ThreadPool.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>
#include <unordered_map>
#include <vector>

using namespace vox;
using Clock = std::chrono::steady_clock;

static double msSince(Clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

int main(int argc, char** argv) {
    const int radius = argc > 1 ? std::atoi(argv[1]) : 12;
    size_t threads = argc > 2 ? size_t(std::atoi(argv[2])) : 0;
    const uint32_t seed = argc > 3 ? uint32_t(std::strtoul(argv[3], nullptr, 10)) : 1337u;
    if (threads == 0) threads = std::max(1u, std::thread::hardware_concurrency());

    TerrainGenerator gen(seed);
    const int side = 2 * radius + 1;
    const int genSide = side + 2;

    // --- Generate (radius + 1 so every meshed chunk has neighbours) ---------
    std::unordered_map<ChunkPos, std::shared_ptr<const Chunk>, ChunkPosHash> chunks;
    auto t0 = Clock::now();
    for (int z = -radius - 1; z <= radius + 1; ++z)
        for (int x = -radius - 1; x <= radius + 1; ++x) {
            auto c = std::make_shared<Chunk>();
            c->pos = {x, z};
            gen.generate(*c);
            chunks[c->pos] = c;
        }
    const double genMs = msSince(t0);

    std::vector<Neighborhood> jobs;
    for (int z = -radius; z <= radius; ++z)
        for (int x = -radius; x <= radius; ++x) {
            Neighborhood n;
            for (int dz = -1; dz <= 1; ++dz)
                for (int dx = -1; dx <= 1; ++dx) n.chunks[dx + 1][dz + 1] = chunks.at({x + dx, z + dz});
            jobs.push_back(n);
        }

    // --- Mesh: single thread ------------------------------------------------
    size_t faces = 0, naive = 0, solid = 0, bytes = 0;
    t0 = Clock::now();
    for (const auto& n : jobs) {
        MeshData m = meshChunk(n);
        faces += m.faces;
        naive += m.naiveFaces();
        solid += m.solidBlocks;
        bytes += m.vertices.size() * sizeof(float) + m.indices.size() * sizeof(uint32_t);
    }
    const double singleMs = msSince(t0);

    // --- Mesh: thread pool --------------------------------------------------
    double multiMs;
    {
        ThreadPool pool(threads);
        std::atomic<size_t> checkFaces{0};
        t0 = Clock::now();
        for (const auto& n : jobs)
            pool.submit([&checkFaces, &n] { checkFaces += meshChunk(n).faces; });
        pool.waitIdle();
        multiMs = msSince(t0);
        if (checkFaces != faces) {
            std::fprintf(stderr, "Mismatch between single and multi-threaded meshing!\n");
            return 1;
        }
    }

    const double culledPct = 100.0 * (1.0 - double(faces) / double(naive));
    const double speedup = singleMs / multiMs;
    const size_t meshed = jobs.size();

    std::printf("=== Voxel Engine benchmark (seed %u) ===\n", seed);
    std::printf("World:            %d x %d chunks meshed (%zu), %d x %d generated\n", side, side, meshed, genSide, genSide);
    std::printf("Solid blocks:     %zu (%.1fM)\n", solid, solid / 1e6);
    std::printf("Terrain gen:      %.1f ms total, %.2f ms/chunk (1 thread)\n", genMs, genMs / (genSide * genSide));
    std::printf("Naive faces:      %zu\n", naive);
    std::printf("Faces emitted:    %zu  -> %.1f%% removed by hidden-face culling\n", faces, culledPct);
    std::printf("Triangles:        %zu\n", faces * 2);
    std::printf("GPU mesh memory:  %.1f MB\n", bytes / (1024.0 * 1024.0));
    std::printf("Meshing 1 thread: %.1f ms (%.2f ms/chunk)\n", singleMs, singleMs / meshed);
    std::printf("Meshing %zu threads: %.1f ms  -> %.1fx speedup\n", threads, multiMs, speedup);
    std::printf("\nResume numbers:\n");
    std::printf("  %zu-chunk world (%.1fM blocks), %.0f%% fewer faces, %.1fx faster meshing on %zu threads\n",
                meshed, solid / 1e6, culledPct, speedup, threads);
    return 0;
}
