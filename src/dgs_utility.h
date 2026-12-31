#pragma once

ENTER_NAMESPACE(DGS)

#define NEW(T) ((T *)calloc(1, sizeof(T)))
#define NEW_ARRAY(T, N) ((T *)calloc(N, sizeof(T)))
#define RENEW_ARRAY(T, P, N) ((T *)realloc(P, (N) * sizeof(T)))

template <class T> inline
const T &min(const T &a, const T &b) { return (a < b) ? a : b; }
template <class T> inline
const T &max(const T &a, const T &b) { return (a > b) ? a : b; }
template <class T> inline
const T &clamp(const T &x, const T &l, const T &h) { return max<T>(l, min<T>(h, x)); }
template <class T, class U> inline
auto lerp(const T &a, const T &b, const U &t) { return a + (b - a) * t; }

double remap0to1(double k, double x);

const char *string(const char *str);
const char *stringn(const char *str, size_t len);
[[gnu::format(printf, 1, 2)]] const char *stringf(const char *fmt, ...);
[[gnu::format(printf, 1, 0)]] const char *vstringf(const char *fmt, va_list ap);

uint32_t xorshift32(uint32_t *state);
double xorshift32f(uint32_t *state);

LEAVE_NAMESPACE(DGS)

const char *SDL_GetEventName(int32_t type, const char *fallbackname);
const char *SDL_GetGamepadButtonName(int32_t button, const char *fallbackname);
const char *SDL_GetGamepadAxisName(int32_t axis, const char *fallbackname);
const char *SDL_GetJoystickHatMaskName(int32_t hatmask, char buf[32], const char *fallbackname);
void SDL_PrintGamepadBindings(SDL_GamepadBinding **bindings, int count, FILE *out);
