#include "platform/Platform.h"

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <iostream>

#include <wayland-client.h>
#include <wayland-egl.h>
#include <simpleshell-client-protocol.h>

namespace platform
{
    // Wayland globals
    static wl_display* g_wlDisplay = nullptr;
    static wl_compositor* g_wlCompositor = nullptr;
    static wl_simple_shell* g_wlSimpleShell = nullptr;
    static wl_surface* g_wlSurface = nullptr;
    static wl_registry* g_wlRegistry = nullptr;
    
    // EGL window - surface is created here, but EGL display/context
    // is managed by FilamentPlatformRDK to avoid dual wl_display connections
    static wl_egl_window* g_wlEglWindow = nullptr;

    // Window / render properties
    // Render at 720p to reduce fill-rate pressure on Mali GPU (~2.25x fewer pixels)
    // Westeros compositor will upscale to native 1080p via set_geometry
    static const int RENDER_WIDTH  = 1920;
    static const int RENDER_HEIGHT = 1080;
    static const int DISPLAY_WIDTH  = 1920;
    static const int DISPLAY_HEIGHT = 1080;

    // Frame counter for auto-exit
    static int g_frameCount = 0;
    static const int MAX_FRAMES = 600; // 10 seconds at 60 FPS

    // Westeros simple shell listener callbacks
    static void wlSimpleShellSurfaceId(void* data, struct wl_simple_shell* shell,
                                      struct wl_surface* surface, uint32_t surfaceId)
    {
        printf("[RDK Platform] Simple shell surface ID: %u\n", surfaceId);
        
        // Name the surface
        char name[64];
        snprintf(name, sizeof(name), "filament-rdk-app-%x", surfaceId);
        wl_simple_shell_set_name(shell, surfaceId, name);

        // Tell Westeros to scale the 720p surface to fill the 1080p display
        // This avoids black bars — the compositor hardware-scales the buffer
        wl_simple_shell_set_geometry(shell, surfaceId, 0, 0, DISPLAY_WIDTH, DISPLAY_HEIGHT);
        wl_simple_shell_set_visible(shell, surfaceId, 1);
        printf("[RDK Platform] Set geometry: %dx%d (upscaled from %dx%d)\n",
               DISPLAY_WIDTH, DISPLAY_HEIGHT, RENDER_WIDTH, RENDER_HEIGHT);
    }

    static void wlSimpleShellSurfaceCreated(void* data, struct wl_simple_shell* shell,
                                           uint32_t surfaceId, const char* name)
    {
        printf("[RDK Platform] Surface created: %u name: %s\n", surfaceId, name);
    }

    static void wlSimpleShellSurfaceDestroyed(void* data, struct wl_simple_shell* shell,
                                             uint32_t surfaceId, const char* name)
    {
        printf("[RDK Platform] Surface destroyed: %u name: %s\n", surfaceId, name);
    }

    static void wlSimpleShellSurfaceStatus(void* data, struct wl_simple_shell* shell,
                                          uint32_t surfaceId, const char* name,
                                          uint32_t visible, int32_t x, int32_t y,
                                          int32_t width, int32_t height,
                                          wl_fixed_t opacity, wl_fixed_t zorder)
    {
        // Status callback
    }

    static void wlSimpleShellGetSurfacesDone(void* data, struct wl_simple_shell* shell)
    {
        printf("[RDK Platform] Get surfaces done\n");
    }

    static const struct wl_simple_shell_listener wlSimpleShellListener =
    {
        wlSimpleShellSurfaceId,
        wlSimpleShellSurfaceCreated,
        wlSimpleShellSurfaceDestroyed,
        wlSimpleShellSurfaceStatus,
        wlSimpleShellGetSurfacesDone
    };

    // Wayland registry listener callbacks
    static void wlRegistryHandleGlobal(void* data, struct wl_registry* registry,
                                      uint32_t id, const char* interface, uint32_t version)
    {
        printf("[RDK Platform] Registry: id=%u interface=%s version=%u\n", id, interface, version);

        if (strcmp(interface, "wl_compositor") == 0)
        {
            g_wlCompositor = static_cast<wl_compositor*>(
                wl_registry_bind(registry, id, &wl_compositor_interface, 1));
            printf("[RDK Platform] Bound wl_compositor: %p\n", g_wlCompositor);
        }
        else if (strcmp(interface, "wl_simple_shell") == 0)
        {
            g_wlSimpleShell = static_cast<wl_simple_shell*>(
                wl_registry_bind(registry, id, &wl_simple_shell_interface, 1));
            printf("[RDK Platform] Bound wl_simple_shell: %p\n", g_wlSimpleShell);
            wl_simple_shell_add_listener(g_wlSimpleShell, &wlSimpleShellListener, nullptr);
        }
    }

    static void wlRegistryHandleGlobalRemove(void* data, struct wl_registry* registry, uint32_t name)
    {
        // Handle global removal if needed
    }

    static const struct wl_registry_listener wlRegistryListener =
    {
        wlRegistryHandleGlobal,
        wlRegistryHandleGlobalRemove
    };

    // NOTE: EGL initialization has been moved to FilamentPlatformRDK::initEGL()
    // to ensure Filament uses the SAME wl_display as our Wayland surface.
    // Previously, PlatformEGL::createDriver() would call eglGetDisplay(EGL_DEFAULT_DISPLAY)
    // creating a second internal wl_display, causing the assertion:
    //   "wl_proxy_set_queue: Assertion `proxy->display == queue->display' failed"

    // Create Wayland window - EGL already initialized
    static void createSurface()
    {
        printf("[RDK Platform] Creating Wayland surface...\n");

        // Create Wayland surface from compositor
        g_wlSurface = wl_compositor_create_surface(g_wlCompositor);
        if (!g_wlSurface)
        {
            fprintf(stderr, "[RDK Platform] ERROR: Failed to create Wayland surface\n");
            exit(EXIT_FAILURE);
        }
        printf("[RDK Platform] Wayland surface created: %p\n", g_wlSurface);

        // Create EGL window from Wayland surface
        // Create EGL window at render resolution (720p)
        // Westeros set_geometry will upscale to display resolution (1080p)
        g_wlEglWindow = wl_egl_window_create(g_wlSurface, RENDER_WIDTH, RENDER_HEIGHT);
        if (!g_wlEglWindow)
        {
            fprintf(stderr, "[RDK Platform] ERROR: Failed to create wl_egl_window\n");
            exit(EXIT_FAILURE);
        }
        printf("[RDK Platform] wl_egl_window created: %p (%dx%d, display %dx%d)\n", 
               g_wlEglWindow, RENDER_WIDTH, RENDER_HEIGHT, DISPLAY_WIDTH, DISPLAY_HEIGHT);
    }

    // Platform interface implementation
    void Platform::init()
    {
        printf("[RDK Platform] Initializing RDK platform...\n");

        // Set XDG_RUNTIME_DIR for Wayland
        setenv("XDG_RUNTIME_DIR", "/tmp", 0);
        
        // Ensure WAYLAND_DISPLAY is set
        if (!getenv("WAYLAND_DISPLAY")) {
            setenv("WAYLAND_DISPLAY", "wayland-0", 1);
        }

        // Connect to Wayland display
        g_wlDisplay = wl_display_connect(nullptr);
        if (!g_wlDisplay)
        {
            fprintf(stderr, "[RDK Platform] ERROR: Failed to connect to Wayland display\n");
            exit(EXIT_FAILURE);
        }
        printf("[RDK Platform] Connected to Wayland display: %p\n", g_wlDisplay);

        // Get registry and bind protocols
        g_wlRegistry = wl_display_get_registry(g_wlDisplay);
        if (!g_wlRegistry)
        {
            fprintf(stderr, "[RDK Platform] ERROR: Failed to get Wayland registry\n");
            exit(EXIT_FAILURE);
        }

        wl_registry_add_listener(g_wlRegistry, &wlRegistryListener, nullptr);
        wl_display_roundtrip(g_wlDisplay);

        // Verify we have required protocols
        if (!g_wlCompositor)
        {
            fprintf(stderr, "[RDK Platform] ERROR: wl_compositor not available\n");
            exit(EXIT_FAILURE);
        }
        if (!g_wlSimpleShell)
        {
            fprintf(stderr, "[RDK Platform] ERROR: wl_simple_shell not available\n");
            exit(EXIT_FAILURE);
        }

        // Create Wayland surface and window
        // NOTE: EGL is NOT initialized here - FilamentPlatformRDK handles it
        // in createDriver() using our g_wlDisplay to avoid dual wl_display issue
        createSurface();

        printf("[RDK Platform] Platform initialization complete\n");
        printf("[RDK Platform] Wayland display=%p ready for FilamentPlatformRDK\n", g_wlDisplay);
    }

    void Platform::shutdown()
    {
        printf("[RDK Platform] Shutting down...\n");

        // Destroy Wayland resources
        if (g_wlEglWindow)
        {
            wl_egl_window_destroy(g_wlEglWindow);
            g_wlEglWindow = nullptr;
        }

        if (g_wlSurface)
        {
            wl_surface_destroy(g_wlSurface);
            g_wlSurface = nullptr;
        }

        // NOTE: EGL termination is handled by FilamentPlatformRDK::terminate()

        if (g_wlRegistry)
        {
            wl_registry_destroy(g_wlRegistry);
            g_wlRegistry = nullptr;
        }

        if (g_wlDisplay)
        {
            wl_display_disconnect(g_wlDisplay);
            g_wlDisplay = nullptr;
        }

        printf("[RDK Platform] Shutdown complete\n");
    }

    void* Platform::getNativeWindow()
    {
        return static_cast<void*>(g_wlEglWindow);
    }

    void Platform::pollEvents()
    {
        // Now that Filament runs in SYNCHRONOUS mode (main thread only),
        // we can safely dispatch and flush Wayland events
        wl_display_dispatch_pending(g_wlDisplay);
        wl_display_flush(g_wlDisplay);
    }

    bool Platform::shouldClose()
    {
        // Run indefinitely until the process is killed externally
        return false;
    }
}

// Getter for FilamentPlatformRDK to access the app's single Wayland display
// This ensures only ONE wl_display connection is used throughout the app
wl_display* getRDKWaylandDisplay() {
    return platform::g_wlDisplay;
}
