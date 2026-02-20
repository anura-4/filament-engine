================================================================================
Filament RDK ARM32 Deployment Package
================================================================================

To use in your RDK project:

1. Copy this entire 'dist' folder to your project

2. In CMakeLists.txt:
   include_directories(${CMAKE_SOURCE_DIR}/filament/include)
   link_directories(${CMAKE_SOURCE_DIR}/filament/lib)
   
   target_link_libraries(your_app
       filament backend utils filabridge geometry ibl math
       EGL GLESv3 wayland-client wayland-egl pthread dl
   )

3. Copy resources/dfg.bin to your app's data directory

================================================================================
