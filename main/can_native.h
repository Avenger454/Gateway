#pragma once
#include "esp_err.h"
esp_err_t can_native_init(unsigned rate);
void can_native_poll(void);
void can_native_report(void);
#include <stdbool.h>
void can_native_set_log(bool enabled);
void can_native_tick(void);

void can_native_bench(bool enabled);
void can_native_dump(unsigned expected);
void can_native_clear_stats(void);

void can_native_timing_report(void);
esp_err_t can_native_retime(unsigned rate,unsigned profile,unsigned sjw);
bool can_native_ready(void);
unsigned can_native_profile(void);
unsigned can_native_sjw_override(void);

/* Explicit isolated CAN1 bench TX session only; startup remains listen-only. */
#include "dash_can.h"
esp_err_t can_native_dashboard_start(void);
esp_err_t can_native_dashboard_stop(void);
bool can_native_dashboard_active(void);
bool can_native_dashboard_mode(void);
void can_native_dashboard_service(const dash_values_t values[DASH_KIND_COUNT],int64_t now);
void can_native_dashboard_report(void);
