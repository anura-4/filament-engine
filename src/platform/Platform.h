#pragma once

namespace platform
{
    class Platform
    {
    public:
        // Initialize platform (window system, graphics context)
        static void init();
        
        // Shutdown platform
        static void shutdown();
        
        // Get native window handle (HWND on Windows, wl_egl_window* on RDK)
        static void* getNativeWindow();
        
        // Poll platform events (GLFW on Windows, Wayland on RDK)
        static void pollEvents();
        
        // Check if application should close
        static bool shouldClose();
    };
}
