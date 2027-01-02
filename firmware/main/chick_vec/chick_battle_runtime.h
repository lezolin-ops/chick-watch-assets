#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

void chick_battle_runtime_create(lv_obj_t *parent);
bool chick_battle_runtime_start(void);
void chick_battle_runtime_stop(void);
bool chick_battle_runtime_active(void);
void chick_battle_request_start(void);
void chick_battle_request_stop(void);
void chick_battle_runtime_poll_requests(void);
void chick_battle_runtime_tick(uint32_t dt_ms);
bool chick_battle_runtime_touch(bool pressed, int16_t x, int16_t y);
lv_obj_t *chick_battle_runtime_layer(void);

#ifdef __cplusplus
}
#endif
