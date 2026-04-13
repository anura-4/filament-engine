// Prevent Windows.h min/max macros from conflicting with std::min/max
#define NOMINMAX
#define GLFW_EXPOSE_NATIVE_WIN32

#include <cstdio>
#include <windows.h>
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include "platform/Platform.h"

namespace platform
{
    // Store GLFW window globally for platform access
    static GLFWwindow* g_window = nullptr;

    void Platform::init()
    {
        // Initialize GLFW
        if (!glfwInit())
        {
            fprintf(stderr, "[Windows Platform] ERROR: Failed to initialize GLFW\n");
            exit(EXIT_FAILURE);
        }

        // Let Filament manage its own OpenGL context via BlueGL
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
        glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_TRUE);

        g_window = glfwCreateWindow(800, 600, "Filament Test", nullptr, nullptr);
        if (!g_window)
        {
            fprintf(stderr, "[Windows Platform] ERROR: Failed to create GLFW window\n");
            glfwTerminate();
            exit(EXIT_FAILURE);
        }

        printf("[Windows Platform] GLFW window created\n");
    }

    void Platform::shutdown()
    {
        if (g_window)
        {
            glfwDestroyWindow(g_window);
            g_window = nullptr;
        }
        glfwTerminate();
        printf("[Windows Platform] Shutdown complete\n");
    }

    void* Platform::getNativeWindow()
    {
        if (!g_window)
        {
            fprintf(stderr, "[Windows Platform] ERROR: Window not initialized\n");
            return nullptr;
        }

        HWND hwnd = glfwGetWin32Window(g_window);
        return static_cast<void*>(hwnd);
    }

    void Platform::pollEvents()
    {
        glfwPollEvents();
    }

    bool Platform::shouldClose()
    {
        if (!g_window)
            return true;

        // Check for close request or ESC key
        if (glfwWindowShouldClose(g_window))
            return true;

        if (glfwGetKey(g_window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            return true;

        return false;
    }
}
