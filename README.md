# Voxel Engine

**▶ Play it in your browser: https://zorze23.github.io/voxel-engine/**

A Minecraft-style voxel engine written from scratch in C++17 and OpenGL 3.3. It generates infinite procedural terrain, streams chunks in on a thread pool, and lets you break and place blocks.

> 📸 **Add a GIF here.** Record 10 seconds of flying over terrain and breaking blocks (ScreenToGif on Windows, Kap on macOS, Peek on Linux). It is the most important part of this README.

## Features

- **Procedural terrain:** a hand-written Perlin noise generator with fractal octaves combines three layers (continents, hills and ridged mountains). Biomes are sand beaches, grass plains and snowy peaks, and trees are placed deterministically.
- **Infinite world streaming:** 16×128×16 chunks load nearest-first around the player and unload behind them.
- **Multithreaded pipeline:** terrain generation and meshing run on a custom thread pool, so the render thread never blocks.
- **Lock-free reads through copy-on-write chunks:** edits replace a chunk with a modified copy, so worker threads can keep meshing the old version safely. ThreadSanitizer reports no data races.
- **Hidden-face culling:** only faces next to air become geometry, which removes about 99% of faces.
- **Per-vertex ambient occlusion:** each quad's diagonal is flipped where needed so the shading has no artifacts.
- **Frustum culling:** chunks outside the camera's view are never drawn.
- **Block editing:** a voxel DDA raycast (Amanatides & Woo) picks the targeted block, which you can then break or place. Edits on a chunk border remesh the neighbouring chunks too.
- **No graphics libraries beyond GLFW:** the OpenGL function loader, the matrix and vector math, and the noise are all written by hand.
- **Runs on desktop and in the browser:** the same C++ code compiles to a native app (OpenGL 3.3) and to WebAssembly (WebGL 2). In the browser, jobs run on the main thread in time-sliced batches of 6 ms per frame instead of on worker threads.
- **Tested:** GoogleTest unit tests cover the core, and GitHub Actions runs them on Linux and Windows on every push.

## Build

You need CMake 3.16 or later and a C++17 compiler. GLFW and GoogleTest are downloaded automatically.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

- **Windows:** use Visual Studio 2022 ("Desktop development with C++"). The executables end up in `build/Release/`.
- **macOS:** `xcode-select --install`, then build as above.
- **Linux:** install the X11 headers first with `sudo apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev`.

## Run

```bash
./build/voxel            # default: render radius 12 chunks, seed 1337
./build/voxel 16 42      # radius 16, seed 42
```

| Key | Action |
|---|---|
| Mouse | Look |
| W A S D | Move |
| ↑ / ↓ (arrow keys) | Up / Down |
| Left Shift | Move faster |
| Left click / Right click | Break / Place block |
| 1–7 or scroll wheel | Choose block |
| F | Wireframe (shows the culling working; desktop only) |
| V | Turn vsync on or off (turn it off to measure real FPS; desktop only) |
| Esc | Release mouse; press again to quit |

The title bar shows live stats: FPS, loaded, drawn and frustum-culled chunks, and the hidden-face culling percentage.

## Web build

GitHub Actions builds the web version and deploys it to GitHub Pages on every push to `main` (see `.github/workflows/pages.yml`). To build it yourself, install [Emscripten](https://emscripten.org/docs/getting_started/downloads.html) and run:

```bash
emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release
cmake --build build-web
python3 -m http.server -d build-web   # then open http://localhost:8000/voxel.html
```

## Tests and benchmark

```bash
ctest --test-dir build -C Release --output-on-failure
./build/voxbench 12        # radius 12 = 625 chunks
```

`voxbench` generates and meshes a world without opening a window. It reports the number of faces before and after culling, and the time to mesh on one thread versus the thread pool. Example output from a 2-core cloud VM:

```
Solid blocks:     8173700 (8.2M)
Faces emitted:    283978  -> 99.4% removed by hidden-face culling
Meshing 1 thread: 643.4 ms (1.03 ms/chunk)
Meshing 2 threads: 360.7 ms  -> 1.8x speedup
```

Your own machine will have more cores, so expect a bigger speedup.

## Architecture

```
src/
├── core/                  # no graphics code: fully unit-testable
│   ├── Math.hpp           # Vec3, Mat4, perspective/lookAt, frustum planes
│   ├── Noise.*            # Perlin noise + fBm + integer hashes
│   ├── Chunk.hpp          # 16x128x16 block storage, coordinate helpers
│   ├── TerrainGenerator.* # height layers, biomes, trees
│   ├── Mesher.*           # face culling, ambient occlusion -> vertex/index buffers
│   ├── ThreadPool.hpp     # worker threads + job queue (time-sliced on the web)
│   ├── World.*            # streaming: generate -> mesh -> hand to renderer -> unload
│   └── Raycast.*          # voxel DDA for block picking
├── render/
│   ├── gl.*               # hand-written OpenGL 3.3 function loader
│   ├── Shader.*           # compile/link helpers
│   └── Renderer.*         # GPU buffers per chunk, frustum-culled drawing, fog
└── main.cpp               # window, input, camera, game loop (desktop + browser)
web/
└── shell.html             # web page around the WebAssembly build: overlay, HUD
```

Each frame, the main thread calls `World::update()`, which:
1. collects finished generation and mesh jobs from the workers;
2. unloads chunks that are now too far away;
3. queues generation for chunks within radius + 1, and meshing for chunks within radius whose 8 neighbours exist, nearest first.

The renderer then uploads up to 24 finished meshes per frame, so frame time stays steady.

Each mesh is tagged with a version number. If the player edits a chunk while its old mesh is still being built, the stale result is thrown away when it arrives.

## Ideas to extend it

- **Greedy meshing:** merge coplanar faces into larger quads, for roughly 5–10× fewer triangles.
- **Saving:** serialize edited chunks to disk, using run-length encoding.
- **Caves:** use 3D noise to carve tunnels.
- **A texture atlas** instead of vertex colours.
- **Player physics:** AABB collision and gravity, to replace flying.
- **Water** with a separate transparent render pass.
- **Multithreading on the web** with Emscripten pthreads (needs cross-origin isolation headers).
