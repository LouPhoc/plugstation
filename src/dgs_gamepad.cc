#include "dgs_gamepad.h"
#include "dgs_utility.h"
#include <SDL3/SDL.h>

DGS::Gamepad_ID DGS::gamepad_id(SDL_Gamepad *pad)
{
    DGS::Gamepad_ID id;
    if (!pad) return {};
    SDL_GUID guid = SDL_GetGamepadGUIDForID(SDL_GetGamepadID(pad));
    memcpy(id.guid, &guid.data, 16);
    id.serial = DGS::string(SDL_GetGamepadSerial(pad));
    id.path = DGS::string(SDL_GetGamepadPath(pad));
    return id;
}

SDL_Gamepad *DGS::open_gamepad(
    const DGS::Gamepad_ID *pad_id, SDL_JoystickID *ids, int count)
{
    SDL_Gamepad *full_match = NULL;
    SDL_Gamepad *partial_match = NULL;
    int i;

    if (!pad_id->valid)
        return {};

    for (i = 0; i < count && !full_match; ++i)
    {
        SDL_Gamepad *current;
        SDL_JoystickID id = ids[i];
        SDL_GUID guid;

        guid = SDL_GetGamepadGUIDForID(id);
        if (memcmp(&guid.data, pad_id->guid, 16) != 0)
            continue;

        current = SDL_OpenGamepad(id);
        if (current)
        {
            const char *serial = SDL_GetGamepadSerial(current);
            const char *path = SDL_GetGamepadPath(current);

            bool same_serial = (!serial) ? (!pad_id->serial) :
                (pad_id->serial && strcmp(serial, pad_id->serial) == 0);
            bool same_path = (!path) ? (!pad_id->path) :
                (pad_id->path && strcmp(path, pad_id->path) == 0);

            if (same_serial && same_path && !full_match)
                full_match = current;
            else if (same_serial && !partial_match)
                partial_match = current;
            else
                SDL_CloseGamepad(current);
        }
    }

    if (full_match)
    {
        if (partial_match)
            SDL_CloseGamepad(partial_match);
        return full_match;
    }
    else if (partial_match)
    {
        return partial_match;
    }
    else
    {
        return NULL;
    }
}
