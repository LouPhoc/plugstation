#include "dgs_application.h"
#include "dgs_gamepad.h"
#include "dgs_intensity.h"
#include "dgs_imguiwindow.h"
#include "dgs_resource.h"
#include "dgs_sex.h"
#include "dgs_uigadgets.h"
#include "dgs_prefs.h"
#include "dgs_utility.h"
#include "dgs_config.h"
#include "git_id.h"
#include <imgui.h>
#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <jansson.h>

#define DGS_WINDOW_WIDTH 900
#define DGS_WINDOW_HEIGHT 635
#define DGS_FRAME_COUNT 3
#define DGS_FRAME_RATE 60
#define DGS_CALLBACK_RATE 100
#define DGS_INTENSITY_RATE 50
#define DGS_DEFAULT_SERVER "ws://localhost:12345"

void DGS::Application::redisplay()
{
    this->frames = DGS_FRAME_COUNT;
}

void DGS::Application::select_gamepad(SDL_JoystickID id)
{
    if (this->gamepad && SDL_GetGamepadID(this->gamepad) == id)
        return;

    if (this->gamepad) SDL_CloseGamepad(this->gamepad);
    this->gamepad = SDL_OpenGamepad(id);
    this->gamepad_id = DGS::gamepad_id(this->gamepad);
    this->gamepad_ever_opened = true;

    this->intensity->clear();
    this->pattern = {};
    this->pattern.rng_init();
    memset(this->pattern_hist, 0, sizeof(this->pattern_hist));

    this->redisplay();
}

void DGS::Application::select_default_gamepad()
{
    int i;
    SDL_JoystickID default_id = 0;

    for (i = 0; !default_id && i < this->num_gamepads; ++i)
    {
        SDL_JoystickID id = this->all_gamepads[i];
        if (SDL_GetGamepadPlayerIndexForID(id) == 0)
            default_id = id;
    }

    if (default_id)
        select_gamepad(default_id);
}

void DGS::Application::select_output(SEX::Output *out)
{
    this->client->set_sink_output(this->sink, out);

    recall_calibration_data(
        out->feature->device->name, &this->cal_curve, &this->cal_limit);

    /* TODO */
}

void DGS::Application::update_gamepad_list()
{
    int num_gamepads = 0;
    SDL_JoystickID *gamepads = SDL_GetGamepads(&num_gamepads);
    if (!gamepads)
        ERROR("Failed to get the list of gamepads");
    SDL_free(this->all_gamepads);
    this->all_gamepads = gamepads;
    this->num_gamepads = num_gamepads;
    this->redisplay();
}

void DGS::Application::on_iterate()
{
    uint64_t ticks = SDL_GetPerformanceCounter();

    if (0)
        TRACE("iterate");

    this->client->perform();

    if (!this->intensity_ticks.valid ||
        ticks - this->intensity_ticks.value >= this->intensity_interval)
    {
        double outval;
        double delta = 1e-9 * (ticks - this->intensity_ticks.value);

        this->intensity_ticks.valid = true;
        this->intensity_ticks.value = ticks;

        this->pattern.control = this->intensity->process(strength);
        outval = this->pattern.process(delta);

        outval = remap0to1(this->cal_curve, outval);
        outval = min(outval, (double)this->cal_limit);

        this->sink->write(outval);

        this->pattern_hist[this->pattern_hist_index] = outval;
        this->pattern_hist_index += 1;
        if (this->pattern_hist_index == countof(this->pattern_hist))
            this->pattern_hist_index = 0;

        this->redisplay();
    }

    if (this->frames &&
        !(SDL_GetWindowFlags(window) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN | SDL_WINDOW_OCCLUDED)))
    {
        this->frames -= 1;
        if (!this->frame_ticks.valid ||
            ticks - this->frame_ticks.value >= this->frame_interval)
        {
            this->frame_ticks.valid = true;
            this->frame_ticks.value = ticks;

            DGS::begin_imgui_frame(this->window);
            this->on_frame();
            DGS::end_imgui_frame(this->window);
        }
    }
}

void DGS::Application::on_event(SDL_Event *event)
{
    if (DGS::process_imgui_event(this->window, event))
        this->redisplay();

    switch (event->type)
    {
        case SDL_EVENT_GAMEPAD_ADDED:
        {
            update_gamepad_list();
            if (!this->gamepad_ever_opened && this->num_gamepads != 0)
            {
                this->select_default_gamepad();
            }
            else if (!this->gamepad && this->gamepad_id.valid)
            {
                this->gamepad = DGS::open_gamepad(
                    &this->gamepad_id, this->all_gamepads, this->num_gamepads);
            }
            break;
        }

        case SDL_EVENT_GAMEPAD_REMOVED:
        {
            SDL_JoystickID id = event->gdevice.which;
            update_gamepad_list();
            if (this->gamepad && SDL_GetGamepadID(this->gamepad) == id)
            {
                SDL_CloseGamepad(this->gamepad);
                this->gamepad = NULL;
            }
            break;
        }

        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        {
            SDL_JoystickID id = event->gaxis.which;
            if (this->gamepad && id == SDL_GetGamepadID(this->gamepad))
                this->intensity->axis_event(&event->gaxis);
            break;
        }

        case SDL_EVENT_GAMEPAD_BUTTON_UP:
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        {
            SDL_JoystickID id = event->gbutton.which;
            if (this->gamepad && id == SDL_GetGamepadID(this->gamepad))
                this->intensity->button_event(&event->gbutton);
            break;
        }

        /* TODO */

        default:
        {
            if (0)
            {
                TRACE("event: %s", SDL_GetEventName(event->type, "OTHER"));
            }
            break;
        }
    }
}

void DGS::Application::on_client_notification(SEX::Notification notification)
{
    switch (notification)
    {
        case SEX::NEW_CONNECTION:
        {
            INFO("New connection to %s", this->server);
            break;
        }

        case SEX::OK_CONNECTION:
        {
            INFO("Connection OK");
            break;
        }

        case SEX::FAILED_CONNECTION:
        {
            uint retry_delay = 5;

            INFO("Connection failure. Next try in %u seconds.", retry_delay);

            if (this->discovery_timer)
            {
                SDL_RemoveTimer(this->discovery_timer);
                this->discovery_timer = 0;
            }

            this->try_reconnect_timer = SDL_AddTimer(
                retry_delay * 1000,
                [](void *userdata, SDL_TimerID, uint32_t) -> uint32_t
                {
                    SDL_RunOnMainThread(
                        [](void *userdata)
                        {
                            DGS::Application *app = (DGS::Application *)userdata;
                            SEX::Client *client = app->client;
                            client->connect(app->server);
                        },
                        userdata, true);
                    return 0;
                },
                this);

            break;
        }

        case SEX::DEVICE_GONE:
        {
            SEX::Client *client = this->client;
            uint32_t discovery_timeout_minutes = 5;
            INFO("Device gone, discovering for %u minutes until it reappears.", (uint)discovery_timeout_minutes);
            client->scan(true);
            if (this->discovery_timer)
            {
                SDL_RemoveTimer(this->discovery_timer);
                this->discovery_timer = 0;
            }
            this->discovery_timer = SDL_AddTimer(
                discovery_timeout_minutes * 60000,
                [](void *userdata, SDL_TimerID, uint32_t) -> uint32_t
                {
                    SDL_RunOnMainThread(
                        [](void *userdata)
                        {
                            DGS::Application *app = (DGS::Application *)userdata;
                            SEX::Client *client = app->client;
                            client->scan(false);
                        },
                        userdata, true);
                    return 0;
                },
                this);
            break;
        }

        case SEX::DEVICE_LIST_CHANGED:
        {
            SEX::Client *client = this->client;
            SEX::Sink *sink = this->sink;
            SEX::Output *out = NULL;
            if (!sink->id.server && client->num_outputs > 0)
            {
                TRACE("First intimate device seen, connecting");
                out = &client->outputs[0];
                this->select_output(out);
            }

            if (!out)
                out = client->find_output(this->sink->id);

            if (out && this->discovery_timer)
            {
                INFO("Discovery success, stopping scan.");
                client->scan(false);
                SDL_RemoveTimer(this->discovery_timer);
                this->discovery_timer = 0;
            }

            this->redisplay();
            break;
        }
    }
}

/* */

void DGS::Application::on_frame()
{
    ImGuiIO *io = &ImGui::GetIO();
    char textbuf[256];

    ImGui::SetNextWindowPos(ImVec2{});
    ImGui::SetNextWindowSize(io->DisplaySize);

   if (ImGui::Begin("##main", NULL, ImGuiWindowFlags_NoDecoration))
   {
       SDL_JoystickID gamepad_id;
       SEX::Output *out;
       bool save;

       if (ImGui::BeginTable("##device-and-network", 3, ImGuiTableFlags_BordersInnerV))
       {
           ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch, 3.0f);
           ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch, 2.0f);
           ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch, 2.0f);

           ImGui::TableNextColumn();
           ImGui::TextColored(ImColor(0xff, 0xaa, 0x00, 0xff), "Device");
           ImGui::Indent();

           if (ImGui::BeginTable("##device-select", 2, ImGuiTableFlags_SizingStretchProp))
           {
               ImGui::TableNextColumn();
               ImGui::AlignTextToFramePadding();
               ImGui::Text("Gamepad");

               ImGui::TableNextColumn();
               ImGui::SetNextItemWidth(-FLT_MIN);
               gamepad_id = DGS::GamepadCombo(
                   "##gamepad", this->gamepad ? SDL_GetGamepadID(this->gamepad) : 0,
                   this->all_gamepads, this->num_gamepads);
               if (gamepad_id)
                   this->select_gamepad(gamepad_id);

               ImGui::TableNextColumn();
               ImGui::AlignTextToFramePadding();
               ImGui::Text("Intimate");

               ImGui::TableNextColumn();
               ImGui::SetNextItemWidth(-FLT_MIN);
               out = DGS::SexOutputCombo(
                   "##intimate", this->client, this->sink->id);
               if (out)
                   this->select_output(out);

               ImGui::EndTable();
           }

           ImGui::Unindent();

           ImGui::TableNextColumn();
           ImGui::TextColored(ImColor(0xff, 0xaa, 0x00, 0xff), "Calibration");
           ImGui::Indent();
           ImGui::BeginDisabled(this->client->find_output(this->sink->id) == NULL);

           CurvePreview("curve", this->cal_curve, this->cal_limit, ImVec2{50, 50});

           ImGui::SameLine();

           if (ImGui::BeginTable("##cal-table", 2))
           {
               ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
               ImGui::TableNextColumn();

               save = false;
               ImGui::AlignTextToFramePadding();
               ImGui::Text("Curve");
               ImGui::TableNextColumn();
               ImGui::SetNextItemWidth(-FLT_MIN);
               if (ImGui::SliderFloat("##curve", &this->cal_curve, -1.0, +1.0, ""))
                   save = true;
               if (ImGui::IsItemActive() || ImGui::IsItemHovered())
               {
                   ImGui::BeginTooltip();
                   ImGui::Text("%.2f", this->cal_curve);
                   ImGui::EndTooltip();
               }
               ImGui::TableNextColumn();
               ImGui::AlignTextToFramePadding();
               ImGui::Text("Limit");
               ImGui::TableNextColumn();
               ImGui::SetNextItemWidth(-FLT_MIN);
               if (ImGui::SliderFloat("##limit", &this->cal_limit, 0.5, 1.0, ""))
                   save = true;
               if (ImGui::IsItemActive() || ImGui::IsItemHovered())
               {
                   ImGui::BeginTooltip();
                   ImGui::Text("%.2f", this->cal_limit);
                   ImGui::EndTooltip();
               }
               if (save)
               {
                   DGS::update_calibration_data(
                       &this->new_calibration_data, this->sink->id.device_name, this->cal_curve, this->cal_limit);
                   DGS::save_calibration_data(
                       &this->new_calibration_data, &this->save_calibration_timer, 1000);
               }
               ImGui::EndTable();
           }

           ImGui::EndDisabled();
           ImGui::Unindent();

           ImGui::TableNextColumn();
           ImGui::TextColored(ImColor(0xff, 0xaa, 0x00, 0xff), "Network");

           ImGui::Indent();

           ImGui::AlignTextToFramePadding();
           ImGui::Text("Status");
           ImGui::SameLine();
           StatusLed("", this->client->net_ok() ? LedStatus::On : LedStatus::Error);
           ImGui::AlignTextToFramePadding();
           ImGui::Text("Server");
           ImGui::SameLine();
           strncpy(textbuf, this->server, sizeof(textbuf));
           textbuf[sizeof(textbuf) - 1] = '\0';
           if (ImGui::InputText("##", textbuf, sizeof(textbuf)) &&
               ImGui::IsItemDeactivatedAfterEdit())
           {
               if (this->try_reconnect_timer)
               {
                   SDL_RemoveTimer(this->try_reconnect_timer);
                   this->try_reconnect_timer = 0;
               }
               if (this->discovery_timer)
               {
                   SDL_RemoveTimer(this->discovery_timer);
                   this->discovery_timer = 0;
               }
               this->server = DGS::string(textbuf);
               this->client->connect(server);
           }

           ImGui::Unindent();

           ImGui::EndTable();
       }

       ImGui::Separator();

       ImGui::TextColored(ImColor(0xff, 0xaa, 0x00, 0xff), "Action");

       ImGui::Indent();

       {
           const DGS::Intensity_Tracker::History_Data *h = &this->intensity->history;
           const DGS::Intensity_Tracker::Smooth_Data *s = &this->intensity->smooth;
           ImVec2 size = {350, 50};
           uint i;

           if (ImGui::BeginTable("Inputs", 2))
           {
               for (i = 0; i < NUMBER_OF_TRACKED_VARIABLES; ++i)
               {
                   const char *name = Intensity_Tracker::name_of_variable(i);
                   ImGui::TableNextColumn();
                   ImGui::Text("%s", name);

                   MiniPlot(
                       size, h->data[i],
                       TRACKER_HISTORY_SIZE, h->index, TRACKER_HISTORY_SIZE,
                       0.0, 1.0, {true, (float)s->data[i]});
               }
               ImGui::EndTable();
           }
       }

       ImGui::Unindent();
       ImGui::Separator();

       if (ImGui::BeginTable("##tracking", 3, ImGuiTableFlags_BordersInnerV))
       {
           Intensity_Control ic;
           float percent;

           ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch, 2);
           ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 100);
           ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch, 2);

           ImGui::TableNextColumn();
           ImGui::TextColored(ImColor(0xff, 0xaa, 0x00, 0xff), "Tracking");

           ImGui::TableNextColumn();
           ImGui::TextColored(ImColor(0xff, 0xaa, 0x00, 0xff), "Strength");

           ImGui::TableNextColumn();
           ImGui::TextColored(ImColor(0xff, 0xaa, 0x00, 0xff), "Output");

           ImGui::TableNextColumn();
           ImGui::Indent();
           ic = this->pattern.control;
           DiamondPlot(
               "##diamond-plot",
               ic.full, ic.speed, ic.punch, ic.stim,
               "Fullness", "Speed", "Punch", "Stim",
               145.0);
           ImGui::Unindent();

           ImGui::TableNextColumn();
           ImGui::Indent();
           {
               const char *top_label = "Harder";
               const char *bottom_label = "Softer";
               float top_label_width;
               float bottom_label_width;
               float slider_width = 25;
               float max_width;
               float oldx;

               top_label_width = ImGui::CalcTextSize("Harder").x;
               bottom_label_width = ImGui::CalcTextSize("Softer").x;
               max_width = DGS::max(slider_width, DGS::max(top_label_width, bottom_label_width));

               oldx = ImGui::GetCursorPosX();
               ImGui::SetCursorPosX(oldx + 0.5 * (max_width - top_label_width));
               ImGui::TextUnformatted(top_label);
               ImGui::SetCursorPosX(oldx);

               percent = 100 * this->strength;
               oldx = ImGui::GetCursorPosX();
               ImGui::SetCursorPosX(oldx + 0.5 * (max_width - slider_width));
               ImGui::VSliderFloat("##strength", {slider_width, 145}, &percent, 10, 200, "");
               ImGui::SetCursorPosX(oldx);
               if (ImGui::IsItemActive() || ImGui::IsItemHovered())
               {
                   ImGui::BeginTooltip();
                   ImGui::Text("%.0f%%", percent);
                   ImGui::EndTooltip();
               }
               this->strength = percent / 100;

               oldx = ImGui::GetCursorPosX();
               ImGui::SetCursorPosX(oldx + 0.5 * (max_width - bottom_label_width));
               ImGui::TextUnformatted(bottom_label);
               ImGui::SetCursorPosX(oldx);
               ImGui::Dummy({});
           }
           ImGui::Unindent();

           ImGui::TableNextColumn();
           ImGui::Indent();
           ImGui::Text("Control signal");
           MiniPlot(
               ImVec2{350, 80}, this->pattern_hist,
               countof(this->pattern_hist), this->pattern_hist_index, countof(this->pattern_hist),
               0.0, 1.0, {});
           ImGui::Unindent();

           ImGui::Separator();
           ImGui::TextColored(ImColor(0xff, 0xaa, 0x00, 0xff), "About");
           ImGui::Indent();
#ifdef PROJECT_GIT_ID
           ImGui::Text("%s v%s (%s)", PROJECT_DISPLAY_NAME, PROJECT_VERSION, PROJECT_GIT_ID);
#else
           ImGui::Text("%s v%s", PROJECT_DISPLAY_NAME, PROJECT_VERSION);
#endif
           ImGui::Text("This software is free to use and distribute.");
           ImGui::TextLinkOpenURL("Visit website", "https://github.com/LouPhoc/plugstation");
           ImGui::SameLine(0, 25);
           ImGui::TextLinkOpenURL("Report problem", "https://github.com/LouPhoc/plugstation/issues");
           ImGui::SameLine(0, 25);
           ImGui::TextLinkOpenURL("Discuss", "https://github.com/LouPhoc/plugstation/discussions");
           ImGui::Unindent();

           ImGui::EndTable();
       }
   }
   ImGui::End();
}

/* */

SDL_AppResult SDLCALL SDL_AppInit(void **appstate, int, char *[])
{
    DGS::Application *app;
    SEX::Client *client;

    /* */

    SDL_SetMemoryFunctions(&malloc, &calloc, &realloc, &free);
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_MAIN_CALLBACK_RATE, STRINGIFY(DGS_CALLBACK_RATE));
    if (!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS|SDL_INIT_GAMEPAD))
    {
        ERROR("Failed to initialize subsystems");
        return SDL_APP_FAILURE;
    }

    /* */

    app = NEW(DGS::Application);
    *appstate = app;

    app->window = DGS::create_imgui_window(
        PROJECT_DISPLAY_NAME,
        DGS_WINDOW_WIDTH, DGS_WINDOW_HEIGHT,
        SDL_WINDOW_HIDDEN|SDL_WINDOW_RESIZABLE);
    if (!app->window)
        return SDL_APP_FAILURE;

    INFO("Renderer is %s", SDL_GetRendererName(
             SDL_GetRenderer(app->window)));

    SDL_SetWindowIcon(app->window, DGS::GetAppIcon());

    client = SEX::new_client();
    if (!client)
        return SDL_APP_FAILURE;
    app->server = DGS_DEFAULT_SERVER;
    app->client = client;
    app->sink = client->new_sink();

    client->calldata = app;
    client->notified = [](SEX::Notification notification, void *calldata)
    {
        DGS::Application *app = (DGS::Application *)calldata;
        app->on_client_notification(notification);
    };

    app->frame_interval = (uint64_t)(0.5 + SDL_GetPerformanceFrequency() / (double)DGS_FRAME_RATE);
    app->intensity_interval = (uint64_t)(0.5 + SDL_GetPerformanceFrequency() / (double)DGS_INTENSITY_RATE);
    app->intensity = NEW(DGS::Intensity_Tracker);
    app->cal_limit = 1.0f;
    app->strength = 1.0f;

    SDL_ShowWindow(app->window);

    app->update_gamepad_list();
    app->select_default_gamepad();
    client->connect(app->server);

    return SDL_APP_CONTINUE;
}

SDL_AppResult SDLCALL SDL_AppIterate(void *appstate)
{
    DGS::Application *app = (DGS::Application *)appstate;
    app->on_iterate();
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDLCALL SDL_AppEvent(void *appstate, SDL_Event *event)
{
    DGS::Application *app = (DGS::Application *)appstate;

    if (event->type == SDL_EVENT_QUIT)
        return SDL_APP_SUCCESS;

    app->on_event(event);
    return SDL_APP_CONTINUE;
}

void SDLCALL SDL_AppQuit(void *appstate, SDL_AppResult)
{
    DGS::Application *app = (DGS::Application *)appstate;
    if (app)
    {
        json_decref(app->new_calibration_data);
        app->client->free_sink(app->sink);
        app->client->destroy();
        free(app->intensity);
        SDL_free(app->all_gamepads);
        SDL_CloseGamepad(app->gamepad);
        DGS::destroy_imgui_window(app->window);
        free(app);
    }
}
