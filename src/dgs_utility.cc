#include "dgs_utility.h"
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_mutex.h>
extern "C" {
#include <strpool.h>
}
#include <math.h>

double DGS::remap0to1(double k, double x)
{
    return pow(x, exp2(-2.0 * k));
}

const char *DGS::string(const char *str)
{
    return DGS::stringn(str, str ? strlen(str) : 0);
}

const char *DGS::stringn(const char *str, size_t len)
{
    STRPOOL_U64 handle;
    static char emptystring[] = "";
    static strpool_t pool = {};
    static SDL_InitState init = {};
    if (SDL_ShouldInit(&init))
    {
        strpool_config_t conf = strpool_default_config;
        strpool_init(&pool, &conf);
        SDL_SetInitialized(&init, true);
    }
    handle = strpool_inject(&pool, str, (int)len);
    return handle ? strpool_cstr(&pool, handle) : emptystring;
}

const char *DGS::stringf(const char *fmt, ...)
{
    const char *ret;
    va_list ap;
    va_start(ap, fmt);
    ret = DGS::vstringf(fmt, ap);
    va_end(ap);
    return ret;
}

const char *DGS::vstringf(const char *fmt, va_list ap)
{
    const char *ret;
    char sb[256];
    char *bb = NULL;
    int size;
    bool tr;
    va_list aq;
    va_copy(aq, ap);
    size = vsnprintf(sb, sizeof(sb), fmt, aq);
    va_end(aq);
    tr = size >= (int)sizeof(sb);
    if (tr)
    {
        bb = (char *)malloc((uint)size + 1);
        vsnprintf(bb, (uint)size + 1, fmt, ap);
    }
    ret = DGS::stringn(tr ? bb : sb, (uint)size);
    free(bb);
    return ret;
}


uint32_t DGS::xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return (*state = x);
}

double DGS::xorshift32f(uint32_t *state)
{
    return xorshift32(state) / (double)UINT32_MAX;
}

const char *SDL_GetEventName(int32_t type, const char *fallbackname)
{
    switch (type)
    {
        #define X(x) case SDL_EVENT_##x: return #x

        X(QUIT);

        X(TERMINATING);
        X(LOW_MEMORY);
        X(WILL_ENTER_BACKGROUND);
        X(DID_ENTER_BACKGROUND);
        X(WILL_ENTER_FOREGROUND);
        X(DID_ENTER_FOREGROUND);

        X(LOCALE_CHANGED);

        X(SYSTEM_THEME_CHANGED);

        X(DISPLAY_ORIENTATION);
        X(DISPLAY_ADDED);
        X(DISPLAY_REMOVED);
        X(DISPLAY_MOVED);
        X(DISPLAY_DESKTOP_MODE_CHANGED);
        X(DISPLAY_CURRENT_MODE_CHANGED);
        X(DISPLAY_CONTENT_SCALE_CHANGED);
        X(DISPLAY_USABLE_BOUNDS_CHANGED);

        X(WINDOW_SHOWN);
        X(WINDOW_HIDDEN);
        X(WINDOW_EXPOSED);
        X(WINDOW_MOVED);
        X(WINDOW_RESIZED);
        X(WINDOW_PIXEL_SIZE_CHANGED);
        X(WINDOW_METAL_VIEW_RESIZED);
        X(WINDOW_MINIMIZED);
        X(WINDOW_MAXIMIZED);
        X(WINDOW_RESTORED);
        X(WINDOW_MOUSE_ENTER);
        X(WINDOW_MOUSE_LEAVE);
        X(WINDOW_FOCUS_GAINED);
        X(WINDOW_FOCUS_LOST);
        X(WINDOW_CLOSE_REQUESTED);
        X(WINDOW_HIT_TEST);
        X(WINDOW_ICCPROF_CHANGED);
        X(WINDOW_DISPLAY_CHANGED);
        X(WINDOW_DISPLAY_SCALE_CHANGED);
        X(WINDOW_SAFE_AREA_CHANGED);
        X(WINDOW_OCCLUDED);
        X(WINDOW_ENTER_FULLSCREEN);
        X(WINDOW_LEAVE_FULLSCREEN);
        X(WINDOW_DESTROYED);
        X(WINDOW_HDR_STATE_CHANGED);

        X(KEY_DOWN);
        X(KEY_UP);
        X(TEXT_EDITING);
        X(TEXT_INPUT);
        X(KEYMAP_CHANGED);
        X(KEYBOARD_ADDED);
        X(KEYBOARD_REMOVED);
        X(TEXT_EDITING_CANDIDATES);
        X(SCREEN_KEYBOARD_SHOWN);
        X(SCREEN_KEYBOARD_HIDDEN);

        X(MOUSE_MOTION);
        X(MOUSE_BUTTON_DOWN);
        X(MOUSE_BUTTON_UP);
        X(MOUSE_WHEEL);
        X(MOUSE_ADDED);
        X(MOUSE_REMOVED);

        X(JOYSTICK_AXIS_MOTION);
        X(JOYSTICK_BALL_MOTION);
        X(JOYSTICK_HAT_MOTION);
        X(JOYSTICK_BUTTON_DOWN);
        X(JOYSTICK_BUTTON_UP);
        X(JOYSTICK_ADDED);
        X(JOYSTICK_REMOVED);
        X(JOYSTICK_BATTERY_UPDATED);
        X(JOYSTICK_UPDATE_COMPLETE);

        X(GAMEPAD_AXIS_MOTION);
        X(GAMEPAD_BUTTON_DOWN);
        X(GAMEPAD_BUTTON_UP);
        X(GAMEPAD_ADDED);
        X(GAMEPAD_REMOVED);
        X(GAMEPAD_REMAPPED);
        X(GAMEPAD_TOUCHPAD_DOWN);
        X(GAMEPAD_TOUCHPAD_MOTION);
        X(GAMEPAD_TOUCHPAD_UP);
        X(GAMEPAD_SENSOR_UPDATE);
        X(GAMEPAD_UPDATE_COMPLETE);
        X(GAMEPAD_STEAM_HANDLE_UPDATED);

        X(FINGER_DOWN);
        X(FINGER_UP);
        X(FINGER_MOTION);
        X(FINGER_CANCELED);

        X(PINCH_BEGIN);
        X(PINCH_UPDATE);
        X(PINCH_END);

        X(CLIPBOARD_UPDATE);

        X(DROP_FILE);
        X(DROP_TEXT);
        X(DROP_BEGIN);
        X(DROP_COMPLETE);
        X(DROP_POSITION);

        X(AUDIO_DEVICE_ADDED);
        X(AUDIO_DEVICE_REMOVED);
        X(AUDIO_DEVICE_FORMAT_CHANGED);

        X(SENSOR_UPDATE);

        X(PEN_PROXIMITY_IN);
        X(PEN_PROXIMITY_OUT);
        X(PEN_DOWN);
        X(PEN_UP);
        X(PEN_BUTTON_DOWN);
        X(PEN_BUTTON_UP);
        X(PEN_MOTION);
        X(PEN_AXIS);

        X(CAMERA_DEVICE_ADDED);
        X(CAMERA_DEVICE_REMOVED);
        X(CAMERA_DEVICE_APPROVED);
        X(CAMERA_DEVICE_DENIED);

        X(RENDER_TARGETS_RESET);
        X(RENDER_DEVICE_RESET);
        X(RENDER_DEVICE_LOST);

        X(PRIVATE0);
        X(PRIVATE1);
        X(PRIVATE2);
        X(PRIVATE3);

        X(POLL_SENTINEL);

        #undef X

        default:
            if (type >= SDL_EVENT_USER && type <= SDL_EVENT_LAST)
                return "USER";
            else
                return fallbackname;
    }
}

const char *SDL_GetGamepadButtonName(int32_t button, const char *fallbackname)
{
    switch (button)
    {
        #define X(x) case SDL_GAMEPAD_BUTTON_##x: return #x

        X(SOUTH);
        X(EAST);
        X(WEST);
        X(NORTH);
        X(BACK);
        X(GUIDE);
        X(START);
        X(LEFT_STICK);
        X(RIGHT_STICK);
        X(LEFT_SHOULDER);
        X(RIGHT_SHOULDER);
        X(DPAD_UP);
        X(DPAD_DOWN);
        X(DPAD_LEFT);
        X(DPAD_RIGHT);
        X(MISC1);
        X(RIGHT_PADDLE1);
        X(LEFT_PADDLE1);
        X(RIGHT_PADDLE2);
        X(LEFT_PADDLE2);
        X(TOUCHPAD);
        X(MISC2);
        X(MISC3);
        X(MISC4);
        X(MISC5);
        X(MISC6);

        #undef X

        default:
            return fallbackname;
    }
}

const char *SDL_GetGamepadAxisName(int32_t axis, const char *fallbackname)
{
    switch (axis)
    {
        #define X(x) case SDL_GAMEPAD_AXIS_##x: return #x

        X(LEFTX);
        X(LEFTY);
        X(RIGHTX);
        X(RIGHTY);
        X(LEFT_TRIGGER);
        X(RIGHT_TRIGGER);

        #undef x

        default:
            return fallbackname;
    }
}

const char *SDL_GetJoystickHatMaskName(int32_t hatmask, char buf[32], const char *fallbackname)
{
    const char *name;
    if (!hatmask)
    {
        name = "CENTERED";
    }
    else
    {
        *buf = '\0';
        if (hatmask & SDL_HAT_LEFT) strcat(buf, "LEFT");
        if (hatmask & SDL_HAT_RIGHT) strcat(buf, "RIGHT");
        if (hatmask & SDL_HAT_UP) strcat(buf, "UP");
        if (hatmask & SDL_HAT_DOWN) strcat(buf, "DOWN");
        name = (*buf != '\0') ? buf : fallbackname;
    }
    return name;
}

void SDL_PrintGamepadBindings(SDL_GamepadBinding **bindings, int count, FILE *out)
{
    int i;
    fprintf(out, "Bindings\n{\n");
    for (i = 0; i < count; ++i)
    {
        SDL_GamepadBinding *binding = bindings[i];

        fprintf(out, "\t");
        switch (binding->input_type)
        {
            case SDL_GAMEPAD_BINDTYPE_BUTTON:
            {
                fprintf(out, "Button %d", binding->input.button);
                break;
            }
            case SDL_GAMEPAD_BINDTYPE_AXIS:
            {
                fprintf(out, "Axis %d [%d;%d]", binding->input.axis.axis, binding->input.axis.axis_min, binding->input.axis.axis_max);
                break;
            }
            case SDL_GAMEPAD_BINDTYPE_HAT:
            {
                char buf[32];
                const char *name = SDL_GetJoystickHatMaskName(binding->input.hat.hat_mask, buf, "UNKNOWN");
                if (name)
                    fprintf(out, "Hat %d %s", binding->input.hat.hat, name);
                else
                    fprintf(out, "Hat %d UNKNOWN(%d)", binding->input.hat.hat, binding->input.hat.hat_mask);
                break;
            }
            default:
            {
                assert(false);
                fprintf(out, "?");
            }
        }
        fputs(" -> ", out);
        switch (binding->output_type)
        {
            case SDL_GAMEPAD_BINDTYPE_BUTTON:
            {
                const char *name = SDL_GetGamepadButtonName(binding->output.button, NULL);
                if (name)
                    fprintf(out, "Button %s", name);
                else
                    fprintf(out, "Button UNKNOWN(%d)", binding->output.button);
                break;
            }
            case SDL_GAMEPAD_BINDTYPE_AXIS:
            {
                const char *name = SDL_GetGamepadAxisName(binding->output.axis.axis, NULL);
                if (name)
                    fprintf(out, "Axis %s [%d;%d]", name, binding->output.axis.axis_min, binding->output.axis.axis_max);
                else
                    fprintf(out, "Axis UNKNOWN(%d) [%d;%d]", binding->output.axis.axis, binding->output.axis.axis_min, binding->output.axis.axis_max);
                break;
            }
            default:
            {
                assert(false);
                fprintf(out, "?");
            }
        }
        fputc('\n', out);
    }
    fputs("}\n", out);
}
