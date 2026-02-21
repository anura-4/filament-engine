#pragma once

#include <iostream>

// Platform-specific includes
#ifndef PLATFORM_RDK
#include <GLFW/glfw3.h>
#endif

#include "platform/Platform.h"

#include <filament/FilamentAPI.h>
#include <filament/Engine.h>
#include <filament/Renderer.h>
#include <filament/View.h>
#include <filament/Scene.h>
#include <filament/Skybox.h>
#include <filament/Viewport.h>
#include <filament/SwapChain.h>
#include <filament/Camera.h>
#include <filament/Material.h>
#include <filament/MaterialInstance.h>
#include <filament/LightManager.h>
#include <filament/IndirectLight.h>
#include <filament/RenderableManager.h>
#include <filament/TransformManager.h>
#include <backend/DriverEnums.h>
#include <utils/EntityManager.h>