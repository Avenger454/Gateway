#pragma once
#include "FreeRTOS.h"
#include <stddef.h>
static inline BaseType_t xTaskCreatePinnedToCore(void (*fn)(void *),const char *name,unsigned stack,void *arg,unsigned pri,void *handle,unsigned core){
 (void)fn;(void)name;(void)stack;(void)arg;(void)pri;(void)handle;(void)core;return pdPASS;
}
static inline void vTaskDelay(unsigned n){(void)n;}
static inline void vTaskDelete(void *p){(void)p;}
