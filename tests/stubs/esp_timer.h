#pragma once
#include <stdint.h>
static int64_t test_clock;
static inline int64_t esp_timer_get_time(void){return test_clock;}
