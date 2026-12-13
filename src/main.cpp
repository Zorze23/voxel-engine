// Voxel Engine - entry point: window, input, camera, game loop.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "core/Math.hpp"
#include "core/Raycast.hpp"
#include "core/World.hpp"
#include "render/Renderer.hpp"
#include "render/gl.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <vector>

using namespace vox;
using namespace vox::gl;

namespace {

constexpr float kPi = 3.14159265358979f;
constexpr float kReach = 8.0f;
constexpr Block kPalette[] = {Block::Grass, Block::Dirt, Block::Stone, Block::Sand,
                              Block::Wood,  Block::Leaves, Block::Snow};
constexpr int kPaletteSize = int(sizeof(kPalette) / sizeof(kPalette[0]));

struct Camera {
    Vec3 pos;
    float yaw = -90.0f; // degrees; -90 looks down -Z
    float pitch = -20.0f;

    Vec3 forward() const {
        const float y = yaw * kPi / 180.0f, p = pitch * kPi / 180.0f;
        return normalize({std::cos(y) * std::cos(p), std::sin(p), std::sin(y) * std::cos(p)});
    }
};

struct InputState {
    bool firstMouse = true;
    double lastX = 0, lastY = 0;
    float mouseDX = 0, mouseDY = 0;
    bool captured = true;
    bool leftClick = false, rightClick = false;
    bool wireframe = false;
    bool vsync = true;
    int selected = 0;
    int fbWidth = 1280, fbHeight = 720;
};

void setCaptured(GLFWwindow* w, InputState& in, bool captured) {
    in.captured = captured;
    in.firstMouse = true;
    glfwSetInputMode(w, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
}

InputState& input(GLFWwindow* w) { return *static_cast<InputState*>(glfwGetWindowUserPointer(w)); }

void onCursor(GLFWwindow* w, double x, double y) {
    InputState& in = input(w);
    if (!in.captured) return;
    if (in.firstMouse) {
        in.lastX = x; in.lastY = y; in.firstMouse = false;
    }
    in.mouseDX += float(x - in.lastX);
    in.mouseDY += float(y - in.lastY);
    in.lastX = x; in.lastY = y;
}

void onMouseButton(GLFWwindow* w, int button, int action, int) {
    InputState& in = input(w);
    if (action != GLFW_PRESS) return;
    if (!in.captured) {
        setCaptured(w, in, true);
        return;
    }
    if (button == GLFW_MOUSE_BUTTON_LEFT) in.leftClick = true;
    if (button == GLFW_MOUSE_BUTTON_RIGHT) in.rightClick = true;
}

void onKey(GLFWwindow* w, int key, int, int action, int) {
    if (action != GLFW_PRESS) return;
    InputState& in = input(w);
    if (key == GLFW_KEY_ESCAPE) {
        if (in.captured) setCaptured(w, in, false);
        else glfwSetWindowShouldClose(w, GLFW_TRUE);
    } else if (key == GLFW_KEY_F) {
        in.wireframe = !in.wireframe;
    } else if (key == GLFW_KEY_V) {
        in.vsync = !in.vsync;
        glfwSwapInterval(in.vsync ? 1 : 0);
    } else if (key >= GLFW_KEY_1 && key < GLFW_KEY_1 + kPaletteSize) {
        in.selected = key - GLFW_KEY_1;
    }
}

void onScroll(GLFWwindow* w, double, double dy) {
    InputState& in = input(w);
    in.selected = (in.selected + (dy < 0 ? 1 : kPaletteSize - 1)) % kPaletteSize;
}

void onFramebufferSize(GLFWwindow* w, int width, int height) {
    InputState& in = input(w);
    in.fbWidth = width;
    in.fbHeight = height;
    glViewport(0, 0, width, height);
}

// 12 edges of a slightly enlarged unit cube, as GL_LINES.
std::vector<float> blockOutline(int x, int y, int z) {
    const float e = 0.004f;
    const float x0 = x - e, y0 = y - e, z0 = z - e, x1 = x + 1 + e, y1 = y + 1 + e, z1 = z + 1 + e;
    const float c[8][3] = {{x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0},
                           {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}};
    const int edges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
                              {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    std::vector<float> v;
    for (const auto& ed : edges)
        for (int k : ed) v.insert(v.end(), {c[k][0], c[k][1], c[k][2], 0.05f, 0.05f, 0.05f});
    return v;
}

std::vector<float> crosshair(float aspect, Color col) {
    const float s = 0.025f, sx = s / aspect;
    return {-sx, 0, 0, col.r, col.g, col.b, sx, 0, 0, col.r, col.g, col.b,
            0, -s, 0, col.r, col.g, col.b, 0, s, 0, col.r, col.g, col.b};
}

int run(int argc, char** argv) {
    const int radius = argc > 1 ? std::max(2, std::atoi(argv[1])) : 12;
    const uint32_t seed = argc > 2 ? uint32_t(std::strtoul(argv[2], nullptr, 10)) : 1337u;

    if (!glfwInit()) {
        std::fprintf(stderr, "Failed to initialize GLFW\n");
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE); // required on macOS
    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "Voxel Engine", nullptr, nullptr);
    if (!window) {
        std::fprintf(stderr, "Failed to create an OpenGL 3.3 window\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gl::loadGL([](const char* name) { return reinterpret_cast<void*>(glfwGetProcAddress(name)); })) {
        glfwTerminate();
        return 1;
    }
    std::printf("OpenGL %s on %s\n", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
                reinterpret_cast<const char*>(glGetString(GL_RENDERER)));

    InputState in;
    glfwSetWindowUserPointer(window, &in);
    glfwSetCursorPosCallback(window, onCursor);
    glfwSetMouseButtonCallback(window, onMouseButton);
    glfwSetKeyCallback(window, onKey);
    glfwSetScrollCallback(window, onScroll);
    glfwSetFramebufferSizeCallback(window, onFramebufferSize);
    glfwGetFramebufferSize(window, &in.fbWidth, &in.fbHeight);
    glViewport(0, 0, in.fbWidth, in.fbHeight);
    setCaptured(window, in, true);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glLineWidth(2.0f);

    {
        World world(seed, radius);
        Renderer renderer;
        renderer.init();

        Camera cam;
        cam.pos = {8.5f, float(world.heightAt(8, 8)) + 12.0f, 8.5f};

        const Vec3 sky{0.62f, 0.78f, 0.95f};
        const Fog fog{sky, radius * CX * 0.55f, radius * CX * 0.95f};

        double last = glfwGetTime(), titleTimer = 0.0;
        int frames = 0;
        FrameStats stats;

        std::printf("Seed %u, render radius %d chunks, %zu worker threads\n", seed, radius,
                    world.workerThreads());

        while (!glfwWindowShouldClose(window)) {
            const double now = glfwGetTime();
            const float dt = float(std::min(now - last, 0.1));
            last = now;

            // --- Input -------------------------------------------------------
            glfwPollEvents();
            cam.yaw += in.mouseDX * 0.1f;
            cam.pitch = std::clamp(cam.pitch - in.mouseDY * 0.1f, -89.0f, 89.0f);
            in.mouseDX = in.mouseDY = 0;

            const Vec3 fwd = cam.forward();
            const Vec3 flat = normalize({fwd.x, 0.0f, fwd.z});
            const Vec3 right = normalize(cross(flat, {0, 1, 0}));
            float speed = 14.0f * dt;
            if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) speed *= 4.0f;
            if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) cam.pos += flat * speed;
            if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) cam.pos -= flat * speed;
            if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) cam.pos += right * speed;
            if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) cam.pos -= right * speed;
            if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) cam.pos.y += speed;
            if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) cam.pos.y -= speed;

            // --- World streaming ---------------------------------------------
            world.update(cam.pos.x, cam.pos.z);
            for (const ChunkPos& p : world.takeUnloaded()) renderer.removeChunk(p);
            for (const MeshResult& r : world.takeReadyMeshes(24)) renderer.uploadChunk(r);

            // --- Block picking / editing -------------------------------------
            auto solid = [&](int x, int y, int z) { return isSolid(world.getBlock(x, y, z)); };
            const auto hit = raycastVoxels(cam.pos, fwd, kReach, solid);
            if (hit && in.leftClick) world.setBlock(hit->x, hit->y, hit->z, Block::Air);
            if (hit && in.rightClick) {
                const int cx = int(std::floor(cam.pos.x)), cy = int(std::floor(cam.pos.y)),
                          cz = int(std::floor(cam.pos.z));
                const bool insideCamera = hit->prevX == cx && hit->prevZ == cz &&
                                          (hit->prevY == cy || hit->prevY == cy - 1);
                if (!insideCamera) world.setBlock(hit->prevX, hit->prevY, hit->prevZ, kPalette[in.selected]);
            }
            in.leftClick = in.rightClick = false;

            // --- Render ------------------------------------------------------
            const float aspect = in.fbHeight > 0 ? float(in.fbWidth) / float(in.fbHeight) : 1.0f;
            const Mat4 proj = perspective(70.0f * kPi / 180.0f, aspect, 0.1f, radius * CX * 1.6f);
            const Mat4 view = lookAt(cam.pos, cam.pos + fwd, {0, 1, 0});
            const Mat4 viewProj = proj * view;

            glClearColor(sky.x, sky.y, sky.z, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            glPolygonMode(GL_FRONT_AND_BACK, in.wireframe ? GL_LINE : GL_FILL);
            stats = renderer.drawWorld(viewProj, cam.pos, fog);
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

            if (hit) renderer.drawLines(blockOutline(hit->x, hit->y, hit->z), viewProj, true);
            renderer.drawLines(crosshair(aspect, blockColor(kPalette[in.selected], 2)), Mat4::identity(), false);

            glfwSwapBuffers(window);

            // --- Stats in the title bar (also your resume numbers) -----------
            ++frames;
            titleTimer += dt;
            if (titleTimer >= 0.5) {
                const double fps = frames / titleTimer;
                const size_t naive = renderer.totalNaiveFaces();
                const double culled = naive ? 100.0 * (1.0 - double(renderer.totalFaces()) / double(naive)) : 0.0;
                char title[256];
                std::snprintf(title, sizeof(title),
                              "Voxel Engine | %.0f FPS | chunks %zu (drawn %d, frustum-culled %d) | "
                              "faces %.2fM, %.1f%% hidden-face culled | block: %s [1-7] | vsync %s [V]",
                              fps, renderer.gpuChunks(), stats.chunksDrawn, stats.chunksCulled,
                              stats.facesDrawn / 1e6, culled, blockName(kPalette[in.selected]),
                              in.vsync ? "on" : "off");
                glfwSetWindowTitle(window, title);
                frames = 0;
                titleTimer = 0.0;
            }
        }
        renderer.shutdown();
    } // World (and its worker threads) and Renderer are destroyed while the GL context is alive

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fatal: %s\n", e.what());
        return 1;
    }
}
