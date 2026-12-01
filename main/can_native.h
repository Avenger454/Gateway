#pragma once
#include "esp_err.h"
esp_err_t can_native_init(void);
void can_native_poll(void);
void can_native_report(void);
