#pragma once

ENTER_NAMESPACE(DGS)

const char *get_pref_path();
const char *get_pref_file(const char *filename);

void update_calibration_data(json_t **cal, const char *dev, float curve, float limit);
void save_calibration_data(json_t **cal, SDL_TimerID *timer, uint32_t delay);
void recall_calibration_data(const char *dev, float *curve, float *limit);

LEAVE_NAMESPACE(DGS)
