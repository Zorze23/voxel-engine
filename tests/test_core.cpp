#include <gtest/gtest.h>

#include "core/Chunk.hpp"
#include "core/Math.hpp"
#include "core/Mesher.hpp"
#include "core/Noise.hpp"
#include "core/Raycast.hpp"
#include "core/TerrainGenerator.hpp"
#include "core/World.hpp"

#include <algorithm>
#include <memory>

using namespace vox;

namespace {

// A neighbourhood where every chunk is empty except what the test sets.
struct TestHood {
    std::shared_ptr<Chunk> c[3][3];
    TestHood() {
        for (int x = 0; x < 3; ++x)
            for (int z = 0; z < 3; ++z) {
                c[x][z] = std::make_shared<Chunk>();
                c[x][z]->pos = {x - 1, z - 1};
            }
    }
    Neighborhood view() const {
        Neighborhood n;
        for (int x = 0; x < 3; ++x)
            for (int z = 0; z < 3; ++z) n.chunks[x][z] = c[x][z];
        return n;
    }
    Chunk& center() { return *c[1][1]; }
};

} // namespace

TEST(Coordinates, FloorDivAndModHandleNegatives) {
    EXPECT_EQ(floorDiv(0, 16), 0);
    EXPECT_EQ(floorDiv(15, 16), 0);
    EXPECT_EQ(floorDiv(16, 16), 1);
    EXPECT_EQ(floorDiv(-1, 16), -1);
    EXPECT_EQ(floorDiv(-16, 16), -1);
    EXPECT_EQ(floorDiv(-17, 16), -2);
    EXPECT_EQ(floorMod(-1, 16), 15);
    EXPECT_EQ(floorMod(-16, 16), 0);
    EXPECT_EQ(floorMod(17, 16), 1);
}

TEST(Noise, IsDeterministicAndBounded) {
    Perlin a(42), b(42), c(7);
    bool anyDifferent = false;
    for (int i = 0; i < 1000; ++i) {
        const float x = i * 0.137f, y = i * 0.071f;
        const float va = a.fbm2(x, y, 5);
        EXPECT_EQ(va, b.fbm2(x, y, 5));
        EXPECT_GE(va, -1.0f);
        EXPECT_LE(va, 1.0f);
        if (va != c.fbm2(x, y, 5)) anyDifferent = true;
    }
    EXPECT_TRUE(anyDifferent) << "different seeds should give different terrain";
}

TEST(Terrain, ColumnsAreFilledUpToHeight) {
    TerrainGenerator gen(1337);
    Chunk chunk;
    chunk.pos = {3, -2};
    gen.generate(chunk);
    for (int z = 0; z < CZ; ++z)
        for (int x = 0; x < CX; ++x) {
            const int h = gen.heightAt(3 * CX + x, -2 * CZ + z);
            EXPECT_TRUE(isSolid(chunk.get(x, 0, z)));
            EXPECT_TRUE(isSolid(chunk.get(x, h, z)));
            EXPECT_NE(chunk.get(x, h, z), Block::Air);
        }
}

TEST(Mesher, SingleBlockHasSixFaces) {
    TestHood h;
    h.center().set(5, 60, 5, Block::Stone);
    const MeshData m = meshChunk(h.view());
    EXPECT_EQ(m.faces, 6u);
    EXPECT_EQ(m.vertices.size(), 6u * 4u * kFloatsPerVertex);
    EXPECT_EQ(m.indices.size(), 6u * 6u);
    EXPECT_EQ(m.naiveFaces(), 6u);
}

TEST(Mesher, SharedFaceBetweenNeighboursIsCulled) {
    TestHood h;
    h.center().set(5, 60, 5, Block::Stone);
    h.center().set(6, 60, 5, Block::Stone);
    const MeshData m = meshChunk(h.view());
    EXPECT_EQ(m.faces, 10u);       // 12 - the 2 touching faces
    EXPECT_EQ(m.naiveFaces(), 12u);
}

TEST(Mesher, CullsAcrossChunkBorders) {
    TestHood h;
    h.center().set(CX - 1, 60, 5, Block::Stone); // east edge of center chunk
    h.c[2][1]->set(0, 60, 5, Block::Stone);      // west edge of +X neighbour
    const MeshData m = meshChunk(h.view());
    EXPECT_EQ(m.faces, 5u); // the +X face is hidden by the neighbour chunk
}

TEST(Mesher, BlockOnFloorHasNoBottomFace) {
    TestHood h;
    h.center().set(5, 0, 5, Block::Stone); // y = 0 sits on the world floor
    EXPECT_EQ(meshChunk(h.view()).faces, 5u);
}

TEST(Mesher, SolidSlabOnlyEmitsSurface) {
    TestHood h;
    for (auto& row : h.c)
        for (auto& c : row)
            for (int z = 0; z < CZ; ++z)
                for (int x = 0; x < CX; ++x)
                    for (int y = 0; y < 10; ++y) c->set(x, y, z, Block::Stone);
    const MeshData m = meshChunk(h.view());
    EXPECT_EQ(m.faces, size_t(CX * CZ)); // only the top layer is visible
    EXPECT_EQ(m.naiveFaces(), size_t(CX * CZ * 10 * 6));
}

TEST(Mesher, AmbientOcclusionDarkensCornerVertices) {
    TestHood h;
    h.center().set(5, 60, 5, Block::Stone);
    const MeshData open = meshChunk(h.view());
    h.center().set(6, 61, 5, Block::Stone); // block diagonally above, shades the top face
    const MeshData shaded = meshChunk(h.view());

    // The original block is meshed first (lower y); its faces come out in the
    // order +X, -X, +Y, ... so the top (+Y) face is vertices 8..11.
    auto minTopBrightness = [](const MeshData& m) {
        float mn = 1e9f;
        for (size_t v = 8; v < 12; ++v) {
            EXPECT_EQ(m.vertices[v * kFloatsPerVertex + 1], 61.0f); // really the top face
            mn = std::min(mn, m.vertices[v * kFloatsPerVertex + 3]);
        }
        return mn;
    };
    EXPECT_LT(minTopBrightness(shaded), minTopBrightness(open));
}

TEST(Raycast, HitsFirstSolidBlockAndReportsPlacementCell) {
    auto solid = [](int x, int y, int z) { return x == 5 && y == 0 && z == 0; };
    const auto hit = raycastVoxels({0.5f, 0.5f, 0.5f}, {1, 0, 0}, 10.0f, solid);
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->x, 5);
    EXPECT_EQ(hit->prevX, 4);
    EXPECT_EQ(hit->prevY, 0);
    EXPECT_NEAR(hit->distance, 4.5f, 1e-4f);
}

TEST(Raycast, MissesBeyondMaxDistance) {
    auto solid = [](int x, int, int) { return x == 20; };
    EXPECT_FALSE(raycastVoxels({0.5f, 0.5f, 0.5f}, {1, 0, 0}, 8.0f, solid).has_value());
}

TEST(Raycast, WorksWithNegativeDirections) {
    auto solid = [](int x, int y, int z) { return x == -3 && y == -2 && z == 0; };
    const auto hit = raycastVoxels({0.5f, 0.5f, 0.5f}, {-1, -0.9f, 0}, 10.0f, solid);
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->x, -3);
    EXPECT_EQ(hit->y, -2);
}

TEST(Frustum, CullsBoxesBehindTheCamera) {
    const Mat4 vp = perspective(1.2f, 16.0f / 9.0f, 0.1f, 500.0f) * lookAt({0, 0, 0}, {0, 0, -1}, {0, 1, 0});
    const Frustum f = Frustum::fromMatrix(vp);
    EXPECT_TRUE(f.intersectsAabb({-1, -1, -20}, {1, 1, -10}));  // in front
    EXPECT_FALSE(f.intersectsAabb({-1, -1, 10}, {1, 1, 20}));   // behind
    EXPECT_FALSE(f.intersectsAabb({-1, -1, -900}, {1, 1, -800})); // past far plane
}

TEST(World, StreamsChunksAndEditsAreCopyOnWrite) {
    World world(99, 2, 2);
    // A few update/wait rounds let generation and meshing finish.
    for (int i = 0; i < 4; ++i) {
        world.update(0.0f, 0.0f);
        world.waitIdle();
    }
    world.update(0.0f, 0.0f);
    EXPECT_EQ(world.loadedChunks(), size_t((2 * 3 + 1) * (2 * 3 + 1))); // radius + 1 ring
    EXPECT_EQ(world.takeReadyMeshes(1000).size(), size_t(5 * 5));      // radius ring meshed

    const int h = world.heightAt(3, 3);
    EXPECT_TRUE(isSolid(world.getBlock(3, h, 3)));
    EXPECT_TRUE(world.setBlock(3, h, 3, Block::Air));
    EXPECT_EQ(world.getBlock(3, h, 3), Block::Air);
    EXPECT_FALSE(world.setBlock(3, h, 3, Block::Air)); // no change

    // Editing a block on a chunk corner remeshes all 4 chunks that touch it.
    world.setBlock(0, world.heightAt(0, 0), 0, Block::Air);
    world.waitIdle();
    world.update(0.0f, 0.0f);
    EXPECT_GE(world.takeReadyMeshes(1000).size(), 4u);
}

TEST(World, UnloadsChunksWhenPlayerMovesAway) {
    World world(5, 2, 2);
    for (int i = 0; i < 3; ++i) { world.update(0, 0); world.waitIdle(); }
    world.update(0, 0);
    world.update(10'000.0f, 10'000.0f);
    EXPECT_EQ(world.takeUnloaded().size(), size_t(7 * 7));
}
