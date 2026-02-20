#include "FilamentPlatformRDK.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <wayland-client.h>

// Access the app's single Wayland display (from PlatformRDK.cpp)
extern struct wl_display* getRDKWaylandDisplay();

namespace platform {

FilamentPlatformRDK::FilamentPlatformRDK() {
    printf("[RDK Platform] FilamentPlatformRDK object constructed (OpenGLPlatform-based)\n");
}

FilamentPlatformRDK::~FilamentPlatformRDK() {
    printf("[RDK Platform] FilamentPlatformRDK object destructed\n");
}

bool FilamentPlatformRDK::initEGL() {
    mWaylandDisplay = getRDKWaylandDisplay();
    if (!mWaylandDisplay) {
        fprintf(stderr, "[RDK Platform] ERROR: No Wayland display available!\n");
        return false;
    }
    printf("[RDK Platform] Using app's wl_display: %p (single connection, no mismatch)\n",
           mWaylandDisplay);

    // Get EGL display from OUR Wayland display - this is the key fix!
    // By passing our wl_display directly, the Mali EGL driver will NOT create
    // a second internal wl_display connection.
    mEGLDisplay = eglGetDisplay(reinterpret_cast<EGLNativeDisplayType>(mWaylandDisplay));
    if (mEGLDisplay == EGL_NO_DISPLAY) {
        fprintf(stderr, "[RDK Platform] ERROR: eglGetDisplay() failed\n");
        return false;
    }

    EGLint major, minor;
    if (!eglInitialize(mEGLDisplay, &major, &minor)) {
        fprintf(stderr, "[RDK Platform] ERROR: eglInitialize() failed (error=0x%x)\n",
                eglGetError());
        return false;
    }
    printf("[RDK Platform] EGL initialized: version %d.%d, display=%p\n",
           major, minor, mEGLDisplay);

    // Bind to OpenGL ES API
    if (!eglBindAPI(EGL_OPENGL_ES_API)) {
        fprintf(stderr, "[RDK Platform] ERROR: eglBindAPI(EGL_OPENGL_ES_API) failed\n");
        return false;
    }

    // Choose EGL config for OpenGL ES 3.x with window surface support
    EGLint configAttribs[] = {
        EGL_SURFACE_TYPE,    EGL_WINDOW_BIT | EGL_PBUFFER_BIT,
        EGL_RED_SIZE,        8,
        EGL_GREEN_SIZE,      8,
        EGL_BLUE_SIZE,       8,
        EGL_ALPHA_SIZE,      8,
        EGL_DEPTH_SIZE,      24,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR,
        EGL_NONE
    };

    EGLint numConfigs = 0;
    if (!eglChooseConfig(mEGLDisplay, configAttribs, &mEGLConfig, 1, &numConfigs) ||
        numConfigs == 0) {
        fprintf(stderr, "[RDK Platform] ERROR: eglChooseConfig() failed (error=0x%x)\n",
                eglGetError());
        return false;
    }
    printf("[RDK Platform] EGL config chosen: %p (%d configs available)\n",
           mEGLConfig, numConfigs);

    // Create OpenGL ES 3.2 context (Mali-G31 supports ES 3.2)
    EGLint contextAttribs[] = {
        EGL_CONTEXT_MAJOR_VERSION, 3,
        EGL_CONTEXT_MINOR_VERSION, 2,
        EGL_NONE
    };

    mEGLContext = eglCreateContext(mEGLDisplay, mEGLConfig, EGL_NO_CONTEXT, contextAttribs);
    if (mEGLContext == EGL_NO_CONTEXT) {
        // Fall back to ES 3.0 if 3.2 isn't available
        printf("[RDK Platform] ES 3.2 context failed, trying ES 3.0...\n");
        EGLint contextAttribs30[] = {
            EGL_CONTEXT_MAJOR_VERSION, 3,
            EGL_CONTEXT_MINOR_VERSION, 0,
            EGL_NONE
        };
        mEGLContext = eglCreateContext(mEGLDisplay, mEGLConfig, EGL_NO_CONTEXT, contextAttribs30);
    }
    if (mEGLContext == EGL_NO_CONTEXT) {
        fprintf(stderr, "[RDK Platform] ERROR: eglCreateContext() failed (error=0x%x)\n",
                eglGetError());
        return false;
    }
    printf("[RDK Platform] EGL context created: %p\n", mEGLContext);

    // Create a small dummy pbuffer surface for when no swap chain is bound.
    // This is needed because some operations require a current surface.
    EGLint pbufferAttribs[] = {
        EGL_WIDTH, 1,
        EGL_HEIGHT, 1,
        EGL_NONE
    };
    mDummySurface = eglCreatePbufferSurface(mEGLDisplay, mEGLConfig, pbufferAttribs);
    if (mDummySurface == EGL_NO_SURFACE) {
        printf("[RDK Platform] Warning: Could not create dummy pbuffer surface (error=0x%x)\n",
               eglGetError());
        // Not fatal - we'll use surfaceless context if available
    }

    // Make context current with dummy surface (Filament expects active GL context)
    EGLSurface surface = (mDummySurface != EGL_NO_SURFACE) ? mDummySurface : EGL_NO_SURFACE;
    if (!eglMakeCurrent(mEGLDisplay, surface, surface, mEGLContext)) {
        fprintf(stderr, "[RDK Platform] ERROR: eglMakeCurrent() failed (error=0x%x)\n",
                eglGetError());
        return false;
    }
    printf("[RDK Platform] EGL context made current\n");

    return true;
}

filament::backend::Driver* FilamentPlatformRDK::createDriver(
    void* sharedContext,
    const filament::backend::Platform::DriverConfig& config) noexcept
{
    printf("\n=== FilamentPlatformRDK::createDriver() CALLED ===\n");
    printf("[RDK Platform] This is the OpenGLPlatform-based implementation\n");
    printf("[RDK Platform] Received DriverConfig:\n");
    printf("[RDK Platform]   asynchronousMode = %d (0=NONE, 1=DEDICATED, 2=AMORTIZED)\n",
           static_cast<int>(config.asynchronousMode));

    // Step 1: Initialize EGL with our app's wl_display
    if (!initEGL()) {
        fprintf(stderr, "[RDK Platform] FATAL: EGL initialization failed!\n");
        return nullptr;
    }

    // Step 2: Force synchronous mode for Wayland thread-safety
    auto modifiedConfig = config;
    modifiedConfig.asynchronousMode = filament::backend::AsynchronousMode::NONE;

    printf("[RDK Platform] OVERRIDING to SYNCHRONOUS mode (Wayland thread-safety)\n");
    printf("[RDK Platform] Modified asynchronousMode: %d (MUST be 0 for Wayland)\n",
           static_cast<int>(modifiedConfig.asynchronousMode));
    printf("===================================================\n\n");

    // Step 3: Create the OpenGL driver using our platform
    // createDefaultDriver() is the factory method provided by OpenGLPlatform
    return OpenGLPlatform::createDefaultDriver(this, sharedContext, modifiedConfig);
}

void FilamentPlatformRDK::terminate() noexcept {
    printf("[RDK Platform] Terminating EGL...\n");

    eglMakeCurrent(mEGLDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);

    if (mDummySurface != EGL_NO_SURFACE) {
        eglDestroySurface(mEGLDisplay, mDummySurface);
        mDummySurface = EGL_NO_SURFACE;
    }

    if (mEGLContext != EGL_NO_CONTEXT) {
        eglDestroyContext(mEGLDisplay, mEGLContext);
        mEGLContext = EGL_NO_CONTEXT;
    }

    if (mEGLDisplay != EGL_NO_DISPLAY) {
        eglTerminate(mEGLDisplay);
        mEGLDisplay = EGL_NO_DISPLAY;
    }

    printf("[RDK Platform] EGL terminated\n");
}

filament::backend::OpenGLPlatform::SwapChain* FilamentPlatformRDK::createSwapChain(
    void* nativeWindow, uint64_t flags)
{
    printf("[RDK Platform] createSwapChain(nativeWindow=%p, flags=0x%llx)\n",
           nativeWindow, (unsigned long long)flags);

    auto* sc = new SwapChainRDK();
    sc->nativeWindow = nativeWindow;

    // Create EGL window surface from the native window (wl_egl_window)
    // Both the wl_egl_window and our EGLDisplay share the same wl_display!
    sc->surface = eglCreateWindowSurface(
        mEGLDisplay, mEGLConfig,
        reinterpret_cast<EGLNativeWindowType>(nativeWindow),
        nullptr);

    if (sc->surface == EGL_NO_SURFACE) {
        fprintf(stderr, "[RDK Platform] ERROR: eglCreateWindowSurface failed (error=0x%x)\n",
                eglGetError());
        delete sc;
        return nullptr;
    }

    // Query the actual surface dimensions
    eglQuerySurface(mEGLDisplay, sc->surface, EGL_WIDTH, (EGLint*)&sc->width);
    eglQuerySurface(mEGLDisplay, sc->surface, EGL_HEIGHT, (EGLint*)&sc->height);

    printf("[RDK Platform] SwapChain created: surface=%p (%ux%u)\n",
           sc->surface, sc->width, sc->height);

    return reinterpret_cast<SwapChain*>(sc);
}

filament::backend::OpenGLPlatform::SwapChain* FilamentPlatformRDK::createSwapChain(
    uint32_t width, uint32_t height, uint64_t flags)
{
    printf("[RDK Platform] createSwapChain(headless %ux%u, flags=0x%llx)\n",
           width, height, (unsigned long long)flags);

    auto* sc = new SwapChainRDK();
    sc->width = width;
    sc->height = height;

    // Create a pbuffer surface for headless rendering
    EGLint pbufferAttribs[] = {
        EGL_WIDTH, (EGLint)width,
        EGL_HEIGHT, (EGLint)height,
        EGL_NONE
    };
    sc->surface = eglCreatePbufferSurface(mEGLDisplay, mEGLConfig, pbufferAttribs);

    if (sc->surface == EGL_NO_SURFACE) {
        fprintf(stderr, "[RDK Platform] ERROR: eglCreatePbufferSurface failed (error=0x%x)\n",
                eglGetError());
        delete sc;
        return nullptr;
    }

    printf("[RDK Platform] Headless SwapChain created: surface=%p\n", sc->surface);
    return reinterpret_cast<SwapChain*>(sc);
}

void FilamentPlatformRDK::destroySwapChain(SwapChain* swapChain) noexcept {
    auto* sc = reinterpret_cast<SwapChainRDK*>(swapChain);
    if (sc) {
        printf("[RDK Platform] Destroying SwapChain: surface=%p\n", sc->surface);
        if (sc->surface != EGL_NO_SURFACE) {
            // Make sure this surface isn't current before destroying
            eglMakeCurrent(mEGLDisplay, mDummySurface, mDummySurface, mEGLContext);
            eglDestroySurface(mEGLDisplay, sc->surface);
        }
        delete sc;
    }
}

bool FilamentPlatformRDK::makeCurrent(ContextType type,
    SwapChain* drawSwapChain, SwapChain* readSwapChain)
{
    auto* drawSC = reinterpret_cast<SwapChainRDK*>(drawSwapChain);
    auto* readSC = reinterpret_cast<SwapChainRDK*>(readSwapChain);

    EGLSurface drawSurface = drawSC ? drawSC->surface : mDummySurface;
    EGLSurface readSurface = readSC ? readSC->surface : mDummySurface;

    // Fallback if dummy surface also unavailable
    if (drawSurface == EGL_NO_SURFACE) drawSurface = EGL_NO_SURFACE;
    if (readSurface == EGL_NO_SURFACE) readSurface = EGL_NO_SURFACE;

    EGLBoolean success = eglMakeCurrent(mEGLDisplay, drawSurface, readSurface, mEGLContext);
    if (!success) {
        fprintf(stderr, "[RDK Platform] ERROR: eglMakeCurrent failed (error=0x%x)\n",
                eglGetError());
        return false;
    }
    return true;
}

void FilamentPlatformRDK::commit(SwapChain* swapChain) noexcept {
    auto* sc = reinterpret_cast<SwapChainRDK*>(swapChain);
    if (sc && sc->surface != EGL_NO_SURFACE) {
        EGLBoolean success = eglSwapBuffers(mEGLDisplay, sc->surface);
        if (!success) {
            EGLint error = eglGetError();
            if (error != EGL_SUCCESS) {
                fprintf(stderr, "[RDK Platform] eglSwapBuffers failed (error=0x%x)\n", error);
            }
        }
    }
}

// --- Fence support ---
// RDK SDK libEGL only exports EGL 1.4 symbols (no eglCreateSync/eglDestroySync/eglClientWaitSync).
// We use eglGetProcAddress to load the KHR extension variants at runtime.

typedef EGLSyncKHR (EGLAPIENTRYP PFNEGLCREATESYNCKHRPROC)(EGLDisplay, EGLenum, const EGLAttrib*);
typedef EGLBoolean (EGLAPIENTRYP PFNEGLDESTROYSYNCKHRPROC)(EGLDisplay, EGLSyncKHR);
typedef EGLint     (EGLAPIENTRYP PFNEGLCLIENTWAITSYNCKHRPROC)(EGLDisplay, EGLSyncKHR, EGLint, EGLTimeKHR);

static PFNEGLCREATESYNCKHRPROC s_eglCreateSyncKHR = nullptr;
static PFNEGLDESTROYSYNCKHRPROC s_eglDestroySyncKHR = nullptr;
static PFNEGLCLIENTWAITSYNCKHRPROC s_eglClientWaitSyncKHR = nullptr;
static bool s_fenceFuncsLoaded = false;

static bool loadFenceFunctions() {
    if (s_fenceFuncsLoaded) return (s_eglCreateSyncKHR != nullptr);
    s_fenceFuncsLoaded = true;
    s_eglCreateSyncKHR = (PFNEGLCREATESYNCKHRPROC)eglGetProcAddress("eglCreateSyncKHR");
    s_eglDestroySyncKHR = (PFNEGLDESTROYSYNCKHRPROC)eglGetProcAddress("eglDestroySyncKHR");
    s_eglClientWaitSyncKHR = (PFNEGLCLIENTWAITSYNCKHRPROC)eglGetProcAddress("eglClientWaitSyncKHR");
    if (s_eglCreateSyncKHR && s_eglDestroySyncKHR && s_eglClientWaitSyncKHR) {
        printf("[RDK Platform] EGL fence sync functions loaded via eglGetProcAddress\n");
        return true;
    }
    printf("[RDK Platform] EGL fence sync not available, fences disabled\n");
    s_eglCreateSyncKHR = nullptr;
    return false;
}

bool FilamentPlatformRDK::canCreateFence() noexcept {
    return loadFenceFunctions();
}

FilamentPlatformRDK::Fence* FilamentPlatformRDK::createFence() noexcept {
    if (!s_eglCreateSyncKHR) return nullptr;
    // EGL_SYNC_FENCE_KHR = 0x30F9
    EGLSyncKHR sync = s_eglCreateSyncKHR(mEGLDisplay, 0x30F9, nullptr);
    if (sync == EGL_NO_SYNC_KHR) {
        return nullptr;
    }
    return reinterpret_cast<Fence*>(sync);
}

void FilamentPlatformRDK::destroyFence(Fence* fence) noexcept {
    if (fence && s_eglDestroySyncKHR) {
        s_eglDestroySyncKHR(mEGLDisplay, reinterpret_cast<EGLSyncKHR>(fence));
    }
}

filament::backend::FenceStatus FilamentPlatformRDK::waitFence(
    Fence* fence, uint64_t timeout) noexcept
{
    using filament::backend::FenceStatus;
    if (!fence || !s_eglClientWaitSyncKHR) {
        return FenceStatus::ERROR;
    }

    // EGL_SYNC_FLUSH_COMMANDS_BIT_KHR = 0x0001
    EGLint result = s_eglClientWaitSyncKHR(
        mEGLDisplay, reinterpret_cast<EGLSyncKHR>(fence),
        0x0001, (EGLTimeKHR)timeout);

    // EGL_CONDITION_SATISFIED_KHR = 0x30F6, EGL_ALREADY_SIGNALED_KHR = 0x30F4
    // EGL_TIMEOUT_EXPIRED_KHR = 0x30F5
    if (result == 0x30F6 || result == 0x30F4) {
        return FenceStatus::CONDITION_SATISFIED;
    } else if (result == 0x30F5) {
        return FenceStatus::TIMEOUT_EXPIRED;
    }
    return FenceStatus::ERROR;
}

} // namespace platform
