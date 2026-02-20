#pragma once

#include <backend/platforms/OpenGLPlatform.h>
#include <backend/DriverEnums.h>

#include <EGL/egl.h>

// Forward declaration
struct wl_display;

namespace platform {

/**
 * Custom Filament OpenGL Platform for RDK/Wayland.
 *
 * CRITICAL: This inherits from OpenGLPlatform (NOT PlatformEGL) and manages
 * all EGL initialization directly using the app's wl_display connection.
 *
 * Why not PlatformEGL?
 * PlatformEGL::createDriver() calls eglGetDisplay(EGL_DEFAULT_DISPLAY) which
 * causes the Mali EGL driver to create a SECOND internal wl_display connection.
 * When our wl_egl_window (from the app's wl_display) is used with EGL surfaces
 * bound to this different internal display, the Wayland assertion fires:
 *   "wl_proxy_set_queue: Assertion `proxy->display == queue->display' failed"
 *
 * Solution: We bypass PlatformEGL entirely and call eglGetDisplay() with our
 * app's wl_display pointer, ensuring a single Wayland connection throughout.
 */
class FilamentPlatformRDK : public filament::backend::OpenGLPlatform {
public:
    FilamentPlatformRDK();
    ~FilamentPlatformRDK() override;

    // --- Platform interface ---
    int getOSVersion() const noexcept override { return 0; }

    filament::backend::Driver* createDriver(
        void* sharedContext,
        const filament::backend::Platform::DriverConfig& config) noexcept override;

    // --- OpenGLPlatform interface (pure virtuals) ---
    void terminate() noexcept override;

    SwapChain* createSwapChain(void* nativeWindow, uint64_t flags) override;
    SwapChain* createSwapChain(uint32_t width, uint32_t height, uint64_t flags) override;
    void destroySwapChain(SwapChain* swapChain) noexcept override;

    bool makeCurrent(ContextType type,
            SwapChain* drawSwapChain,
            SwapChain* readSwapChain) override;

    void commit(SwapChain* swapChain) noexcept override;

    // --- Optional overrides ---
    bool canCreateFence() noexcept override;
    Fence* createFence() noexcept override;
    void destroyFence(Fence* fence) noexcept override;
    filament::backend::FenceStatus waitFence(Fence* fence, uint64_t timeout) noexcept override;

private:
    bool initEGL();

    // Our SwapChain implementation
    struct SwapChainRDK {
        EGLSurface surface = EGL_NO_SURFACE;
        void* nativeWindow = nullptr;
        uint32_t width = 0;
        uint32_t height = 0;
    };

    EGLDisplay mEGLDisplay = EGL_NO_DISPLAY;
    EGLContext mEGLContext = EGL_NO_CONTEXT;
    EGLConfig  mEGLConfig = nullptr;
    EGLSurface mDummySurface = EGL_NO_SURFACE;  // for surfaceless makeCurrent fallback
    wl_display* mWaylandDisplay = nullptr;
};

} // namespace platform
