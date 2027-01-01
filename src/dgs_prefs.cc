#include "dgs_prefs.h"
#include "dgs_utility.h"
#include "dgs_config.h"
#include <SDL3/SDL.h>
#include <jansson.h>

const char *DGS::get_pref_path()
{
    static SDL_InitState init = {};
    static const char *path;

    if (SDL_ShouldInit(&init))
    {
        char *dir;
        char org_id[] = PROJECT_IDENTIFIER;
        char *app_id = strrchr(org_id, '.');
        *app_id++ = '\0';
        dir = SDL_GetPrefPath(org_id, app_id);
        path = DGS::string(dir);
        SDL_free(dir);
        SDL_SetInitialized(&init, true);
    }

    return path;
}

const char *DGS::get_pref_file(const char *filename)
{
    return DGS::stringf("%s%s", get_pref_path(), filename);
}

void DGS::update_calibration_data(json_t **cal, const char *dev, float curve, float limit)
{
    json_t *entry = json_object();
    if (!*cal) *cal = json_object();
    json_object_set_new(*cal, dev, entry);
    json_object_set_new(entry, "curve", json_real(curve));
    json_object_set_new(entry, "limit", json_real(limit));
}

void DGS::save_calibration_data(json_t **cal, SDL_TimerID *timer, uint32_t delay)
{
    if (!timer)
    {
        json_t *json;
        json_error_t error;
        const char *file_path = DGS::get_pref_file("calibration.json");

        json = json_load_file(file_path, 0, &error);
        if (json && !json_is_object(json))
        {
            json_decref(json);
            json = NULL;
        }
        if (!json)
        {
            json = json_object();
        }

        json_object_update_new(json, *cal);
        *cal = NULL;

        json_dump_file(json, file_path, JSON_INDENT(4));
        json_decref(json);
    }
    else
    {
        if (*timer)
        {
            SDL_RemoveTimer(*timer);
            *timer = 0;
        }

        *timer = SDL_AddTimer(
            delay,
            [](void *userdata, SDL_TimerID, uint32_t) -> uint32_t
            {
                SDL_RunOnMainThread(
                    [](void *userdata)
                    {
                        json_t **cal = (json_t **)userdata;
                        DGS::save_calibration_data(cal, NULL, 0);
                    },
                    userdata, true);
                return 0;
            },
            cal);
    }
}

void DGS::recall_calibration_data(const char *dev, float *curve, float *limit)
{
    json_t *cal;
    json_t *val;
    json_t *json;
    json_error_t error;
    const char *file_path = DGS::get_pref_file("calibration.json");

    json = json_load_file(file_path, 0, &error);
    if (!json || !json_is_object(json))
        return;

    cal = json_object_get(json, dev);
    if (!cal)
        return;

    val = json_object_get(cal, "curve");
    if (val && json_is_number(val))
        *curve = (float)clamp(json_number_value(val), -1.0, +1.0);

    val = json_object_get(cal, "limit");
    if (val && json_is_number(val))
        *limit = (float)clamp(json_number_value(val), 0.5, +1.0);
}
