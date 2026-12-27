#pragma once
#include <stdint.h>
typedef void *TaskHandle_t;
void vTaskDelay(unsigned);
void vTaskDelete(void*);
int xTaskCreate(void (*fn)(void*),const char*,unsigned,void*,unsigned,TaskHandle_t*);
uint32_t ulTaskNotifyTake(int clear, unsigned ticks);
void xTaskNotifyGive(TaskHandle_t task);
