cmake_minimum_required(VERSION 3.15)
project(filament_test)

# Platform selection (required)
set(PLATFORM "" CACHE STRING "Target platform: windows, rdk")

if(NOT PLATFORM)
    message(FATAL_ERROR "PLATFORM not specified. Use -DPLATFORM=windows or -DPLATFORM=rdk")
endif()

set(DEPS ${CMAKE_SOURCE_DIR}/../dependencies)

# Common sources (platform-independent)
set(COMMON_SOURCES
    config.h 
    primitives/Primitives.h
    primitives/Primitives.cpp
    platform/Platform.h
    gltf/GltfLoader.h
    gltf/GltfLoader.cpp
    main.cpp 
)

# Platform-specific sources
if(PLATFORM STREQUAL "windows")
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
    set(PLATFORM_SOURCES platform/windows/PlatformWindows.cpp)
    # Windows: use desktop-compiled material resources
    set(MATERIAL_SOURCES
        materials/Windows/resources.c
        materials/Windows/resources.h
    )
    
elseif(PLATFORM STREQUAL "rdk")
    # RDK platform for ARM32 with Wayland/EGL
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(PLATFORM_SOURCES 
        platform/rdk/PlatformRDK.cpp
        platform/rdk/FilamentPlatformRDK.cpp
    )
    # RDK: use mobile-compiled material resources (shader model 0x2 for OpenGL ES)
    set(MATERIAL_SOURCES
        materials/RDK/resources.c
        materials/RDK/resources.h
    )
    
else()
    message(FATAL_ERROR "Unsupported platform: ${PLATFORM}. Supported platforms: windows, rdk")
endif()

# Create executable
add_executable(filament_test 
    ${COMMON_SOURCES}
    ${PLATFORM_SOURCES}
    ${MATERIAL_SOURCES}
)

# Platform-specific configuration
if(PLATFORM STREQUAL "windows")
    target_compile_definitions(filament_test PRIVATE)
    
    target_include_directories(filament_test PRIVATE
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/materials/Windows
        ${DEPS}/${PLATFORM}
        ${DEPS}/${PLATFORM}/FILAMENT/include
    )
    
    target_link_directories(filament_test PRIVATE
        ${DEPS}/${PLATFORM}/GLFW/lib
        ${DEPS}/${PLATFORM}/FILAMENT/lib
    )
    
    target_link_libraries(filament_test PRIVATE
        filament 
        backend 
        bluegl 
        bluevk
        filabridge 
        filaflat 
        utils 
        geometry 
        smol-v 
        ibl 
        abseil 
        shaders 
        zstd
        matdbg
        glfw3_mt 
        opengl32 
        gdi32 
        user32 
        shell32
        shlwapi
        gltfio_core
        uberarchive
        uberzlib
        stb
        ktxreader
        basis_transcoder
        image
        dracodec
        meshoptimizer
    )
    
elseif(PLATFORM STREQUAL "rdk")
    # Define PLATFORM_RDK for conditional compilation
    target_compile_definitions(filament_test PRIVATE PLATFORM_RDK)
    
    target_include_directories(filament_test PRIVATE
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/materials/RDK
        ${DEPS}/rdk/FILAMENT/include
    )
    
    target_link_directories(filament_test PRIVATE
        ${DEPS}/rdk/FILAMENT/lib
    )
    
    # Link Filament libraries (static .a files)
    # Use --start-group/--end-group to resolve circular dependencies between static libs
    target_link_libraries(filament_test PRIVATE
        -Wl,--start-group
        # Filament core libraries
        filament
        backend
        filabridge
        filaflat
        utils
        geometry
        math
        ibl
        # glTF loading libraries
        gltfio_core
        uberarchive
        uberzlib
        ktxreader
        image
        # Third-party dependencies (required by gltfio_core and geometry)
        dracodec
        stb
        meshoptimizer
        basis_transcoder
        mikktspace
        -Wl,--end-group
        # System libraries for Wayland/EGL
        wayland-client
        wayland-egl
        westeros_simpleshell_client
        EGL
        GLESv2
        # Compression library (required by Filament)
        zstd
        # Standard system libraries
        pthread
        dl
    )
endif()

add_custom_command(TARGET filament_test POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/../assets"
        "$<TARGET_FILE_DIR:filament_test>/assets"
    COMMENT "Copying assets to output directory"
)

