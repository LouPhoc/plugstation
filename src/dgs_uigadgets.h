#pragma once
#include "dgs_sex.h"
#include <imgui.h>

ENTER_NAMESPACE(DGS)

SDL_JoystickID GamepadCombo(
    const char *label, SDL_JoystickID current,
    const SDL_JoystickID *pads, int count);

SEX::Output *SexOutputCombo(
    const char *label, SEX::Client *client,
    const SEX::Output_ID &current);

void MiniPlot(
    ImVec2 size,
    const float *buffer,
    size_t capacity,
    size_t head,
    size_t count,
    float low_y,
    float high_y,
    Optional<float> reference_y);

void DiamondPlot(
    const char *label,
    float north, float south,
    float west, float east,
    const char *north_text, const char *south_text,
    const char *west_text, const char *east_text,
    float size);

bool CurvePreview(const char *id, float curve, float limit, ImVec2 size);

enum class LedStatus { Off, On, Error, Warning };
void StatusLed(const char *label, LedStatus status, float radius = 5.0f);

void VSeparator();

LEAVE_NAMESPACE(DGS)
