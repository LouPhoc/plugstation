#include "dgs_pattern.h"
#include "dgs_utility.h"

#define PATTERN_FREQUENCY_MIN 0.5
#define PATTERN_FREQUENCY_MAX 10.0
#define DRIFT_AMOUNT 0.05
#define FULLNESS_ATTEN 0.25

double DGS::Pattern::process(double delta)
{
    Intensity_Control ctl = this->control;
    double f = ctl.speed * (PATTERN_FREQUENCY_MAX - PATTERN_FREQUENCY_MIN) + PATTERN_FREQUENCY_MIN;
    double dd = f / delta;

    double drift1 = 1.0 + DRIFT_AMOUNT * xorshift32f(&this->rng_state);
    double drift2 = 1.0 + DRIFT_AMOUNT * xorshift32f(&this->rng_state);

    auto wrapped = [](double x) -> double
    {
        while (x >= 1) x -= 1;
        return x;
    };

    double p_ph = wrapped(this->pulse_phase + dd + drift1);
    double t_ph = wrapped(this->triangle_phase + dd + drift2);

    double p_v = (p_ph < 1.0/3.0) ? 1.0 : 0.0;
    double t_v = (t_ph < 0.5) ? (2 * t_ph) : (2 - 2 * t_ph);

    double p_a = DGS::max(0.0, ctl.punch - FULLNESS_ATTEN * ctl.full);
    double t_a = DGS::max(0.0, ctl.stim - FULLNESS_ATTEN * ctl.full);

    double out = ctl.full + p_a * p_v + t_a * t_v;

    this->pulse_phase = p_ph;
    this->triangle_phase = t_ph;

    return out;
}
