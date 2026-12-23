#pragma once
#include <stdbool.h>
#include <stdint.h>
/* Preserve the original four indices; optional groups have independent freshness. */
typedef enum {
 TELEM_G0,TELEM_G2,TELEM_G3,TELEM_RAW,TELEM_G1,TELEM_G13,TELEM_G31,
 TELEM_G42,TELEM_G53,TELEM_G59,TELEM_GROUP_COUNT
} telemetry_group_t;
typedef struct {
 uint64_t accepted[TELEM_GROUP_COUNT], malformed;
 int64_t updated_us[TELEM_GROUP_COUNT];
 double rpm,pw1_ms,pw2_ms,baro_kpa,map_kpa,mat_f,clt_f,tps_pct,battery_v;
 /* Deprecated MS3 group3 AFR channels, diagnostic only. */
 double afr1_legacy,afr2_legacy;
 uint16_t tcu_adc11_raw,tcu_adc12_raw;
 uint8_t tcu_adc13_raw;
 uint16_t seconds;
 uint8_t squirt_raw,engine_raw;
 double advance_deg,afr_target1,afr_target2,generic1_scaled,afr1,vss1_mps;
 double fuel_press1_kpa,deadtime1_ms;
} telemetry_t;
void telemetry_feed(unsigned bus,uint32_t id,bool extended,bool remote,unsigned dlc,const uint8_t *data,int64_t timestamp_us);
const telemetry_t *telemetry_get(unsigned bus);
bool telemetry_fresh(const telemetry_t *t,unsigned group,int64_t now_us);
void telemetry_clear(void);
void telemetry_report(int64_t now_us);
