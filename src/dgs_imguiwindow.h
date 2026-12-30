#pragma once

ENTER_NAMESPACE(DGS)

SDL_Window *create_imgui_window(
    const char *title, int w, int h, SDL_WindowFlags flags);
void destroy_imgui_window(SDL_Window *window);
void begin_imgui_frame(SDL_Window *window);
void end_imgui_frame(SDL_Window *window);
bool process_imgui_event(SDL_Window *window, SDL_Event *event);
ImGuiContext *activate_imgui_window(SDL_Window *window);

LEAVE_NAMESPACE(DGS)
