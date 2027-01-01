#pragma once
#include "dgs_gamepad.h"
#include "dgs_intensity.h"
#include "dgs_pattern.h"

ENTER_NAMESPACE(SEX)
struct Client;
struct Sink;
struct Output;
enum Notification : int;
LEAVE_NAMESPACE(SEX)

ENTER_NAMESPACE(DGS)
struct Gamepad_Persistent_ID;
struct Intensity_Tracker;

struct Application
{
    SDL_Window *window;
    SDL_Gamepad *gamepad;
    DGS::Gamepad_ID gamepad_id;
    bool gamepad_ever_opened;
    SDL_JoystickID *all_gamepads;
    int num_gamepads;
    uint frames;
    Optional<uint64_t> frame_ticks;
    uint64_t frame_interval;
    Optional<uint64_t> intensity_ticks;
    uint64_t intensity_interval;
    const char *server;
    SEX::Client *client;
    SEX::Sink *sink;
    SDL_TimerID discovery_timer;
    SDL_TimerID try_reconnect_timer;
    Intensity_Tracker *intensity;
    float cal_curve;
    float cal_limit;
    float strength;
    SDL_TimerID save_calibration_timer;
    json_t *new_calibration_data;
    Pattern pattern;
    size_t pattern_hist_index;
    float pattern_hist[100];

    void redisplay();
    void select_gamepad(SDL_JoystickID id);
    void select_default_gamepad();
    void select_output(SEX::Output *out);
    void update_gamepad_list();

    void on_iterate();
    void on_event(SDL_Event *event);
    void on_client_notification(SEX::Notification notification);
    void on_frame();
};

LEAVE_NAMESPACE(DGS)
