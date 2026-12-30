#pragma once
#include <SDL3/SDL_gamepad.h>
struct SDL_GamepadAxisEvent;
struct SDL_GamepadButtonEvent;

ENTER_NAMESPACE(DGS)

enum
{
    IT_BUTTONS,
    IT_DIRECTIONS,
    IT_COMBINATIONS,
    IT_REPETITION,
    IT_ALTERNANCE,
    IT_BURST,
    IT_BUTTON_SUSTAIN,
    IT_DIRECTION_SUSTAIN,

    NUMBER_OF_TRACKED_VARIABLES,
};

enum
{
    TRACKER_HISTORY_SIZE = 100,
};

struct Intensity_Control
{
    double full;
    double speed;
    double punch;
    double stim;
};

struct Intensity_Tracker
{
    Optional<uint64_t> period_start;

    struct Global_Data
    {
        uint n_button_bits; // normal buttons in pressed state
        uint d_button_bits; // d-pad buttons in pressed state
        uint a_button_bits; // analog buttons in pressed state
        uint axis_bits; // normal axes outside of dead zone
        int last_button_pressed[2];
        int last_button_pressed_type[2]; /* 0=none, 1=normal, 2=analog */
        uint64_t last_button_pressed_time[2];
        uint64_t button_repetition; // number of repetitions of the last button
        uint64_t button_alternance; // number of repetitions of the two last buttons
        uint64_t burst_count;
        int axis_value[SDL_GAMEPAD_AXIS_COUNT];
        uint64_t nd_button_press_time[SDL_GAMEPAD_BUTTON_COUNT];
        uint64_t axis_press_time[SDL_GAMEPAD_AXIS_COUNT];
    } global;

    struct Periodic_Data
    {
        uint64_t button_press_16b; // number of button presses * 32768
        uint32_t max_button_sim; // maximum number of simultaneous buttons
        uint64_t directional_travel; // total distance travelled by normal axes
        uint64_t button_held; // duration of longest button hold
        uint64_t direction_held; // duration of longest directional hold
        uint64_t max_burst_count; // number of button presses
    } periodic;

    struct Smooth_Data
    {
        double data[NUMBER_OF_TRACKED_VARIABLES];
    } smooth;

    struct History_Data
    {
        uint index;
        float data[NUMBER_OF_TRACKED_VARIABLES][TRACKER_HISTORY_SIZE];
    } history;

    void clear();
    Intensity_Control process(double strength);
    void axis_event(const SDL_GamepadAxisEvent *ev);
    void button_event(const SDL_GamepadButtonEvent *ev);
    static const char *name_of_variable(int var);
};

LEAVE_NAMESPACE(DGS)
