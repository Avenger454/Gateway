#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct {
 uint64_t accepted[4], malformed;
 int64_t updated_us[4];
 double rpm,pw1_ms,pw2_ms,baro_kpa,map_kpa,mat_f,clt_f,tps_pct,battery_v;
 /* Deprecated MS3 group3 AFR channels, diagnostic only. */
 double afr1_legacy,afr2_legacy;
 uint16_t tcu_adc11_raw,tcu_adc12_raw;
 uint8_t tcu_adc13_raw;
} telemetry_t;
void telemetry_feed(unsigned bus,uint32_t id,bool extended,bool remote,unsigned dlc,const uint8_t *data,int64_t timestamp_us);
const telemetry_t *telemetry_get(unsigned bus);
bool telemetry_fresh(const telemetry_t *t,unsigned group,int64_t now_us);
void telemetry_report(int64_t now_us);
