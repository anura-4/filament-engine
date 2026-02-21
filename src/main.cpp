#include "config.h"

#include "primitives/Primitives.h"
#include "platform/Platform.h"
#include <math/mat4.h>
#include <cmath>
#include <thread>
#include <chrono>

#ifdef PLATFORM_RDK
#include "platform/rdk/FilamentPlatformRDK.h"
#include <GLES3/gl3.h>  // For glFinish()
#endif

using namespace filament;

int main()
{
    printf("=== Filament Test Application Starting ===\n");
#ifdef PLATFORM_RDK
    printf("Build Configuration: RDK Platform (PLATFORM_RDK defined)\n");
#else
    printf("Build Configuration: Windows/Other Platform\n");
#endif
    printf("===========================================\n\n");
    
    // Initialize platform (GLFW on Windows, Wayland on RDK)
    platform::Platform::init();

#ifdef PLATFORM_RDK
    // CRITICAL FIX for RDK/Wayland:
    // Custom Platform that forces synchronous rendering (single-threaded backend)
    // Wayland is NOT thread-safe - the mali-cmar-backe background thread
    // was accessing wl_display proxies from the main thread, causing:
    // "wl_proxy_set_queue: Assertion `proxy->display == queue->display' failed"
    // Solution: Use FilamentPlatformRDK which overrides createDriver() to set
    // AsynchronousMode::NONE in DriverConfig, forcing all rendering on main thread.
    printf("DEBUG: PLATFORM_RDK is defined - creating custom RDK platform\n");
    auto rdkPlatform = new platform::FilamentPlatformRDK();
    printf("DEBUG: Custom RDK platform created: %p\n", rdkPlatform);
    
    // ALSO force single-threaded JobSystem (no parallel work at all)
    Engine::Config engineConfig;
    engineConfig.jobSystemThreadCount = 1;  // Force single thread (no background threads)
    printf("DEBUG: Engine config: jobSystemThreadCount = %d (1 = single-threaded)\n", 
           engineConfig.jobSystemThreadCount);
    
    printf("Creating Filament engine with custom RDK Platform (forces synchronous mode)...\n");
    
    // Also try using feature flag as a backup
    Engine *engine = Engine::Builder()
        .backend(Engine::Backend::OPENGL)
        .featureLevel(Engine::FeatureLevel::FEATURE_LEVEL_1)
        .platform(rdkPlatform)
        .config(&engineConfig)
        .feature("backend.use_command_buffer_pool", false)  // Try disabling async
        .build();
#else
    printf("DEBUG: PLATFORM_RDK is NOT defined - using default platform\n");
    printf("Creating Filament engine (Windows/default platform)...\n");
    
    Engine *engine = Engine::Builder()
        .backend(Engine::Backend::OPENGL)
        .featureLevel(Engine::FeatureLevel::FEATURE_LEVEL_1)
        .build();
#endif

    printf("DEBUG: Engine created, preparing swap chain creation...\n");
    void* nativeWindow = platform::Platform::getNativeWindow();
    printf("DEBUG: Native window handle: %p\n", nativeWindow);
    
    SwapChain* swapChain = engine->createSwapChain(nativeWindow);
    printf("DEBUG: SwapChain created: %p\n", swapChain);

    Renderer* renderer = engine->createRenderer();
    
    // Set clear options - BRIGHT WHITE to test SwapChain presentation
    Renderer::ClearOptions clearOptions;
    clearOptions.clearColor = {0.1f, 0.1f, 0.1f, 1.0f};  // WHITE
    clearOptions.clear = true;
    clearOptions.discard = true;
    renderer->setClearOptions(clearOptions);
    
    View* view = engine->createView();
    Scene* scene = engine->createScene();
    view->setScene(scene);

    Skybox* skybox = Skybox::Builder()
                    .color({0.2f, 0.25f, 0.3f, 1.0f})  // Neutral dark gray-blue
                    .build(*engine);
    scene->setSkybox(skybox);

    // Indirect light (ambient) — required for PBR so unlit faces aren't black
    // Band 0 spherical harmonic = constant ambient from all directions
    static filament::math::float3 harmonics[9] = {};
    harmonics[0] = {0.5f, 0.5f, 0.45f};  // Warm neutral ambient
    IndirectLight* indirectLight = IndirectLight::Builder()
        .irradiance(3, harmonics)
        .intensity(30000.0f)
        .build(*engine);
    scene->setIndirectLight(indirectLight);

    // Configure view rendering options
    view->setPostProcessingEnabled(false);
    view->setShadowingEnabled(false);
    
    std::cout << "View configured: post-processing OFF, shadowing OFF" << std::endl;
    
    Camera* camera = engine->createCamera(utils::EntityManager::get().create());
    // Position camera outside the cube, looking at origin
    camera->lookAt({0, 0, 5}, {0, 0, 0}, {0, 1, 0});  // Camera at z=5, looking at origin
    view->setCamera(camera);

#ifdef PLATFORM_RDK
    // RDK: Fixed window size
    const int width = 1920;
    const int height = 1080;
#else
    // Windows: Query GLFW for framebuffer size
    int width = 800, height = 600;
#endif
    
    view->setViewport(Viewport(0, 0, (uint32_t)width, (uint32_t)height));
    
    std::cout << "Viewport: " << width << "x" << height << std::endl;

    // Use PERSPECTIVE projection for 3D cube
    const float aspect = (float)width / height;
    camera->setProjection(45.0, aspect, 0.1, 100.0);  // 45 degree FOV
    
    std::cout << "Camera: PERSPECTIVE projection, FOV=45" << std::endl;

    // Remove light for unlit material - not needed
    // Add a bright sun light to illuminate the cube
    utils::Entity lightEntity = utils::EntityManager::get().create();
    LightManager::Builder(LightManager::Type::SUN)
        .color(Color::toLinear<ACCURATE>(sRGBColor(1.0f, 1.0f, 0.98f)))
        .intensity(80000)
        .direction({0.6f, -1.0f, -0.8f})
        .castShadows(false)
        .build(*engine, lightEntity);
    scene->addEntity(lightEntity);
    
    std::cout << "Sun light added to scene" << std::endl;

    // Create the cube (now with cleaned up vertex data)
    utils::Entity cubeEntity = Primitives::createCube(engine, scene);
    
    // Flush to ensure all resources are uploaded to GPU
    engine->flushAndWait();
    
    std::cout << "Cube entity created!" << std::endl;
    
    // Verify the triangle is in the scene
    {
        auto& rcm = engine->getRenderableManager();
        auto instance = rcm.getInstance(cubeEntity);
        std::cout << "Cube renderable instance valid: " << (instance.isValid() ? "YES" : "NO") << std::endl;
        if (instance.isValid()) {
            std::cout << "Renderable primitive count: " << rcm.getPrimitiveCount(instance) << std::endl;
        }
    }
    
    // Verify light
    {
        auto& lm = engine->getLightManager();
        if (lm.hasComponent(lightEntity)) {
            std::cout << "Light entity is VALID" << std::endl;
        } else {
            std::cout << "ERROR: Light entity is INVALID!" << std::endl;
        }
    }
    
    std::cout << "Window size: " << width << "x" << height << std::endl;
    std::cout << "Scene total entities: " << scene->getEntityCount() << std::endl;
    std::cout << "Scene renderable count: " << scene->getRenderableCount() << std::endl;
    std::cout << "Camera position: (0, 0, 5), looking at (0, 0, 0)" << std::endl;
    std::cout << "Rendering... Press ESC or close window to exit." << std::endl;

    int frameCount = 0;
    bool reportedFirstFrame = false;
    
    // Get transform manager for rotation
    auto& tcm = engine->getTransformManager();
    tcm.create(cubeEntity);  // Ensure transform component exists
    
    // FPS tracking
#ifdef PLATFORM_RDK
    // RDK: Use simple counter for timing
    int fpsFrameCount = 0;
    int lastFpsFrame = 0;
#else
    // Windows: Use GLFW time
    double lastFpsTime = glfwGetTime();
    int fpsFrameCount = 0;
#endif
    
    std::cout << "Rendering... Press ESC or close window to exit." << std::endl;
    
    while (!platform::Platform::shouldClose())
    {
        platform::Platform::pollEvents();
        
        // Animate rotation
#ifdef PLATFORM_RDK
        double time = frameCount * 0.016; // Approximate time at 60 FPS
#else
        double time = glfwGetTime();
#endif
        
        // FPS calculation - print every second
        fpsFrameCount++;
#ifdef PLATFORM_RDK
        if (frameCount - lastFpsFrame >= 60) { // Approx 1 second at 60 FPS
            std::cout << "FPS: ~" << fpsFrameCount << std::endl;
            fpsFrameCount = 0;
            lastFpsFrame = frameCount;
        }
#else
        if (time - lastFpsTime >= 1.0) {
            std::cout << "FPS: " << fpsFrameCount << std::endl;
            fpsFrameCount = 0;
            lastFpsTime = time;
        }
#endif
        
        auto ti = tcm.getInstance(cubeEntity);
        // Rotate around Y and X axes for 3D effect
        tcm.setTransform(ti, 
            filament::math::mat4f::rotation(time * 0.5, filament::math::float3{0, 1, 0}) *
            filament::math::mat4f::rotation(time * 0.3, filament::math::float3{1, 0, 0}));

        if (renderer->beginFrame(swapChain))
        {
            renderer->render(view);
            renderer->endFrame();
            
#ifdef PLATFORM_RDK
            // CRITICAL: Force synchronous GPU completion
            // This prevents Mali driver from creating background threads
            // by ensuring all GPU work completes on main thread
            glFinish();
#endif
            
            if (!reportedFirstFrame) {
                std::cout << "First frame rendered successfully!" << std::endl;
                reportedFirstFrame = true;
            }
            frameCount++;
        }
        else
        {
            // SwapChain not ready - yield to avoid busy-waiting
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    
    std::cout << "Total frames rendered: " << frameCount << std::endl;

    // Cleanup: Destroy entities first
    scene->remove(cubeEntity);
    scene->remove(lightEntity);
    
    // Destroy renderables and their MaterialInstances
    {
        auto& rcm = engine->getRenderableManager();
        if (rcm.hasComponent(cubeEntity)) {
            auto ri = rcm.getInstance(cubeEntity);
            auto* mi = rcm.getMaterialInstanceAt(ri, 0);
            rcm.destroy(cubeEntity);
            engine->destroy(mi);
        }
    }
    
    engine->destroy(cubeEntity);
    engine->destroy(lightEntity);
    
    // Cleanup material before destroying engine
    Primitives::cleanup(engine);
    
    engine->destroy(indirectLight);
    engine->destroy(swapChain);
    engine->destroy(renderer);
    engine->destroy(skybox);
    engine->destroy(view);
    engine->destroy(scene);
    engine->destroyCameraComponent(camera->getEntity());
    
    utils::EntityManager::get().destroy(camera->getEntity());
    
    Engine::destroy(&engine);

#ifdef PLATFORM_RDK
    // Clean up custom platform (must be done AFTER destroying engine)
    delete rdkPlatform;
    rdkPlatform = nullptr;
#endif

    // Shutdown platform (cleanup GLFW on Windows, Wayland on RDK)
    platform::Platform::shutdown();

    return 0;
}