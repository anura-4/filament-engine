# CMake Toolchain file for RDK ARM32 cross-compilation
# This toolchain is designed to be used with the RDK SDK environment

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR armv7)

# Parse compiler from CC/CXX environment variable (first word only)
if(DEFINED ENV{CC})
    string(REGEX REPLACE "^([^ ]+).*" "\\1" CC_COMPILER "$ENV{CC}")
    set(CMAKE_C_COMPILER ${CC_COMPILER})
else()
    set(CMAKE_C_COMPILER arm-rdk-linux-gnueabi-gcc)
endif()

if(DEFINED ENV{CXX})
    string(REGEX REPLACE "^([^ ]+).*" "\\1" CXX_COMPILER "$ENV{CXX}")
    set(CMAKE_CXX_COMPILER ${CXX_COMPILER})
else()
    set(CMAKE_CXX_COMPILER arm-rdk-linux-gnueabi-g++)
endif()

# Set sysroot from environment
if(DEFINED ENV{SDKTARGETSYSROOT})
    set(CMAKE_SYSROOT $ENV{SDKTARGETSYSROOT})
    set(CMAKE_FIND_ROOT_PATH $ENV{SDKTARGETSYSROOT})
endif()

# Critical: Set compiler/linker flags BEFORE project() is called
# These flags MUST be set early for CMake's compiler detection tests
# -mfp16-format=ieee enables half-precision float support (__fp16) required by Filament
set(CMAKE_C_FLAGS "-march=armv7-a -mthumb -mfpu=neon -mfloat-abi=hard -mfp16-format=ieee" CACHE STRING "" FORCE)
set(CMAKE_CXX_FLAGS "-march=armv7-a -mthumb -mfpu=neon -mfloat-abi=hard -mfp16-format=ieee" CACHE STRING "" FORCE)
set(CMAKE_EXE_LINKER_FLAGS "" CACHE STRING "" FORCE)

# Add optimization flags from environment
if(DEFINED ENV{CFLAGS})
    string(APPEND CMAKE_C_FLAGS " $ENV{CFLAGS}")
endif()

if(DEFINED ENV{CXXFLAGS})
    string(APPEND CMAKE_CXX_FLAGS " $ENV{CXXFLAGS}")
endif()

if(DEFINED ENV{LDFLAGS})
    string(APPEND CMAKE_EXE_LINKER_FLAGS " $ENV{LDFLAGS}")
    string(APPEND CMAKE_SHARED_LINKER_FLAGS " $ENV{LDFLAGS}")
endif()

# Search for programs in the build host directories
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)

# Search for libraries and headers in the target environment
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Set build type to Release by default
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

message(STATUS "RDK Toolchain Configuration:")
message(STATUS "  System: ${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_PROCESSOR}")
message(STATUS "  C Compiler: ${CMAKE_C_COMPILER}")
message(STATUS "  CXX Compiler: ${CMAKE_CXX_COMPILER}")
message(STATUS "  Sysroot: ${CMAKE_SYSROOT}")
message(STATUS "  Build Type: ${CMAKE_BUILD_TYPE}")
