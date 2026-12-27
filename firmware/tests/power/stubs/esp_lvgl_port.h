#pragma once
#include "esp_err.h"
typedef enum {
    LVGL_PORT_EVENT_DISPLAY = 0x01,
    LVGL_PORT_EVENT_TOUCH   = 0x02,
    LVGL_PORT_EVENT_ENCODER = 0x04,
    LVGL_PORT_EVENT_USER    = 0x80,
} lvgl_port_event_type_t;
esp_err_t lvgl_port_stop(void);
esp_err_t lvgl_port_task_wake(lvgl_port_event_type_t event, void *param);
