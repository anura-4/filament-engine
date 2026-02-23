# Loading a glTF / GLB Model in Filament (C++ Desktop)

A step-by-step tutorial for someone who already has a working Filament app (with an engine,
renderer, scene, view, camera, and lights) and now wants to load a `.glb` 3D model with
its materials and textures.

> **Audience:** You can already create an `Engine`, render a colored cube, have a camera and
> lights working. You just don't know how to get a glTF model onto the screen.

---

## Table of Contents

1. [What is gltfio?](#1-what-is-gltfio)
2. [What You Need to Add to Your Project](#2-what-you-need-to-add-to-your-project)
3. [The Big Picture (Loading Pipeline)](#3-the-big-picture-loading-pipeline)
4. [Step 1 — Read the .glb File from Disk](#step-1--read-the-glb-file-from-disk)
5. [Step 2 — Create a MaterialProvider](#step-2--create-a-materialprovider)
6. [Step 3 — Create an AssetLoader](#step-3--create-an-assetloader)
7. [Step 4 — Parse the GLB into a FilamentAsset](#step-4--parse-the-glb-into-a-filamentasset)
8. [Step 5 — Create Texture Decoders](#step-5--create-texture-decoders)
9. [Step 6 — Create a ResourceLoader and Load Resources](#step-6--create-a-resourceloader-and-load-resources)
10. [Step 7 — Add the Model to Your Scene](#step-7--add-the-model-to-your-scene)
11. [Step 8 — Free Temporary Data](#step-8--free-temporary-data)
12. [Step 9 — Render as Usual](#step-9--render-as-usual)
13. [Step 10 — Clean Up When Done](#step-10--clean-up-when-done)
14. [Complete Minimal Example](#complete-minimal-example)
15. [Bonus — Playing Animations](#bonus--playing-animations)
16. [Bonus — Positioning / Scaling the Model](#bonus--positioning--scaling-the-model)
17. [Common Problems & Fixes](#common-problems--fixes)
18. [CMake / Linker Setup](#cmake--linker-setup)
19. [Where to Find Example Models](#where-to-find-example-models)
20. [Reference Files in This Repo](#reference-files-in-this-repo)

---

## 1. What is gltfio?

`gltfio` is Filament's built-in library for loading glTF 2.0 / GLB files. It handles:

- **Parsing** the glTF JSON or GLB binary.
- **Creating Filament objects** (vertex buffers, index buffers, materials, textures).
- **Decoding textures** (PNG, JPEG, KTX2, WebP) via pluggable "texture providers".
- **Providing an Animator** for skeletal and morph-target animation.

You do **not** need to manually create `VertexBuffer`, `IndexBuffer`, `Material`, or `Texture`
objects — gltfio does all of that for you from the glTF data.

---

## 2. What You Need to Add to Your Project

### Headers (add these includes)

```cpp
#include <gltfio/AssetLoader.h>        // AssetLoader, AssetConfiguration
#include <gltfio/FilamentAsset.h>       // FilamentAsset
#include <gltfio/MaterialProvider.h>    // createUbershaderProvider / createJitShaderProvider
#include <gltfio/ResourceLoader.h>      // ResourceLoader, ResourceConfiguration
#include <gltfio/TextureProvider.h>     // createStbProvider, createKtx2Provider
```

For the ubershader archive (pre-compiled materials):
```cpp
#include <gltfio/materials/uberarchive.h>   // UBERARCHIVE_DEFAULT_DATA, UBERARCHIVE_DEFAULT_SIZE
```

### Link libraries (CMake)

```cmake
target_link_libraries(your_app PRIVATE
    filament       # core rendering engine
    gltfio         # glTF loader (includes gltfio_core + filamat)
    uberarchive    # pre-compiled ubershader materials
)
```

> If you use `createJitShaderProvider` instead, you also need `filamat` linked in.
> For most beginners, `createUbershaderProvider` is simpler and faster.

---

## 3. The Big Picture (Loading Pipeline)

Here is the order of operations. Each step is explained in detail below.

```
                    ┌──────────────────┐
                    │  Read .glb file  │   ← you provide a file path
                    │  into a buffer   │
                    └────────┬─────────┘
                             │
                    ┌────────▼──────────┐
                    │ MaterialProvider   │   ← creates materials automatically
                    │ (ubershader)       │
                    └────────┬──────────┘
                             │
                    ┌────────▼──────────┐
                    │   AssetLoader     │   ← parses GLB, creates entities
                    │   createAsset()   │
                    └────────┬──────────┘
                             │
                    ┌────────▼──────────┐
                    │  ResourceLoader   │   ← uploads vertices, decodes textures
                    │  loadResources()  │
                    └────────┬──────────┘
                             │
                    ┌────────▼──────────┐
                    │ scene->addEntities│   ← model appears on screen
                    └───────────────────┘
```

---

## Step 1 — Read the .glb File from Disk

Before gltfio can do anything, you need to read the entire `.glb` file into memory as a
`std::vector<uint8_t>`. This is plain C++ file I/O — nothing Filament-specific.

```cpp
#include <fstream>
#include <vector>
#include <iostream>

// Reads an entire file into a byte vector. Returns an empty vector on failure.
std::vector<uint8_t> readFileToBuffer(const std::string& filePath) {
    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        std::cerr << "ERROR: Could not open file: " << filePath << std::endl;
        return {};
    }

    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::vector<uint8_t> buffer(static_cast<size_t>(size));
    if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
        std::cerr << "ERROR: Could not read file: " << filePath << std::endl;
        return {};
    }

    return buffer;
}
```

**Usage:**
```cpp
// Use an absolute path or a path relative to your working directory.
// On Windows, you can use forward slashes or double backslashes.
std::string glbPath = "C:/Models/DamagedHelmet.glb";   // <-- change this to YOUR file
std::vector<uint8_t> glbBuffer = readFileToBuffer(glbPath);

if (glbBuffer.empty()) {
    // handle error — file not found or unreadable
    return;
}
```

> **Tip:** For testing, download `DamagedHelmet.glb` from
> https://github.com/KhronosGroup/glTF-Sample-Models — it's a small, textured glTF model.

---

## Step 2 — Create a MaterialProvider

A `MaterialProvider` tells gltfio how to create Filament `Material` objects for the meshes in
your glTF file. There are two options:

| Provider | Pros | Cons |
|---|---|---|
| `createUbershaderProvider` | Fast, no run-time shader compilation | Slightly larger shader, less optimized |
| `createJitShaderProvider` | Generates optimized shaders per-material | Slow first load (compiles GLSL at runtime) |

**For beginners, use the ubershader provider.** It's simpler and requires no extra setup.

```cpp
#include <gltfio/MaterialProvider.h>
#include <gltfio/materials/uberarchive.h>   // provides UBERARCHIVE_DEFAULT_DATA / SIZE

using namespace filament::gltfio;

// 'engine' is your existing filament::Engine*
MaterialProvider* materialProvider = createUbershaderProvider(
    engine,
    UBERARCHIVE_DEFAULT_DATA,
    UBERARCHIVE_DEFAULT_SIZE
);
```

> **What does this do?** It loads a set of pre-compiled "uber" shaders that can handle all
> standard PBR material configurations found in glTF files (base color, metallic, roughness,
> normal maps, occlusion, emissive, alpha modes, etc.).

---

## Step 3 — Create an AssetLoader

The `AssetLoader` is the main entry point for parsing glTF data. You create one, give it your
engine and material provider, and then ask it to parse GLB buffers.

```cpp
#include <gltfio/AssetLoader.h>

AssetLoader* assetLoader = AssetLoader::create({
    .engine    = engine,            // your existing filament::Engine*
    .materials = materialProvider   // from Step 2
    // .names  = nullptr            // optional: for looking up entities by name
    // .entities = nullptr          // optional: custom EntityManager
});
```

> You typically create **one** `AssetLoader` and reuse it for multiple models.

---

## Step 4 — Parse the GLB into a FilamentAsset

Now feed the raw bytes from Step 1 into the asset loader:

```cpp
#include <gltfio/FilamentAsset.h>

FilamentAsset* asset = assetLoader->createAsset(
    glbBuffer.data(),
    static_cast<uint32_t>(glbBuffer.size())
);

if (asset == nullptr) {
    std::cerr << "ERROR: Failed to parse glTF asset!" << std::endl;
    return;
}
```

**What just happened?**
- gltfio parsed the GLB header and JSON chunk.
- It created Filament entities with `TransformManager` components (the node hierarchy).
- It created `VertexBuffer` and `IndexBuffer` objects for each mesh primitive.
- It created `MaterialInstance` objects using the material provider.
- But **textures are NOT loaded yet** — that's the next step.

> After this call, `glbBuffer` is no longer needed for GLB files. For `.gltf` + separate
> `.bin`/texture files, you would also need to feed external resources (see the advanced note
> at the bottom).

---

## Step 5 — Create Texture Decoders

gltfio uses a plugin system for decoding textures. You create "providers" for each image
format your model might use:

```cpp
#include <gltfio/TextureProvider.h>

// These decode PNG and JPEG images (most common in glTF)
TextureProvider* stbDecoder = createStbProvider(engine);

// This decodes KTX2 / Basis Universal compressed textures (optional but recommended)
TextureProvider* ktxDecoder = createKtx2Provider(engine);
```

> **Why separate providers?** Different image formats need different decoders.
> `createStbProvider` handles PNG and JPEG using the stb_image library.
> `createKtx2Provider` handles GPU-compressed textures (KTX2 with Basis Universal).

---

## Step 6 — Create a ResourceLoader and Load Resources

The `ResourceLoader` takes the parsed asset from Step 4, decodes all its textures, and
uploads everything (vertices, indices, textures) to the GPU.

```cpp
#include <gltfio/ResourceLoader.h>

ResourceLoader* resourceLoader = new ResourceLoader({
    .engine = engine,
    .normalizeSkinningWeights = true   // recommended for robustness
});

// Register the texture decoders from Step 5
resourceLoader->addTextureProvider("image/png",  stbDecoder);
resourceLoader->addTextureProvider("image/jpeg", stbDecoder);
resourceLoader->addTextureProvider("image/ktx2", ktxDecoder);

// This is the synchronous call — it blocks until ALL textures are decoded and uploaded.
bool success = resourceLoader->loadResources(asset);

if (!success) {
    std::cerr << "WARNING: Some resources failed to load." << std::endl;
}
```

**What just happened?**
- All vertex/index data was uploaded to GPU buffers.
- All embedded textures (PNG/JPEG/KTX2 inside the GLB) were decoded and uploaded as
  Filament `Texture` objects.
- Tangent vectors were computed if missing.
- Skinning weights were normalized.

> **Note on `.gltfPath`:** For `.glb` files, you don't need to set `gltfPath` in the
> `ResourceConfiguration` because all data is embedded. If you're loading a `.gltf` file with
> external `.bin` and texture files, set `gltfPath` to the folder containing the `.gltf` file
> so the loader can resolve relative paths:
> ```cpp
> ResourceLoader* resourceLoader = new ResourceLoader({
>     .engine = engine,
>     .gltfPath = "C:/Models/MyModel/scene.gltf",   // <-- path to the .gltf file
>     .normalizeSkinningWeights = true
> });
> ```

---

## Step 7 — Add the Model to Your Scene

Now the asset is fully loaded. Add its entities to your existing `Scene`:

```cpp
// 'scene' is your existing filament::Scene*
scene->addEntities(asset->getEntities(), asset->getEntityCount());
```

That's it! The model's meshes, materials, and textures are now part of your scene and will
be rendered on the next frame.

> **What are these entities?** Each glTF node becomes a Filament entity.
> Some have `Renderable` components (visible meshes), some have `Light` components,
> and all have `Transform` components (position/rotation/scale hierarchy).

---

## Step 8 — Free Temporary Data

After loading is complete, you can free the internal glTF source data that gltfio no longer
needs:

```cpp
asset->releaseSourceData();
```

> **Important:** Call this only AFTER `loadResources()` has finished. After this call,
> you can no longer create new instances from this asset or access raw glTF data.

You can also free the resource loader and texture decoders now:

```cpp
delete resourceLoader;
delete stbDecoder;
delete ktxDecoder;
```

---

## Step 9 — Render as Usual

Nothing changes in your render loop. If you already have:

```cpp
if (renderer->beginFrame(swapChain)) {
    renderer->render(view);
    renderer->endFrame();
}
```

...then the glTF model will appear. Make sure your camera is looking at the model's location
(see [Bonus — Positioning / Scaling the Model](#bonus--positioning--scaling-the-model) below).

---

## Step 10 — Clean Up When Done

When your app shuts down, destroy everything in reverse order:

```cpp
// 1. Remove entities from the scene
scene->removeEntities(asset->getEntities(), asset->getEntityCount());

// 2. Destroy the asset (destroys all Filament objects it created)
assetLoader->destroyAsset(asset);

// 3. Destroy cached materials
materialProvider->destroyMaterials();
delete materialProvider;

// 4. Destroy the asset loader
AssetLoader::destroy(&assetLoader);

// 5. Destroy engine (as you already do)
// engine->destroy(&engine);
```

---

## Complete Minimal Example

Here is a self-contained function you can call from your existing app. It assumes you already
have `engine`, `scene`, `renderer`, `swapChain`, `view`, and a camera set up.

```cpp
#include <gltfio/AssetLoader.h>
#include <gltfio/FilamentAsset.h>
#include <gltfio/MaterialProvider.h>
#include <gltfio/ResourceLoader.h>
#include <gltfio/TextureProvider.h>
#include <gltfio/materials/uberarchive.h>

#include <fstream>
#include <iostream>
#include <vector>

using namespace filament;
using namespace filament::gltfio;

// ── These are the gltfio objects you'll keep alive alongside your engine ──
struct GltfContext {
    MaterialProvider* materialProvider = nullptr;
    AssetLoader*      assetLoader     = nullptr;
    FilamentAsset*    asset           = nullptr;
};

// ── Helper: read a file into a byte buffer ──
static std::vector<uint8_t> readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return {};
    auto size = file.tellg();
    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(size));
    file.read(reinterpret_cast<char*>(buf.data()), size);
    return buf;
}

// ── Call this once after you've created your Engine and Scene ──
GltfContext loadGlb(Engine* engine, Scene* scene, const std::string& glbPath) {
    GltfContext ctx;

    // --- Step 2: MaterialProvider ---
    ctx.materialProvider = createUbershaderProvider(
        engine, UBERARCHIVE_DEFAULT_DATA, UBERARCHIVE_DEFAULT_SIZE);

    // --- Step 3: AssetLoader ---
    ctx.assetLoader = AssetLoader::create({
        .engine    = engine,
        .materials = ctx.materialProvider
    });

    // --- Step 1: Read file ---
    std::vector<uint8_t> buffer = readFile(glbPath);
    if (buffer.empty()) {
        std::cerr << "Failed to open: " << glbPath << std::endl;
        return ctx;
    }

    // --- Step 4: Parse ---
    ctx.asset = ctx.assetLoader->createAsset(buffer.data(),
                                              static_cast<uint32_t>(buffer.size()));
    if (!ctx.asset) {
        std::cerr << "Failed to parse GLB!" << std::endl;
        return ctx;
    }

    // --- Steps 5 & 6: Texture decoders + ResourceLoader ---
    TextureProvider* stbDecoder = createStbProvider(engine);
    TextureProvider* ktxDecoder = createKtx2Provider(engine);

    ResourceLoader* resourceLoader = new ResourceLoader({
        .engine = engine,
        .normalizeSkinningWeights = true
    });
    resourceLoader->addTextureProvider("image/png",  stbDecoder);
    resourceLoader->addTextureProvider("image/jpeg", stbDecoder);
    resourceLoader->addTextureProvider("image/ktx2", ktxDecoder);

    resourceLoader->loadResources(ctx.asset);

    // --- Step 8: Free temporary data ---
    ctx.asset->releaseSourceData();
    delete resourceLoader;
    delete stbDecoder;
    delete ktxDecoder;

    // --- Step 7: Add to scene ---
    scene->addEntities(ctx.asset->getEntities(), ctx.asset->getEntityCount());

    std::cout << "Loaded GLB with " << ctx.asset->getEntityCount() << " entities." << std::endl;
    return ctx;
}

// ── Call this when shutting down ──
void unloadGlb(Engine* engine, Scene* scene, GltfContext& ctx) {
    if (ctx.asset) {
        scene->removeEntities(ctx.asset->getEntities(), ctx.asset->getEntityCount());
        ctx.assetLoader->destroyAsset(ctx.asset);
        ctx.asset = nullptr;
    }
    if (ctx.materialProvider) {
        ctx.materialProvider->destroyMaterials();
        delete ctx.materialProvider;
        ctx.materialProvider = nullptr;
    }
    if (ctx.assetLoader) {
        AssetLoader::destroy(&ctx.assetLoader);
    }
}
```

### How to use in your main:

```cpp
int main() {
    // ... your existing engine/scene/view/camera/light setup ...

    // Load the model — give it the full path to your .glb file
    GltfContext gltf = loadGlb(engine, scene, "C:/Models/DamagedHelmet.glb");

    // ... your render loop ...
    while (running) {
        if (renderer->beginFrame(swapChain)) {
            renderer->render(view);
            renderer->endFrame();
        }
    }

    // Cleanup
    unloadGlb(engine, scene, gltf);
    // ... destroy engine etc. ...
}
```

---

## Bonus — Playing Animations

If your GLB has animations (skeletal or morph target), you can play them:

```cpp
#include <gltfio/Animator.h>

// Get the animator from the asset's instance
Animator* animator = ctx.asset->getInstance()->getAnimator();

// Check how many animations exist
size_t animCount = animator->getAnimationCount();
std::cout << "Animations: " << animCount << std::endl;

for (size_t i = 0; i < animCount; i++) {
    std::cout << "  [" << i << "] " << animator->getAnimationName(i)
              << " (" << animator->getAnimationDuration(i) << "s)" << std::endl;
}

// In your render loop, call these every frame:
float elapsedSeconds = /* your timer */;
animator->applyAnimation(0, elapsedSeconds);    // apply animation index 0
animator->updateBoneMatrices();                  // update bones for skinned meshes
```

---

## Bonus — Positioning / Scaling the Model

The model will appear at whatever position the glTF file defines. If it's too big, too small,
or not centered, you can transform the asset's root entity:

```cpp
#include <filament/TransformManager.h>
#include <math/mat4.h>

using namespace filament::math;

auto& tcm = engine->getTransformManager();
auto root = tcm.getInstance(ctx.asset->getRoot());

// Scale down by 0.5 and move 4 units back on Z
mat4f transform = mat4f::scaling(float3(0.5f)) *
                  mat4f::translation(float3(0.0f, 0.0f, -4.0f));
tcm.setTransform(root, transform);
```

**Tip:** Use `asset->getBoundingBox()` to get the axis-aligned bounding box and auto-center:

```cpp
filament::Aabb aabb = ctx.asset->getBoundingBox();
float3 center = (aabb.min + aabb.max) * 0.5f;
float3 extent = aabb.max - aabb.min;
float maxExtent = std::max({extent.x, extent.y, extent.z});

// Normalize to fit in a 2-unit cube centered at origin
float scale = 2.0f / maxExtent;
mat4f transform = mat4f::scaling(float3(scale)) *
                  mat4f::translation(-center);
tcm.setTransform(root, transform);
```

---

## Common Problems & Fixes

| Problem | Cause | Fix |
|---|---|---|
| **Nothing visible** | Camera not looking at model | Check `getBoundingBox()` to see where the model is, adjust camera |
| **Nothing visible** | Entities not added to scene | Make sure you called `scene->addEntities(...)` |
| **Black model** | No lights in scene | Add a directional or point light, or an IBL (indirect light) |
| **Black model** | MaterialProvider not set up | Ensure you passed a valid `MaterialProvider` to the `AssetLoader` |
| **Missing textures** | Texture providers not registered | Register "image/png" and "image/jpeg" providers before `loadResources()` |
| **Crash on load** | Buffer too small / corrupt file | Verify file size matches buffer size; try a known-good `.glb` |
| **Model at wrong position** | glTF scene root has transform | Use `TransformManager` to reposition the root entity |

---

## CMake / Linker Setup

Add to your `CMakeLists.txt`:

```cmake
# Make sure Filament's include directory is in your search path
target_include_directories(your_app PRIVATE
    ${FILAMENT_DIR}/include
)

# Link these libraries
target_link_libraries(your_app PRIVATE
    filament
    backend
    gltfio
    uberarchive
    utils
    math
)
```

> `${FILAMENT_DIR}` should point to your Filament build output (the `dist` folder if you
> installed, or the `out` folder if building in-tree).

---

## Where to Find Example Models

- **Khronos glTF Sample Models:**
  https://github.com/KhronosGroup/glTF-Sample-Models/tree/main/2.0
  - `DamagedHelmet.glb` — textured PBR helmet (good starter)
  - `BoxTextured.glb` — simple textured box
  - `AnimatedCube.glb` — animated cube
  - `CesiumMan.glb` — skinned animated character

- **This repo includes** `DamagedHelmet` as embedded test data in `samples/` — the gltf_viewer
  sample loads it by default.

---

## Reference Files in This Repo

These are the source files in this Filament repository that demonstrate glTF loading.
Study them for more advanced usage patterns.

| File | Description |
|---|---|
| `libs/gltfio/include/gltfio/AssetLoader.h` | Full API docs + canonical example in the class comment |
| `libs/gltfio/include/gltfio/ResourceLoader.h` | ResourceLoader API (sync + async) |
| `libs/gltfio/include/gltfio/TextureProvider.h` | Texture decoder plugin API |
| `libs/gltfio/include/gltfio/FilamentAsset.h` | Asset query API (entities, bounding box, etc.) |
| `libs/gltfio/include/gltfio/Animator.h` | Animation playback API |
| `ios/samples/hello-gltf/hello-gltf/FilamentView/App.cpp` | Simplest complete example (no FilamentApp dependency) |
| `samples/gltf_viewer.cpp` | Full-featured viewer (async loading, UI, animations) |
| `samples/gltf_instances.cpp` | Instanced rendering of the same glTF model |

---

**That's it!** You now know how to load a `.glb` model into Filament. The key takeaway is the
pipeline: **read file → MaterialProvider → AssetLoader → createAsset → ResourceLoader →
loadResources → addEntities to scene**. Everything else (animations, transforms, cleanup) builds
on top of that core flow.
