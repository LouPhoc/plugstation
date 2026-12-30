#include "dgs_intensity.h"
#include "dgs_utility.h"
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_timer.h>
#include <math.h>

#define ATTACK_TIME 0.25
#define DECAY_TIME 1.0
#define AXIS_DEAD_ZONE_PERCENT 15
#define BUTTON_SEQUENCE_INTERVAL SDL_MS_TO_NS(250)

using Global_Data = DGS::Intensity_Tracker::Global_Data;
using Periodic_Data = DGS::Intensity_Tracker::Periodic_Data;
using Smooth_Data = DGS::Intensity_Tracker::Smooth_Data;
using History_Data = DGS::Intensity_Tracker::History_Data;

ENTER_NAMESPACE(DGSI)

static constexpr int analog_button_axes[] =
{
    SDL_GAMEPAD_AXIS_LEFT_TRIGGER,
    SDL_GAMEPAD_AXIS_RIGHT_TRIGGER
};

#if 0
static constexpr uint dpad_button_mask =
    (1u << SDL_GAMEPAD_BUTTON_DPAD_UP) |
    (1u << SDL_GAMEPAD_BUTTON_DPAD_DOWN) |
    (1u << SDL_GAMEPAD_BUTTON_DPAD_LEFT) |
    (1u << SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
#endif

bool axis_is_analog_button(int axis)
{
    size_t i;
    for (i = 0; i < countof(analog_button_axes); ++i)
    {
        if (axis == analog_button_axes[i])
            return true;
    }
    return false;
}

bool button_is_dpad(int button)
{
    return button == SDL_GAMEPAD_BUTTON_DPAD_UP ||
        button == SDL_GAMEPAD_BUTTON_DPAD_DOWN ||
        button == SDL_GAMEPAD_BUTTON_DPAD_LEFT ||
        button == SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
}

bool in_dead_zone(int value)
{
    int dead = AXIS_DEAD_ZONE_PERCENT * 32768 / 100;
    int absv = (value < 0) ? -value : value;
    return absv <= dead;
}

inline void envelope(double *y, double k, double x)
{
    *y = *y * k + x * (1 - k);
}
inline void envelope2(double *y, double k1, double k2, double x)
{
    envelope(y, (x > *y) ? k1 : k2, x);
}

LEAVE_NAMESPACE(DGSI)

void DGS::Intensity_Tracker::clear()
{
    this->period_start = {};
    this->global = {};
    this->periodic = {};
    this->smooth = {};
    this->history = {};
}

static void process_end_of_period(DGS::Intensity_Tracker *self, uint64_t /* start */, uint64_t end)
{
    Global_Data *g = &self->global;
    Periodic_Data *p = &self->periodic;
    int i;

    for (i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; ++i)
    {
        uint b = g->n_button_bits & (1u << i);
        uint d = g->d_button_bits & (1u << i);
        if (b | d)
        {
            uint64_t t = end - g->nd_button_press_time[i];
            uint64_t *h = d ? &p->direction_held : &p->button_held;
            *h = DGS::max(*h, t);
        }
    }
    for (i = 0; i < SDL_GAMEPAD_AXIS_COUNT; ++i)
    {
        uint64_t t = end - g->axis_press_time[i];
        if (g->a_button_bits & (1u << i))
        {
            p->button_held = DGS::max(p->button_held, t);
        }
        else if (g->axis_bits & (1u << i))
        {
            p->direction_held = DGS::max(p->direction_held, t);
        }
    }

    if (g->last_button_pressed_type[0] != 0 &&
        end - g->last_button_pressed_time[0] > BUTTON_SEQUENCE_INTERVAL)
    {
        g->button_repetition = 0;
        g->button_alternance = 0;
        g->burst_count = 0;
    }
}

DGS::Intensity_Control DGS::Intensity_Tracker::process()
{
    Global_Data *g = &this->global;
    Periodic_Data *p = &this->periodic;
    Smooth_Data *s = &this->smooth;
    size_t i;

    Optional<uint64_t> start = this->period_start;
    uint64_t end = SDL_GetTicksNS();

    if (start.valid) process_end_of_period(this, start.value, end);
    this->period_start.valid = true;
    this->period_start.value = end;

    /* TODO adjustable calibration data */

    double cal[NUMBER_OF_TRACKED_VARIABLES];
    cal[IT_BUTTONS] = 1 / 100.0;
    cal[IT_DIRECTIONS] = 1 / 100.0;
    cal[IT_COMBINATIONS] = 1 / 10.0;
    cal[IT_REPETITION] = 1 / 20.0;
    cal[IT_ALTERNANCE] = 1 / 20.0;
    cal[IT_BURST] = 1 / 50.0;
    cal[IT_BUTTON_SUSTAIN] = 1 / 10.0;
    cal[IT_DIRECTION_SUSTAIN] = 1 / 10.0;

    /* */

    if (start.valid)
    {
        const double t = 1e-9 * (double)(end - start.value);
        const double r = 1 / t;
        const double k1 = (ATTACK_TIME > 0) ? exp(-t / (ATTACK_TIME / 6.91)) : 0.0;
        const double k2 = (DECAY_TIME > 0) ? exp(-t / (DECAY_TIME / 6.91)) : 0.0;
        uint h = this->history.index;

        double vars[NUMBER_OF_TRACKED_VARIABLES];

        vars[IT_BUTTONS] = p->button_press_16b * (r / 32768);
        vars[IT_DIRECTIONS] = p->directional_travel * (r / 32768);
        vars[IT_COMBINATIONS] = DGS::max(0, (int)p->max_button_sim - 1);
        vars[IT_REPETITION] = g->button_repetition ? (g->button_repetition - 1) : 0;
        vars[IT_ALTERNANCE] = 0.5f * g->button_alternance;
        vars[IT_BURST] = p->max_burst_count;
        vars[IT_BUTTON_SUSTAIN] = 1e-9 * p->button_held;
        vars[IT_DIRECTION_SUSTAIN] = 1e-9 * p->direction_held;

        for (i = 0; i < NUMBER_OF_TRACKED_VARIABLES; ++i)
        {
            double v = cal[i] * vars[i];
            this->history.data[i][h] = (float)v;
            DGSI::envelope2(&s->data[i], k1, k2, v);
        }

        h = h + 1;
        h = (h != TRACKER_HISTORY_SIZE) ? h : 0;
        this->history.index = h;
    }

    /* TODO calc controls */

    Intensity_Control contribs[NUMBER_OF_TRACKED_VARIABLES];
    contribs[IT_BUTTONS] =
        { .full = 0.0,  .speed = 0.25, .punch = 0.5,  .stim = 0.75, };
    contribs[IT_DIRECTIONS] =
        { .full = 0.0,  .speed = 0.25, .punch = 0.5,  .stim = 0.75, };
    contribs[IT_COMBINATIONS] =
        { .full = 0.25, .speed = 0.5,  .punch = 0.75, .stim = 0.0, };
    contribs[IT_REPETITION] =
        { .full = 0.25, .speed = 0.5,  .punch = 0.75, .stim = 0.0, };
    contribs[IT_ALTERNANCE] =
        { .full = 0.5,  .speed = 0.75, .punch = 0.0,  .stim = 0.25, };
    contribs[IT_BURST] =
        { .full = 0.5,  .speed = 0.75, .punch = 0.0,  .stim = 0.25, };
    contribs[IT_BUTTON_SUSTAIN] =
        { .full = 0.75, .speed = 0.0,  .punch = 0.25, .stim = 0.5, };
    contribs[IT_DIRECTION_SUSTAIN] =
        { .full = 0.75, .speed = 0.0,  .punch = 0.25, .stim = 0.5, };

    Intensity_Control result = {};
    for (i = 0; i < NUMBER_OF_TRACKED_VARIABLES; ++i)
    {
        result.full += contribs[i].full * s->data[i];
        result.speed += contribs[i].speed * s->data[i];
        result.punch += contribs[i].punch * s->data[i];
        result.stim += contribs[i].stim * s->data[i];
    }
    result.full = min(1.0, result.full);
    result.speed = min(1.0, result.speed);
    result.punch = min(1.0, result.punch);
    result.stim = min(1.0, result.stim);

    /* */

    *p = {};
    p->max_button_sim = __builtin_popcount(g->n_button_bits) + __builtin_popcount(g->a_button_bits);
    p->max_burst_count = g->burst_count;

    /* */
    return result;
}

void DGS::Intensity_Tracker::axis_event(const SDL_GamepadAxisEvent *ev)
{
    Global_Data *g = &this->global;
    Periodic_Data *p = &this->periodic;
    int axis = ev->axis;
    int value = ev->value;
    int oldvalue = g->axis_value[axis];
    int vdif = value - oldvalue;
    int travel = (vdif < 0) ? -vdif : vdif;
    uint32_t sim;

    if (axis < 0 || axis >= SDL_GAMEPAD_AXIS_COUNT)
        return;

    if (DGSI::axis_is_analog_button(axis))
    {
        if (value && !oldvalue)
        {
            bool in_sequence =
                ev->timestamp - g->last_button_pressed_time[0] <= BUTTON_SEQUENCE_INTERVAL;

            g->a_button_bits |= 1u << axis;
            g->axis_press_time[axis] = ev->timestamp;

            if (in_sequence)
                g->burst_count += 1;
            else
                g->burst_count = 1;
            if (g->burst_count > p->max_burst_count)
                p->max_burst_count = g->burst_count;

            if (g->last_button_pressed[1] == axis &&
                g->last_button_pressed_type[1] == 2 &&
                (g->last_button_pressed[1] != g->last_button_pressed[0] ||
                 g->last_button_pressed_type[1] != g->last_button_pressed_type[0]) &&
                in_sequence)
            {
                g->button_alternance += 1;
            }
            else
            {
                g->button_alternance = 0;
            }

            g->last_button_pressed[1] = g->last_button_pressed[0];
            g->last_button_pressed_type[1] = g->last_button_pressed_type[0];
            g->last_button_pressed_time[1] = g->last_button_pressed_time[0];

            if (g->last_button_pressed[0] == axis &&
                g->last_button_pressed_type[0] == 2 &&
                in_sequence)
            {
                g->button_repetition += 1;
            }
            else
            {
                g->button_repetition = 1;
            }

            g->last_button_pressed[0] = axis;
            g->last_button_pressed_type[0] = 2;
            g->last_button_pressed_time[0] = ev->timestamp;

            sim = __builtin_popcount(g->n_button_bits) + __builtin_popcount(g->a_button_bits);
            p->max_button_sim = DGS::max(p->max_button_sim, sim);
        }
        else if (!value && oldvalue)
        {
            g->a_button_bits &= ~(1u << axis);
        }

        // p->a_button_travel += travel;

        if (vdif > 0)
            p->button_press_16b += travel;
    }
    else
    {
        bool dz = DGSI::in_dead_zone(value);
        bool olddz = !(g->axis_bits & 1u << axis);
        if (!dz)
        {
            g->axis_bits |= 1u << axis;
            p->directional_travel += travel;
            if (olddz) g->axis_press_time[axis] = ev->timestamp;
        }
        else
        {
            g->axis_bits &= ~(1u << axis);
        }
    }

    g->axis_value[axis] = value;
}

void DGS::Intensity_Tracker::button_event(const SDL_GamepadButtonEvent *ev)
{
    Global_Data *g = &this->global;
    Periodic_Data *p = &this->periodic;
    int button = ev->button;
    bool down = ev->down;
    bool dpad;
    uint *bits;
    uint32_t sim;

    if (button < 0 || button >= SDL_GAMEPAD_BUTTON_COUNT)
        return;

    dpad = DGSI::button_is_dpad(button);
    bits = dpad ? &g->d_button_bits : &g->n_button_bits;

    if (down)
    {
        *bits |= 1u << button;
        g->nd_button_press_time[button] = ev->timestamp;
    }
    else
    {
        *bits &= ~(1u << button);
    }

    if (down && !dpad)
    {
        bool in_sequence =
            ev->timestamp - g->last_button_pressed_time[0] <= BUTTON_SEQUENCE_INTERVAL;

        if (in_sequence)
            g->burst_count += 1;
        else
            g->burst_count = 1;
        if (g->burst_count > p->max_burst_count)
            p->max_burst_count = g->burst_count;

        if (g->last_button_pressed[1] == button &&
            g->last_button_pressed_type[1] == 1 &&
            (g->last_button_pressed[1] != g->last_button_pressed[0] ||
             g->last_button_pressed_type[1] != g->last_button_pressed_type[0]) &&
            in_sequence)
        {
            g->button_alternance += 1;
        }
        else
        {
            g->button_alternance = 0;
        }

        g->last_button_pressed[1] = g->last_button_pressed[0];
        g->last_button_pressed_type[1] = g->last_button_pressed_type[0];
        g->last_button_pressed_time[1] = g->last_button_pressed_time[0];

        if (g->last_button_pressed[0] == button &&
            g->last_button_pressed_type[0] == 1 &&
            in_sequence)
        {
            g->button_repetition += 1;
        }
        else
        {
            g->button_repetition = 1;
        }

        g->last_button_pressed[0] = button;
        g->last_button_pressed_type[0] = 1;
        g->last_button_pressed_time[0] = ev->timestamp;
    }

    if (down && !dpad)
    {
        p->button_press_16b += 32768;

        sim = __builtin_popcount(g->n_button_bits) + __builtin_popcount(g->a_button_bits);
        p->max_button_sim = DGS::max(p->max_button_sim, sim);
    }

    if (down && dpad)
    {
        p->directional_travel += 32768;
    }
}

const char *DGS::Intensity_Tracker::name_of_variable(int var)
{
    switch (var)
    {
    case IT_BUTTONS: return "Buttons";
    case IT_DIRECTIONS: return "Directions";
    case IT_COMBINATIONS: return "Combinations";
    case IT_REPETITION: return "Repetition";
    case IT_ALTERNANCE: return "Alternance";
    case IT_BURST: return "Burst";
    case IT_BUTTON_SUSTAIN: return "Button sustain";
    case IT_DIRECTION_SUSTAIN: return "Directional sustain";
    }
    __builtin_unreachable();
}
