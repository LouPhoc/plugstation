#pragma once
#include "dgs_intensity.h"

ENTER_NAMESPACE(DGS)

struct Pattern
{
    // speed = normalized frequency
    // punch = pulse amplitude
    // stim = triangle amplitude
    // fullness = reduces amplitude / raises DC
    Intensity_Control control;

    // state
    uint32_t rng_state;
    double pulse_phase;
    double triangle_phase;

    void rng_init(uint32_t seed = 1234567890) { this->rng_state = seed; }
    double process(double delta);
};

LEAVE_NAMESPACE(DGS)
