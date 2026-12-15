#pragma once
#include "esp_err.h"
esp_err_t can_native_init(unsigned rate);
void can_native_poll(void);
void can_native_report(void);
#include <stdbool.h>
void can_native_set_log(bool enabled);
void can_native_tick(void);

void can_native_bench(bool enabled);
void can_native_clear_stats(void);
