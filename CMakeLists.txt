cmake_minimum_required(VERSION 3.21)
project(VectorDash VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
option(VECTORDASH_BUILD_TESTS "Build deterministic gameplay tests" ON)
option(VECTORDASH_STATIC_RUNTIME "Statically link the Windows compiler runtime" ON)

set(VECTORDASH_RAYLIB_SOURCE_DIR "" CACHE PATH "Path to the pinned raylib 5.5 source tree")
if(NOT VECTORDASH_RAYLIB_SOURCE_DIR)
    set(VECTORDASH_RAYLIB_SOURCE_DIR "${CMAKE_SOURCE_DIR}/.tools/src/raylib-5.5")
endif()

if(NOT EXISTS "${VECTORDASH_RAYLIB_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "raylib 5.5 source not found. Run scripts/bootstrap.sh first or set VECTORDASH_RAYLIB_SOURCE_DIR.")
endif()
set(BUILD_EXAMPLES OFF CACHE BOOL "Do not build raylib examples" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "Do not build raylib games" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Prefer a static raylib library" FORCE)
set(USE_EXTERNAL_GLFW OFF CACHE BOOL "Use raylib's bundled GLFW" FORCE)

if(ANDROID)
    set(PLATFORM Android CACHE STRING "raylib target platform" FORCE)
else()
    set(PLATFORM Desktop CACHE STRING "raylib target platform" FORCE)
endif()

add_subdirectory("${VECTORDASH_RAYLIB_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/raylib")
set(VECTORDASH_SOURCES
    src/main.cpp
    src/physics/physics.cpp
    src/rendering/rendering.cpp
    src/ui/ui.cpp
    src/levels/levels.cpp
    src/audio/audio.cpp
)

if(ANDROID)
    add_library(VectorDash SHARED ${VECTORDASH_SOURCES})
    set_target_properties(VectorDash PROPERTIES POSITION_INDEPENDENT_CODE ON)
else()
    add_executable(VectorDash ${VECTORDASH_SOURCES})
endif()

target_include_directories(VectorDash PRIVATE "${CMAKE_SOURCE_DIR}/include")
target_link_libraries(VectorDash PRIVATE raylib)
target_compile_definitions(VectorDash PRIVATE VECTORDASH_VERSION="${PROJECT_VERSION}")
if(ANDROID)
    target_compile_definitions(VectorDash PRIVATE PLATFORM_ANDROID)
    # NativeActivity resolves this entrypoint with dlsym. Force the native_app_glue
    # object out of raylib's static archive and retain the symbol in the .so.
    target_link_options(VectorDash PRIVATE "-Wl,-u,ANativeActivity_onCreate")
endif()

if(WIN32)
    set_target_properties(VectorDash PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

if(MSVC)
    target_compile_options(VectorDash PRIVATE /W4 /permissive-)
else()
    target_compile_options(VectorDash PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(WIN32)
    target_link_libraries(VectorDash PRIVATE winmm gdi32 opengl32 shell32 user32)
    if(VECTORDASH_STATIC_RUNTIME AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_link_options(VectorDash PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
    add_executable(raylib_windows_smoke WIN32 tests/windows_smoke.cpp)
    target_link_libraries(raylib_windows_smoke PRIVATE raylib winmm gdi32 opengl32 shell32 user32)
    if(VECTORDASH_STATIC_RUNTIME AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_link_options(raylib_windows_smoke PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
endif()

if(NOT ANDROID)
    add_custom_command(TARGET VectorDash POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:VectorDash>/assets/levels"
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:VectorDash>/assets/fonts"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_SOURCE_DIR}/assets/levels" "$<TARGET_FILE_DIR:VectorDash>/assets/levels"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_SOURCE_DIR}/assets/fonts" "$<TARGET_FILE_DIR:VectorDash>/assets/fonts"
        VERBATIM)
endif()

install(TARGETS VectorDash RUNTIME DESTINATION . LIBRARY DESTINATION .)
install(DIRECTORY assets/levels assets/fonts DESTINATION assets)

if(VECTORDASH_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING AND NOT ANDROID)
    enable_testing()
    add_executable(vectordash_gameplay_tests
        tests/gameplay_tests.cpp
        src/physics/physics.cpp
        src/levels/levels.cpp
    )
    target_include_directories(vectordash_gameplay_tests PRIVATE "${CMAKE_SOURCE_DIR}/include")
    if(MSVC)
        target_compile_options(vectordash_gameplay_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(vectordash_gameplay_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME gameplay_core COMMAND vectordash_gameplay_tests)
endif()
