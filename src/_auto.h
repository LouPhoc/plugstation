#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <assert.h>
#include <inttypes.h>
#ifdef _MSC_VER
#include <intrin.h>
#endif

#define ENTER_NAMESPACE(x) namespace x {
#define LEAVE_NAMESPACE(x) } /* namespace x */

/* log messages */
#define INFO(fmt, ...) fprintf(stderr, "[info] " fmt "\n", ## __VA_ARGS__)
#define TRACE(fmt, ...) fprintf(stderr, "[trace] " fmt "\n", ## __VA_ARGS__)
#define WARNING(fmt, ...) fprintf(stderr, "[warning] " fmt "\n", ## __VA_ARGS__)
#define ERROR(fmt, ...) fprintf(stderr, "[error] " fmt "\n", ## __VA_ARGS__)

/* types */
typedef unsigned int uint;
typedef unsigned long ulong;

/* preprocessing helpers */
#define STRINGIFY(x) STRINGIFY_(x)
#define STRINGIFY_(x) #x

/* utility */
template <class T, size_t N>
    size_t countof(const T (&)[N]) { return N; }

template <class T>
struct Optional { bool valid; T value; };

#ifdef _MSC_VER
#define POPCOUNT(x) __popcnt(x)
#define UNREACHABLE() __assume(false)
#else
#define POPCOUNT(x) __builtin_popcount(x)
#define UNREACHABLE() __builtin_unreachable()
#endif

/* forward */
union SDL_Event;
struct SDL_Window;
struct SDL_Renderer;
struct SDL_Surface;
struct SDL_Gamepad;
struct SDL_GamepadBinding;
typedef uint64_t SDL_WindowFlags;
typedef uint32_t SDL_JoystickID;
typedef uint32_t SDL_TimerID;
struct ImGuiContext;
typedef void CURL;
typedef void CURLM;
struct json_t;
