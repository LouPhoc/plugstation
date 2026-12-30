#pragma once

ENTER_NAMESPACE(DGS)

struct Gamepad_ID
{
    bool valid;
    uint8_t guid[16];
    const char *serial;
    const char *path;
};

Gamepad_ID gamepad_id(SDL_Gamepad *pad);
SDL_Gamepad *open_gamepad(const Gamepad_ID *pad_id, SDL_JoystickID *ids, int count);

LEAVE_NAMESPACE(DGS)
