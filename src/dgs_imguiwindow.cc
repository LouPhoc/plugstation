#include "dgs_imguiwindow.h"
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_render.h>
#include "../res/font/Inter.inc"

#define IMGUI_CONTEXT_KEY "dear.imgui.context"

SDL_Window *DGS::create_imgui_window(
    const char *title, int w, int h, SDL_WindowFlags flags)
{
    SDL_Window *window;
    SDL_Renderer *renderer;
    ImGuiContext *context;
    ImGuiIO *io;
    ImGuiStyle *style;
    float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());

    if (!SDL_CreateWindowAndRenderer(
            title, (int)(scale * w), (int)(scale * h),
            flags | SDL_WINDOW_HIGH_PIXEL_DENSITY,
            &window, &renderer))
        return NULL;

    SDL_SetRenderScale(renderer, scale, scale);

    IMGUI_CHECKVERSION();
    context = ImGui::CreateContext();
    ImGui::SetCurrentContext(context);
    io = &ImGui::GetIO();
    io->ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io->IniFilename = NULL;
    io->LogFilename = NULL;
    ImGui::StyleColorsDark();
    style = &ImGui::GetStyle();
    style->ScaleAllSizes(scale);
    style->FontScaleDpi = scale;

   io->Fonts->AddFontFromMemoryCompressedTTF(
       Inter_compressed_data, Inter_compressed_size, 16.0);

    if (!SDL_SetPointerProperty(
            SDL_GetWindowProperties(window), IMGUI_CONTEXT_KEY, context) ||
        !ImGui_ImplSDL3_InitForSDLRenderer(window, renderer) ||
        !ImGui_ImplSDLRenderer3_Init(renderer))
    {
        ImGui::DestroyContext(context);
        SDL_DestroyRenderer(SDL_GetRenderer(window));
        SDL_DestroyWindow(window);
        return NULL;
    }

    return window;
}

void DGS::destroy_imgui_window(SDL_Window *window)
{
    ImGuiContext *context;

    if (window)
    {
        context = activate_imgui_window(window);
        ImGui_ImplSDLRenderer3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext(context);
        SDL_DestroyRenderer(SDL_GetRenderer(window));
        SDL_DestroyWindow(window);
    }
}

void DGS::begin_imgui_frame(SDL_Window *window)
{
    activate_imgui_window(window);
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
}

void DGS::end_imgui_frame(SDL_Window *window)
{
    SDL_Renderer *renderer;
    activate_imgui_window(window);
    ImGui::Render();
    renderer = SDL_GetRenderer(window);
    SDL_RenderClear(renderer);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
    SDL_RenderPresent(renderer);
}

bool DGS::process_imgui_event(SDL_Window *window, SDL_Event *event)
{
    SDL_Window *event_window = SDL_GetWindowFromEvent(event);
    if (event_window && event_window != window) return false;
    activate_imgui_window(window);
    return ImGui_ImplSDL3_ProcessEvent(event);
}

ImGuiContext *DGS::activate_imgui_window(SDL_Window *window)
{
    ImGuiContext *context = (ImGuiContext *)SDL_GetPointerProperty(
        SDL_GetWindowProperties(window), IMGUI_CONTEXT_KEY, NULL);
    ImGui::SetCurrentContext(context);
    return context;
}
