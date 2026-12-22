// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once


#if __GNUC__ || __clang__
#   define URHO3D_LIKELY(cond)   __builtin_expect((cond), 1)
#   define URHO3D_UNLIKELY(cond) __builtin_expect((cond), 0)
#else
#   define URHO3D_LIKELY(cond)   (cond)
#   define URHO3D_UNLIKELY(cond) (cond)
#endif

/// Compile the code between these macros with optimizations also in debug builds. Use them outside of functions.
/// Clang has no such pragma. Add source files to OPTIMIZED_SOURCE_FILES in Source/Urho3D/CMakeLists.txt also.
/// GCC does not inline such code into other code, so optimized builds must not use the pragma.
#if defined(_MSC_VER) && !defined(__clang__)
#   define URHO3D_BEGIN_OPTIMIZED __pragma(runtime_checks("", off)) __pragma(optimize("gt", on))
#   define URHO3D_END_OPTIMIZED __pragma(optimize("", on)) __pragma(runtime_checks("", restore))
#elif defined(__GNUC__) && !defined(__clang__) && !defined(__OPTIMIZE__)
#   define URHO3D_BEGIN_OPTIMIZED _Pragma("GCC push_options") _Pragma("GCC optimize(\"O3\")")
#   define URHO3D_END_OPTIMIZED _Pragma("GCC pop_options")
#else
#   define URHO3D_BEGIN_OPTIMIZED
#   define URHO3D_END_OPTIMIZED
#endif

/// Use instead of `inline` for a header function of an exported class that must be fast in debug builds of Clang.
/// Debug code calls the optimized copy in the engine library. The source file of the class must be in
/// EMIT_INLINE_SOURCE_FILES in Source/Urho3D/CMakeLists.txt. Do not use for constructors.
#if defined(URHO3D_EMIT_OPTIMIZED_INLINE)
#   define URHO3D_OPTIMIZED_INLINE inline __attribute__((used))
#elif defined(__clang__) && !defined(__OPTIMIZE__) && !defined(_WIN32)
#   pragma clang diagnostic ignored "-Wgnu-inline-cpp-without-extern"
#   define URHO3D_OPTIMIZED_INLINE inline __attribute__((gnu_inline))
#else
#   define URHO3D_OPTIMIZED_INLINE inline
#endif

#define URHO3D_ARRAYSIZE(array) (sizeof(array) / sizeof(array[0]))

#if __cplusplus >= 201703L
#   define URHO3D_FALLTHROUGH [[fallthrough]]
#else
#   define URHO3D_FALLTHROUGH
#endif

#if _WIN32
#  define URHO3D_STDCALL __stdcall
#else
#  define URHO3D_STDCALL
#endif

#define CONCATENATE(a, b) CONCATENATE_IMPL(a, b)
#define CONCATENATE_IMPL(a, b) a##b

#define TO_STRING(x) TO_STRING_IMPL(x)
#define TO_STRING_IMPL(x) #x
