#include "dgs_resource.h"
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_mutex.h>
namespace {
#include "../res/icon/PlugStation.inc"
}

SDL_Surface *DGS::GetAppIcon()
{
    static SDL_Surface *icon = NULL;
    static SDL_InitState init = {};
    if (SDL_ShouldInit(&init))
    {
        SDL_IOStream *stream = SDL_IOFromMem(PlugStation_png, PlugStation_png_len);
        icon = SDL_LoadPNG_IO(stream, true);
        SDL_SetInitialized(&init, true);
    }
    return icon;
}
