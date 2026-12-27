#pragma once
#include <stdbool.h>
void watch_settings_init(void);
bool watch_settings_active(void);
void watch_settings_back(void);
void watch_settings_exit(void);
void watch_settings_set_blanked(bool blanked);
unsigned watch_settings_brightness(void);
