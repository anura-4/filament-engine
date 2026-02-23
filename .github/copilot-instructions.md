# Filament Engine Project — Copilot Context

## Project Overview

This is a custom **Google Filament** rendering engine test application. It renders 3D geometry (currently a rotating lit cube) using Filament's PBR (Physically Based Rendering) pipeline. The project supports two target platforms from a single codebase.

- **Engine**: Google Filament (C++, statically linked)
- **Material version**: 69 (matc v69, MATERIAL_VERSION = 69)
- **Compiler**: MSVC (Windows), GCC ARM (RDK)
- **Build system**: CMake 3.15+

---

## Platform Targets

| Platform | OS | Window System | GPU API | C++ Standard | Window Size |
|----------|----|---------------|---------|-------------|-------------|
| **Windows** | Windows 10+ | GLFW | OpenGL 4.5 (desktop) | C++20 | 800x600 |
| **RDK** | Linux ARM32 (set-top box) | Wayland/EGL | OpenGL ES 3.0 | C++17 | 1920x1080 |

The platform is selected at CMake configure time: `-DPLATFORM=windows` or `-DPLATFORM=rdk`.

The `PLATFORM_RDK` preprocessor define is set only for the RDK build. Code uses `#ifdef PLATFORM_RDK` / `#else` for platform branching.

---

## Directory Structure

```
filament-engine/
├── build_and_run.bat          # Full clean build + run for Windows
├── build_rdk.sh               # RDK cross-compile + package (clean build, tar.gz output)
├── run_rdk_debug.sh           # Run on RDK with debug/gdb/core dump modes
├── run_filament.sh            # Device-side runner (deployed alongside binary)
├── assets/
│   └── glb/                   # glTF binary model files (copied to build output)
├── src/
│   ├── CMakeLists.txt         # Main build config (platform selection, linking)
│   ├── config.h               # Common includes (Filament headers, GLFW, Platform)
│   ├── main.cpp               # Application entry point, render loop, cleanup
│   ├── primitives/
│   │   ├── Primitives.h       # Geometry creation API
│   │   └── Primitives.cpp     # Cube/triangle creation, material loading, vertex data
│   ├── gltf/
│   │   ├── GltfLoader.h       # glTF/GLB asset loading API (ubershader material provider)
│   │   └── GltfLoader.cpp     # Asset loading: MaterialProvider, AssetLoader, ResourceLoader
│   ├── platform/
│   │   ├── Platform.h         # Abstract platform interface (init, shutdown, poll, etc.)
│   │   ├── windows/
│   │   │   └── PlatformWindows.cpp  # GLFW-based window management
│   │   └── rdk/
│   │       ├── PlatformRDK.cpp          # Wayland/EGL window management
│   │       └── FilamentPlatformRDK.cpp  # Custom Filament Platform (forces sync rendering)
│   └── materials/
│       ├── Windows/
│       │   ├── compile_materials.bat  # Material compilation pipeline (matc + resgen)
│       │   ├── matc.exe               # Material compiler (Filament tool)
│       │   ├── resgen.exe             # Resource generator (Filament tool)
│       │   ├── simpleLit.mat          # ACTIVE: Lit PBR material definition
│       │   ├── simpleUnlit.mat        # Unlit material definition (not active)
│       │   ├── *.filamat             # Compiled material binaries
│       │   ├── resources.c           # Generated: material binary as C array
│       │   └── resources.h           # Generated: RESOURCES_RESOURCES_DATA/SIZE defines
│       └── RDK/
│           ├── resources.c           # RDK-compiled material resources
│           └── resources.h           # RDK resource symbols
├── cmake/
│   └── rdk-toolchain.cmake    # CMake toolchain file for ARM32 cross-compilation
├── dependencies/
│   ├── windows/
│   │   ├── FILAMENT/                 # Filament SDK (headers + static libs)
│   │   └── GLFW/                     # GLFW headers + lib
│   └── rdk/
│       └── FILAMENT/
│           ├── include/              # Filament C++ headers
│           ├── lib/                  # All static .a libraries (link target directory)
│           ├── libs/                 # SDK bundled libs (subdirs, copied to lib/)
│           └── third_party/          # Third-party deps (draco, stb, meshoptimizer, etc.)
└── DOCS/                             # Filament tool documentation (matinfo, filamesh, etc.)
```

---

## Material System

The project uses **two** material approaches:

1. **Custom compiled materials** (for primitives) — Hand-written `.mat` files compiled with `matc`/`resgen`, loaded via `RESOURCES_RESOURCES_DATA` in `Primitives.cpp`. Parameters are set manually via `setParameter()`.
2. **Ubershader provider** (for glTF models) — Uses Filament's built-in `createUbershaderProvider()` with the pre-compiled `UBERARCHIVE_DEFAULT_DATA`/`UBERARCHIVE_DEFAULT_SIZE` archive. This automatically handles all PBR materials embedded in `.glb` files — no manual material compilation or parameter setup needed. See the glTF section below.

### Custom Material: `simpleLit.mat` (used by Primitives)

```
material {
    name : LitOpaque,
    shadingModel : lit,
    parameters : [
        { type : float3, name : baseColor },
        { type : float,  name : roughness },
        { type : float,  name : metallic },
        { type : float,  name : reflectance },
        { type : float4, name : emissive }
    ]
}
```

**C++ parameter names must EXACTLY match the material `.mat` file.** Filament asserts/crashes on `setParameter()` with a non-existent name.

### Material Compilation Pipeline (Windows)

Run `compile_materials.bat` in `src/materials/Windows/`:

1. **matc** compiles `.mat` → `.filamat` (binary shader package)
2. **resgen** packages `.filamat` → `resources.c` + `resources.h` (C byte array)

```bat
matc.exe -o simpleLit.filamat simpleLit.mat
resgen.exe -qcx . -p resources resources.filamat
```

### CRITICAL: resgen Usage Rules

- **Use a SINGLE resgen call.** Do NOT chain `resgen --deploy` then `resgen -qcx` on the output — this double-wraps the data and causes `"could not parse the material package"` at runtime.
- The input file's basename becomes the symbol suffix. We copy `X.filamat` → `resources.filamat` so the symbols become `RESOURCES_RESOURCES_DATA` / `RESOURCES_RESOURCES_SIZE` (matching the C++ code).
- The `-c` flag generates the xxd-style C file needed for Windows (instead of `.S` assembly).
- The `-x .` flag sets the output directory.

### C++ Resource Loading

In `Primitives.cpp`:
```cpp
#include "resources.h"
// ...
Material::Builder()
    .package((void*)RESOURCES_RESOURCES_DATA, RESOURCES_RESOURCES_SIZE)
    .build(*engine);
```

### Available Materials

| Material | Shading | Parameters | Notes |
|----------|---------|------------|-------|
| `simpleLit.mat` | `lit` (PBR) | baseColor, roughness, metallic, reflectance, emissive | **Active** — requires TANGENTS vertex attribute |
| `simpleUnlit.mat` | `unlit` | color | Simpler, no lighting needed, param is `color` not `baseColor` |

To switch: edit `ACTIVE_MATERIAL` in `compile_materials.bat`, recompile, and update `setParameter()` calls in `Primitives.cpp`.

---

## glTF / GLB Asset Loading

The project supports loading 3D models from `.glb` (glTF binary) files using Filament's `gltfio` library. Unlike the custom primitives (which use hand-compiled `.mat` materials), glTF loading uses Filament's **ubershader provider** — a pre-compiled material archive that automatically handles all standard PBR materials embedded in glTF files without any manual material compilation.

### GltfLoader Architecture

Located in `src/gltf/GltfLoader.h` and `GltfLoader.cpp`. Uses lazy-initialized static members:

- **MaterialProvider**: `createUbershaderProvider()` — uses Filament's built-in ubershader archive (`UBERARCHIVE_DEFAULT_DATA`/`UBERARCHIVE_DEFAULT_SIZE`). This replaces the need for custom `.mat` files — the ubershader handles all glTF PBR material variants (metallic-roughness, specular-glossiness, unlit, etc.) automatically
- **AssetLoader**: Creates `FilamentAsset` from raw glTF byte buffers
- **TextureProvider**: `createStbProvider()` — handles `image/png` and `image/jpeg` textures via stb
- **ResourceLoader**: Loads GPU resources (meshes, textures) into the Filament engine

### Usage

```cpp
#include "gltf/GltfLoader.h"
FilamentAsset* asset = GltfLoader::loadFromFile(engine, "assets/glb/model.glb");
// Add asset entities to scene:
const utils::Entity* entities = asset->getEntities();
scene->addEntities(entities, asset->getEntityCount());
```

### Required Libraries for glTF

glTF loading pulls in several dependencies beyond core Filament:

| Library | Purpose |
|---------|---------|
| `gltfio_core` | Core glTF loading, AssetLoader, ResourceLoader |
| `uberarchive` | Built-in ubershader material archive |
| `uberzlib` | Zlib decompression for uber archive |
| `ktxreader` | KTX/KTX2 texture format support |
| `image` | Image processing utilities |
| `stb` | STB image loading (PNG, JPEG) |
| `dracodec` | Draco mesh decompression |
| `meshoptimizer` | Mesh optimization / decoding |
| `basis_transcoder` | Basis Universal texture transcoding |
| `mikktspace` | MikkTSpace tangent generation |

### Asset Files

Place `.glb` files in `assets/glb/`. The build system copies the `assets/` directory to the output folder via a CMake `POST_BUILD` custom command.

---

## Vertex Data Requirements

### Lit Materials (shadingModel: lit)
Lit materials **require** the `TANGENTS` vertex attribute for normal/lighting calculations.

- Buffer 0: `POSITION` (FLOAT3, stride = 12 bytes)
- Buffer 1: `TANGENTS` (FLOAT4 quaternions encoding the TBN frame, stride = 16 bytes)

Tangent quaternions encode per-face normals:
```
normal = quaternion * (0,0,1) * inverse(quaternion)
```

Key quaternion values for axis-aligned faces:
| Face | Normal | Quaternion (x, y, z, w) |
|------|--------|------------------------|
| Front (z+) | (0,0,1) | (0, 0, 0, 1) |
| Back (z-) | (0,0,-1) | (0, 1, 0, ~0) |
| Top (y+) | (0,1,0) | (-0.707, 0, 0, 0.707) |
| Bottom (y-) | (0,-1,0) | (0.707, 0, 0, 0.707) |
| Right (x+) | (1,0,0) | (0, 0.707, 0, 0.707) |
| Left (x-) | (-1,0,0) | (0, -0.707, 0, 0.707) |

### Unlit Materials (shadingModel: unlit)
Only `POSITION` is required. Can use FLOAT2 for 2D or FLOAT3 for 3D.

---

## Engine Configuration

```cpp
Engine::Builder()
    .backend(Engine::Backend::OPENGL)
    .featureLevel(Engine::FeatureLevel::FEATURE_LEVEL_1)  // OpenGL ES 3.0 equivalent
    .build();
```

### IndirectLight (Ambient Lighting) — REQUIRED for Lit Materials

Filament's PBR pipeline computes lighting from **two** sources: direct lights (SUN, POINT, etc.) and **indirect light** (image-based lighting / ambient). Without an `IndirectLight` set on the scene, faces not directly facing a light source will receive **zero** illumination and appear black.

For a simple constant ambient (no IBL cubemap), use spherical harmonics band 0:

```cpp
#include <filament/IndirectLight.h>

static filament::math::float3 harmonics[9] = {};
harmonics[0] = {0.5f, 0.5f, 0.45f};  // Warm neutral ambient color
IndirectLight* indirectLight = IndirectLight::Builder()
    .irradiance(3, harmonics)
    .intensity(30000.0f)            // ~outdoor ambient lux
    .build(*engine);
scene->setIndirectLight(indirectLight);
```

**Typical sun intensity**: 80,000–110,000 lux for outdoor scenes. Values like 10,000 will look dim.

- **Feature Level 1** is used on both platforms for compatibility
- The GPU may report a higher backend feature level (e.g., FL3 on Windows), but the engine is capped at FL1
- Materials compiled with default matc flags (all feature levels) work fine — matc embeds shaders for all levels
- Do NOT use `-l 1` flag with matc — it causes parse failures with this Filament version

### RDK-Specific Engine Config

```cpp
Engine::Builder()
    .backend(Engine::Backend::OPENGL)
    .featureLevel(Engine::FeatureLevel::FEATURE_LEVEL_1)
    .platform(rdkPlatform)           // Custom platform: forces synchronous rendering
    .config(&engineConfig)           // jobSystemThreadCount = 1
    .feature("backend.use_command_buffer_pool", false)
    .build();
```

RDK requires single-threaded rendering because Wayland is NOT thread-safe. The Mali driver's background threads would crash with `wl_proxy_set_queue` assertion failures.

---

## Build Commands

### Windows — Full Clean Build + Run
```bat
build_and_run.bat
```

### Windows — Incremental Build Only
```bat
cmake --build build --config Release
```

### Windows — Run
```bat
build\Release\filament_test.exe
```

### Recompile Materials (Windows)
```bat
cd src\materials\Windows
compile_materials.bat
```
After recompiling materials, you must rebuild the project (`cmake --build build --config Release`).

### RDK Build
```bash
./build_rdk.sh
```

The build script:
1. Sources the RDK SDK environment (`/usr/local/rdk/sdk/llama-aml-kirkstone/environment-setup-armv7at2hf-neon-rdk-linux-gnueabi`)
2. Performs a **clean build** (`rm -rf build_rdk`) every time — avoids stale CMake cache issues
3. Cross-compiles for ARM32 using `cmake/rdk-toolchain.cmake`
4. Packages deployment artifacts into `build_rdk/filament_rdk.tar.gz`

### RDK Deployment

The tar.gz package contains: `filament_test` (binary) + `assets/` (glb models) + `run_filament.sh` (runner).

```bash
# Copy to device
scp build_rdk/filament_rdk.tar.gz root@<device-ip>:/tmp/

# On the device
cd /tmp && tar xzf filament_rdk.tar.gz && rm filament_rdk.tar.gz
./run_filament.sh
```

### RDK Device Runner (`run_filament.sh`)

The device-side runner script handles all the environment setup:

1. **Remount /tmp** with exec permissions (required for sideloading, `/tmp` is `noexec` by default)
2. **Mali GPU symlink**: Device has `/usr/lib/libmali.so` (lowercase) but binary expects `libMali.so` (uppercase). Script creates a symlink in its own directory since `/usr/lib` is **read-only**
3. **Environment variables**: Sets `XDG_RUNTIME_DIR=/tmp`, `WAYLAND_DISPLAY=wayland-0`, and `LD_LIBRARY_PATH` including the script directory (for the Mali symlink)
4. **App lifecycle**: Stops any previous instance via `appsservicectl stop`, then launches via `appsservicectl start-shell-app`

```bash
# App launch mechanism on RDK
appsservicectl start-shell-app "filament" -- /tmp/filament_test
```

---

## Cleanup / Shutdown Order

Filament requires strict destruction ordering or it will assert:

1. Remove entities from scene (`scene->remove()`)
2. Get and destroy MaterialInstances from RenderableManager
3. Destroy RenderableManager components (`rcm.destroy()`)
4. Destroy entities (`engine->destroy()`)
5. Destroy Material (`Primitives::cleanup()`)
6. Destroy IndirectLight (`engine->destroy(indirectLight)`)
7. Destroy SwapChain, Renderer, Skybox, View, Scene
8. Destroy Camera component, then Camera entity
9. Destroy Engine (`Engine::destroy()`)
10. RDK only: delete custom platform, then `Platform::shutdown()`

---

## Rendering Pipeline

```
main.cpp:
  Platform::init()           → Create window (GLFW / Wayland)
  Engine::Builder().build()  → Create Filament engine
  createSwapChain()          → Link to native window
  createRenderer()           → Set clear color
  createView() + Scene       → Configure viewport, camera, skybox
  IndirectLight::Builder()   → Set ambient/IBL (REQUIRED for lit materials)
  LightManager::Builder()    → Add SUN light (intensity ~80000 for outdoor)
  Primitives::createCube()   → Build geometry + material + renderable

  RENDER LOOP:
    pollEvents()
    setTransform() (rotation animation)
    beginFrame() → render(view) → endFrame()
    [RDK: glFinish() for sync]

  CLEANUP (strict order above)
```

---

## Known Issues & Gotchas

| Issue | Cause | Fix |
|-------|-------|-----|
| `"could not parse material package"` | Double-wrapped resgen output OR matc `-l 1` flag | Use single resgen call, no `-l` flag |
| `setParameter()` crash | Parameter name doesn't match `.mat` file | Names must be exact: `baseColor` not `color` for lit materials |
| Black cube with lit material | Missing TANGENTS vertex attribute | Add FLOAT4 tangent quaternions as buffer 1 |
| Very dark cube, only specular hints visible | No `IndirectLight` on scene — PBR ambient term is zero | Add `IndirectLight` with spherical harmonics (see Engine Configuration section) |
| `"destroying material but N instances alive"` | MaterialInstance not destroyed before Material | Destroy MI via RenderableManager before cleanup |
| RDK Wayland crash (`wl_proxy_set_queue`) | Multi-threaded Filament + non-thread-safe Wayland | Use FilamentPlatformRDK (synchronous mode) |
| RDK `undefined reference` linker errors | Circular dependencies between static `.a` libs | Wrap Filament libs in `-Wl,--start-group` / `-Wl,--end-group` |
| RDK `cannot find -l<lib>` | `.a` file missing from `lib/` directory | Copy from `libs/` or `third_party/` subdirectories into `lib/` |
| RDK 0KB binary after "successful" build | Stale CMake cache from previous config | Use `rm -rf build_rdk` for clean builds (already done in `build_rdk.sh`) |
| RDK `libMali.so: cannot open` | Device has lowercase `libmali.so`, binary expects `libMali.so` | `run_filament.sh` creates symlink in script dir + sets `LD_LIBRARY_PATH` |
| RDK `App with given id already running` | Previous instance not stopped | `run_filament.sh` calls `appsservicectl stop` before start |
| RDK `/tmp` permission denied | `/tmp` mounted `noexec` by default on RDK | `run_filament.sh` remounts with `exec` permission |

---

## Filament Libraries Linked (Windows)

Core: `filament`, `backend`, `bluegl`, `bluevk`, `filabridge`, `filaflat`, `utils`, `geometry`, `smol-v`, `ibl`, `abseil`, `shaders`, `zstd`, `matdbg`

glTF: `gltfio_core`, `uberarchive`, `uberzlib`, `stb`, `ktxreader`, `basis_transcoder`, `image`, `dracodec`, `meshoptimizer`

System: `glfw3_mt`, `opengl32`, `gdi32`, `user32`, `shell32`, `shlwapi`

---

## Filament Libraries Linked (RDK)

**CRITICAL**: RDK uses static `.a` libraries with circular dependencies. All Filament/third-party libs MUST be wrapped in `-Wl,--start-group` / `-Wl,--end-group` in `CMakeLists.txt`, otherwise you get `undefined reference` linker errors.

Inside `--start-group`:
- Core: `filament`, `backend`, `filabridge`, `filaflat`, `utils`, `geometry`, `math`, `ibl`
- glTF: `gltfio_core`, `uberarchive`, `uberzlib`, `ktxreader`, `image`
- Third-party: `dracodec`, `stb`, `meshoptimizer`, `basis_transcoder`, `mikktspace`

Outside group (system): `wayland-client`, `wayland-egl`, `westeros_simpleshell_client`, `EGL`, `GLESv2`, `zstd`, `pthread`, `dl`

### RDK Library Management

The RDK Filament SDK ships libraries in multiple locations:

| Location | Contents |
|----------|----------|
| `dependencies/rdk/FILAMENT/lib/` | **Link target directory** — all `.a` files must be here for CMake to find them |
| `dependencies/rdk/FILAMENT/libs/` | SDK-bundled libs in subdirectories (uberarchive, uberzlib, ktxreader, image) |
| `dependencies/rdk/FILAMENT/third_party/` | Third-party deps in subdirectories (draco, stb, meshoptimizer, basis_transcoder, mikktspace) |

When new libraries are needed, copy the `.a` file from `libs/` or `third_party/` subdirectories into `lib/` and add them to `CMakeLists.txt`.

---

## Adding a New Material

1. Create `newMaterial.mat` in `src/materials/Windows/`
2. Edit `compile_materials.bat`: set `ACTIVE_MATERIAL=newMaterial`
3. Run `compile_materials.bat`
4. Update `Primitives.cpp` — set all parameters declared in the `.mat` file via `setParameter()`
5. If `shadingModel : lit`, ensure vertex buffers include `TANGENTS` attribute
6. Rebuild: `cmake --build build --config Release`
