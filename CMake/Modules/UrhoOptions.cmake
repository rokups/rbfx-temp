# Copyright (c) 2008-2017 the Urho3D project.
# Copyright (c) 2017-2026 the rbfx project.
# This work is licensed under the terms of the MIT license.
# For a copy, see <https:#opensource.org/licenses/MIT> or the accompanying LICENSE file.

# Source environment
if ("${CMAKE_HOST_SYSTEM_NAME}" STREQUAL "Windows")
    execute_process(COMMAND cmd /c set OUTPUT_VARIABLE ENVIRONMENT_DATA)
else ()
    execute_process(COMMAND env OUTPUT_VARIABLE ENVIRONMENT_DATA)
endif ()
string(REGEX REPLACE "=[^\n]*\n?" ";" ENVIRONMENT_DATA "${ENVIRONMENT_DATA}")
set(IMPORT_URHO3D_VARIABLES_FROM_ENV BUILD_SHARED_LIBS)
foreach(key ${ENVIRONMENT_DATA})
    list (FIND IMPORT_URHO3D_VARIABLES_FROM_ENV ${key} _index)
    if ("${key}" MATCHES "^(URHO3D_|CMAKE_|ANDROID_).+" OR ${_index} GREATER -1)
        if (NOT DEFINED ${key})
            set (${key} $ENV{${key}} CACHE STRING "" FORCE)
        endif ()
    endif ()
endforeach()

# https://cmake.org/cmake/help/v3.18/policy/CMP0077.html
# Note that cmake_minimum_required() + project() resets policies, so dependencies using lower CMake version would not
# properly accept options before we add_subdirectory() them without setting this policy to NEW __in their build script__.
if (POLICY CMP0077)
    cmake_policy(SET CMP0077 NEW)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
endif ()

foreach (feature ${URHO3D_FEATURES})
    set (URHO3D_${feature} ON)
endforeach()

include(CMakeDependentOption)

# Set MULTI_CONFIG_PROJECT if applicable
get_property(MULTI_CONFIG_PROJECT GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)

# Set platform and compiler variables
if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set (LINUX ON)
elseif (CMAKE_SYSTEM_NAME STREQUAL "WindowsStore")
    set (UWP ON)
elseif (APPLE AND NOT IOS)
    set (MACOS ON)
endif ()

if (ANDROID OR IOS)
    set (MOBILE ON)
endif ()

if (APPLE OR CMAKE_SYSTEM_NAME MATCHES "Darwin")
    set (APPLE ON)
endif ()

# Even though UWP can run on desktop, we do not treat it as a desktop platform, because it behaves more like a mobile app.
if ((WIN32 OR LINUX OR MACOS) AND NOT EMSCRIPTEN AND NOT MOBILE AND NOT UWP)
    set (DESKTOP ON)
endif ()

if (EMSCRIPTEN)
    set (WEB ON)
endif ()

if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    set (CLANG ON)
    set (GNU ON)
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set (GCC ON)
    set (GNU ON)
endif()

if (CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    set (HOST_LINUX ON)
elseif (CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    set (HOST_WIN32 ON)
elseif (CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    set (HOST_MACOS ON)
endif ()

# Determine build arch
# Extract architecture from RBFX_PLATFORM_TAG (format: platform-arch-runtime)
if (RBFX_PLATFORM_TAG)
    string(REPLACE "-" ";" TAG_PARTS "${RBFX_PLATFORM_TAG}")
    list(GET TAG_PARTS 1 URHO3D_PLATFORM)
endif ()

if (CMAKE_SIZEOF_VOID_P MATCHES 8)
    set(URHO3D_64BIT ON)
else ()
    set(URHO3D_64BIT OFF)
endif ()

# With MSVC, CMAKE_SYSTEM_PROCESSOR can be the processor of the host.
if (IOS OR (MSVC AND MSVC_CXX_ARCHITECTURE_ID MATCHES "^ARM") OR (NOT MSVC AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm|aarch64)"))
    set (URHO3D_ARM ON)
endif ()

# Build properties
option(BUILD_SHARED_LIBS                        "Build engine as shared library."       ON)
option(URHO3D_ENABLE_ALL                        "Enable (almost) all engine features."  ON)
option(URHO3D_STATIC_RUNTIME                    "Link to static runtime"               OFF)
if (${CMAKE_VERSION} VERSION_GREATER_EQUAL 3.16)
    option(URHO3D_PCH                           "Enable precompiled header"                              ON)
else ()
    set (URHO3D_PCH OFF)
endif ()

set (URHO3D_SSE auto CACHE STRING "SIMD level of the engine. OFF: scalar code. auto: SSE4.2 on x86, NEON on ARM. native: level of this machine. Or an x86 level: SSE2, SSE4.2, AVX, AVX2, ...")

# Determine SIMD level. URHO3D_SSE_FLAGS are the x86 compiler flags of the engine and its users.
set (URHO3D_SSE_FLAGS)
if (URHO3D_SSE)
    string (TOLOWER "${URHO3D_SSE}" URHO3D_SSE)
    if (URHO3D_ARM)
        set (URHO3D_SSE neon)
    elseif (WEB)
        # Highway uses SIMD if the user adds -msimd128. Not every browser supports it.
        set (URHO3D_SSE auto)
    else ()
        set (URHO3D_X86 ON)

        if (URHO3D_SSE STREQUAL "native")
            if (NOT MSVC)
                include (CheckCXXCompilerFlag)
                check_cxx_compiler_flag (-march=native URHO3D_HAS_MARCH_NATIVE)
                if (URHO3D_HAS_MARCH_NATIVE)
                    set (URHO3D_SSE_FLAGS -march=native)
                endif ()
            elseif (NOT CMAKE_CROSSCOMPILING OR CMAKE_CROSSCOMPILING_EMULATOR)
                # MSVC has no flag for this. The numbers are PF_AVX2_INSTRUCTIONS_AVAILABLE and PF_AVX_INSTRUCTIONS_AVAILABLE.
                include (CheckCXXSourceRuns)
                check_cxx_source_runs ("#include <windows.h>
                    int main() { return IsProcessorFeaturePresent(40) ? 0 : 1; }" URHO3D_NATIVE_AVX2)
                check_cxx_source_runs ("#include <windows.h>
                    int main() { return IsProcessorFeaturePresent(39) ? 0 : 1; }" URHO3D_NATIVE_AVX)
                if (URHO3D_NATIVE_AVX2)
                    set (URHO3D_SSE avx2)
                elseif (URHO3D_NATIVE_AVX)
                    set (URHO3D_SSE avx)
                endif ()
            else ()
                message (WARNING "URHO3D_SSE=native cannot detect the CPU in a cross build. SSE4.2 is used.")
            endif ()
        endif ()

        if (NOT URHO3D_SSE_FLAGS)
            if (MSVC)
                set (VALID_SSE_OPTIONS sse sse2 sse4.2 avx avx2)
            else ()
                set (VALID_SSE_OPTIONS sse sse2 sse3 ssse3 sse4 sse4a sse4.1 sse4.2 avx avx2)
            endif ()
            if (NOT URHO3D_SSE IN_LIST VALID_SSE_OPTIONS)
                if (NOT URHO3D_SSE MATCHES "^(auto|native)$")
                    message (WARNING "URHO3D_SSE=${URHO3D_SSE} is not supported by this compiler. The value auto is used.")
                endif ()
                if (ANDROID AND NOT URHO3D_64BIT)
                    set (URHO3D_SSE ssse3) # The Android x86 ABI does not guarantee more
                else ()
                    set (URHO3D_SSE sse4.2)
                endif ()
            endif ()

            if (NOT MSVC)
                set (URHO3D_SSE_FLAGS -m${URHO3D_SSE})
                if (URHO3D_SSE STREQUAL "avx2")
                    # Highway needs these for AVX2. MSVC also assumes them for /arch:AVX2.
                    list (APPEND URHO3D_SSE_FLAGS -mfma -mbmi -mbmi2 -mf16c)
                endif ()
            elseif (URHO3D_SSE STREQUAL "sse4.2")
                # cl.exe always permits SSE4 intrinsics, and Source/ThirdParty/CMakeLists.txt enables them in Highway
                if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
                    set (URHO3D_SSE_FLAGS -msse4.2)
                elseif (NOT URHO3D_64BIT)
                    set (URHO3D_SSE_FLAGS /arch:SSE2)
                endif ()
            elseif (NOT URHO3D_64BIT OR URHO3D_SSE MATCHES "avx")
                # 64bit instruction set has sse2 included, and MSVC prints a warning for the flag.
                string (TOUPPER "/arch:${URHO3D_SSE}" URHO3D_SSE_FLAGS)
                string (REPLACE "/ARCH" "/arch" URHO3D_SSE_FLAGS ${URHO3D_SSE_FLAGS})
            endif ()
        endif ()
    endif ()
endif ()

# Our version of cmake_dependent_option, but with a twist. When "FORCE_OFF" is not specified, option value is set to
# "VALUE" or "VALUE_OFF" depending on whether "DEPENDS" evaluates to true or false, unless user set a custom value. If
# custom value was set and "DEPENDS" changed - "OPTION" value will not be modified.
function (rbfx_dependent_option OPTION DOCSTRING VALUE DEPENDS VALUE_OFF)
    cmake_parse_arguments(ARG "FORCE_OFF" "" "" ${ARGN})
    if (ARG_FORCE_OFF)
        cmake_dependent_option(${OPTION} "${DOCSTRING}" ${VALUE} "${${DEPENDS}}" ${VALUE_OFF})
    else ()
        if (${DEPENDS})
            set (set_value ${VALUE})
        else ()
            set (set_value ${VALUE_OFF})
        endif ()
        if (${DEPENDS} AND ("${${OPTION}}" STREQUAL "${VALUE_OFF}"))
            set (force FORCE)
            set (set_value ${VALUE})
        elseif (NOT ${DEPENDS} AND ("${${OPTION}}" STREQUAL "${VALUE}"))
            set (VALUE "${VALUE_OFF}")
            set (force FORCE)
        endif()
        set (${OPTION} "${set_value}" CACHE STRING ${DOCSTRING} ${force})
    endif()
endfunction ()

# Subsystems
cmake_dependent_option(URHO3D_GLOW               "Lightmapping subsystem enabled"                        ${URHO3D_ENABLE_ALL} "DESKTOP;NOT MINGW"             OFF)
option                (URHO3D_IK                 "Inverse kinematics subsystem enabled"                  ${URHO3D_ENABLE_ALL})
option                (URHO3D_LOGGING            "Enable logging subsystem"                              ${URHO3D_ENABLE_ALL})
option                (URHO3D_NAVIGATION         "Navigation subsystem enabled"                          ${URHO3D_ENABLE_ALL})
option                (URHO3D_NETWORK            "Networking subsystem enabled"                          ${URHO3D_ENABLE_ALL})
option                (URHO3D_PHYSICS            "Physics subsystem enabled"                             ${URHO3D_ENABLE_ALL})
cmake_dependent_option(URHO3D_PROFILING          "Profiler support enabled"                              ${URHO3D_ENABLE_ALL} "NOT EMSCRIPTEN;NOT MINGW;NOT UWP"     OFF)
cmake_dependent_option(URHO3D_PROFILING_FALLBACK "Profiler uses low-precision timer"                     OFF                  "URHO3D_PROFILING"              OFF)
cmake_dependent_option(URHO3D_PROFILING_SYSTRACE "Profiler systrace support enabled"                     OFF                  "URHO3D_PROFILING"              OFF)
option                (URHO3D_SYSTEMUI           "Build SystemUI subsystem"                              ${URHO3D_ENABLE_ALL})
option                (URHO3D_URHO2D             "2D subsystem enabled"                                  ${URHO3D_ENABLE_ALL})
option                (URHO3D_PHYSICS2D          "2D physics subsystem enabled"                          ${URHO3D_ENABLE_ALL})
option                (URHO3D_RMLUI              "HTML subset UIs via RmlUI middleware"                  ${URHO3D_ENABLE_ALL})
option                (URHO3D_PARTICLE_GRAPH     "Particle Graph Effects"                                ${URHO3D_ENABLE_ALL})
option                (URHO3D_ACTIONS            "Tweening actions"                                      ${URHO3D_ENABLE_ALL})
option                (URHO3D_SHADER_TRANSLATOR  "Enable shader translation from universal GLSL shaders to other GAPI via glslang and SPIRV-Cross" ${URHO3D_ENABLE_ALL})
option                (URHO3D_SHADER_OPTIMIZER   "Enable shader optimization via SPIRV-Tools"            ${URHO3D_ENABLE_ALL})

# User should extend AndroidManifest.xml and attach libopenxr_loader.so to the application.
# See https://developer.oculus.com/documentation/native/android/mobile-openxr/ for details.
cmake_dependent_option(URHO3D_OCULUS_QUEST       "Enable experimental native build for Oculus Quest. See notes in UrhoOptions.cmake!" OFF "ANDROID" OFF)
# TODO: Extend platform support.
cmake_dependent_option(URHO3D_XR                 "Enable OpenXR support"                                 ${URHO3D_ENABLE_ALL} "WIN32 OR LINUX OR URHO3D_OCULUS_QUEST;NOT MINGW;NOT UWP" OFF)

# Features
option                (URHO3D_SCRIPT_RUNTIME     "Enable hooks for an external script runtime (script object handles in RefCounted, script plugins)" OFF)
option                (URHO3D_DEBUG_ASSERT       "Enable Urho3D assert macros"                           ${URHO3D_ENABLE_ALL}                                    )
cmake_dependent_option(URHO3D_FILEWATCHER        "Watch filesystem for resource changes"                 ${URHO3D_ENABLE_ALL} "NOT EMSCRIPTEN;NOT UWP"        OFF)
option                (URHO3D_HASH_DEBUG         "Enable StringHash name debugging"                      ${URHO3D_ENABLE_ALL}                                    )
option                (URHO3D_MONOLITHIC_HEADER  "Create Urho3DAll.h which includes all engine headers." OFF                                                     )
cmake_dependent_option(URHO3D_MINIDUMPS          "Enable writing minidumps on crash"                     ${URHO3D_ENABLE_ALL} "MSVC;NOT UWP"                  OFF)
cmake_dependent_option(URHO3D_PLUGINS            "Enable plugins"                                        ${URHO3D_ENABLE_ALL} "NOT UWP"               OFF)
option                (URHO3D_THREADING          "Enable multithreading"                                 ${URHO3D_ENABLE_ALL}                                    )
option                (URHO3D_WEBP               "WebP support enabled"                                  ${URHO3D_ENABLE_ALL}                                    )
cmake_dependent_option(URHO3D_TESTING            "Enable unit tests"                                     OFF                  "NOT EMSCRIPTEN;NOT MOBILE;NOT UWP"    OFF)
option                (URHO3D_PACKAGING          "Enable *.pak file creation"                            OFF                                                     )
# Web
cmake_dependent_option(EMSCRIPTEN_WASM           "Use wasm instead of asm.js"                            ON                   "EMSCRIPTEN"                           OFF)
set(EMSCRIPTEN_TOTAL_MEMORY 0 CACHE STRING       "Memory limit in megabytes. Set to 0 for dynamic growth.")

# Graphics configuration
option                (URHO3D_DEBUG_GRAPHICS     "Enable debug checks in renderer"                       OFF)
option                (URHO3D_GRAPHICS_NO_GL     "Disable OpenGL backend in renderer"                    OFF)
cmake_dependent_option(URHO3D_GRAPHICS_NO_D3D11  "Disable Direct3D11 backend in renderer"                OFF "URHO3D_SHADER_TRANSLATOR" ON)
cmake_dependent_option(URHO3D_GRAPHICS_NO_D3D12  "Disable Direct3D12 backend in renderer"                OFF "URHO3D_SHADER_TRANSLATOR" ON)
cmake_dependent_option(URHO3D_GRAPHICS_NO_VULKAN "Disable Vulkan backend in renderer"                    OFF "URHO3D_SHADER_TRANSLATOR" ON)

# Misc
rbfx_dependent_option(URHO3D_PLUGIN_LIST "List of plugins to be statically linked with Editor and Player executables" "Sample.103_GamePlugin;Sample.113_InputLogger" URHO3D_SAMPLES "")

option(URHO3D_PLAYER                            "Build player application"                              ${URHO3D_ENABLE_ALL})
cmake_dependent_option(URHO3D_EDITOR            "Build editor application"                              ${URHO3D_ENABLE_ALL} "DESKTOP"                       OFF)
cmake_dependent_option(URHO3D_EXTRAS            "Build extra tools"                                     ${URHO3D_ENABLE_ALL} "NOT EMSCRIPTEN;NOT MOBILE;NOT UWP"    OFF)
cmake_dependent_option(URHO3D_TOOLS             "Tools enabled. Bool or a list of tool target names."   ${URHO3D_ENABLE_ALL} "DESKTOP"                       OFF)
option(URHO3D_SAMPLES                           "Build samples"                                         OFF)
cmake_dependent_option(URHO3D_MERGE_STATIC_LIBS "Merge third party dependency libs to Urho3D.a"         OFF "NOT BUILD_SHARED_LIBS"                          OFF)
option(URHO3D_NO_EDITOR_PLAYER_EXE              "Do not build editor or player executables."            OFF)
option(URHO3D_COPY_DATA_DIRS                    "Copy data dirs instead of sym link."                   OFF)
OPTION(URHO3D_PRISTINE_FULL_BUILDS              "Do not use CCache when Urho3DThirdParty is not found." OFF)

if (WIN32)
    option(URHO3D_WIN32_CONSOLE "Show log messages in win32 console"                     OFF)
endif ()

# Implicit configuration
if (NOT (ANDROID OR EMSCRIPTEN OR IOS) AND (URHO3D_TOOLS OR URHO3D_EDITOR))
    set (URHO3D_SYSTEMUI ON)
    set (URHO3D_FILEWATCHER ON)
    set (URHO3D_LOGGING ON)
    set (URHO3D_HASH_DEBUG ON)
endif ()

if (EMSCRIPTEN)
    if (NOT URHO3D_PACKAGING)
        # Web builds do not function without data packaging.
        set (URHO3D_PACKAGING ON)
    endif ()
endif ()

if (ANDROID)
    set (SDL_CPUINFO ON)
endif ()

# At the end because it depends on URHO3D_SYSTEMUI which is may be off, but implicitly enabled if URHO3D_TOOLS is enabled.
cmake_dependent_option(URHO3D_SYSTEMUI_VIEWPORTS "Use native viewports in supported applications" ON "URHO3D_SYSTEMUI" OFF)
