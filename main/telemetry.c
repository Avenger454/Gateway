#include "telemetry.h"
#include "tune_can.h"
#include <stdio.h>
/* Only app_main accesses this state, including native polling and MCP draining. */
static telemetry_t channels[3];
const telemetry_t *telemetry_get(unsigned bus){return bus>=1&&bus<=3?&channels[bus-1]:NULL;}
bool telemetry_fresh(const telemetry_t *t,unsigned group,int64_t now){
 return t&&group<4&&t->accepted[group]&&now>=t->updated_us[group]&&now-t->updated_us[group]<=TUNE_FRESH_US;
}
void telemetry_feed(unsigned bus,uint32_t id,bool ext,bool rtr,unsigned dlc,const uint8_t *d,int64_t timestamp){
 if(bus<1||bus>3||ext||rtr)return;
 unsigned group;
 if(id==TUNE_MS3_BASE)group=0;
 else if(id==TUNE_MS3_BASE+2)group=1;
 else if(id==TUNE_MS3_BASE+3)group=2;
 else if(id==TUNE_TCU_RAW_ID)group=3;
 else return;
 telemetry_t *t=&channels[bus-1];
 if(dlc!=8||!d||timestamp<0){t->malformed++;return;}
 /* Reject out-of-order queued frames rather than moving freshness backwards. */
 if(t->accepted[group]&&timestamp<t->updated_us[group]){t->malformed++;return;}
 switch(group){
 case 0:t->pw1_ms=tune_u16(d+2)/1000.0;t->pw2_ms=tune_u16(d+4)/1000.0;t->rpm=tune_u16(d+6);break;
 case 1:t->baro_kpa=tune_i16(d)/10.0;t->map_kpa=tune_i16(d+2)/10.0;t->mat_f=tune_i16(d+4)/10.0;t->clt_f=tune_i16(d+6)/10.0;break;
 case 2:t->tps_pct=tune_i16(d)/10.0;t->battery_v=tune_i16(d+2)/10.0;t->afr1_legacy=tune_i16(d+4)/10.0;t->afr2_legacy=tune_i16(d+6)/10.0;break;
 case 3:t->tcu_adc11_raw=tune_u16(d);t->tcu_adc12_raw=tune_u16(d+2);t->tcu_adc13_raw=d[4];break;
 }
 t->updated_us[group]=timestamp;t->accepted[group]++;
}
void telemetry_report(int64_t now){
 for(unsigned bus=1;bus<=3;bus++){
 const telemetry_t *t=telemetry_get(bus);
 printf("CAN%u telemetry observation only fresh[g0,g2,g3,raw1600]=%d,%d,%d,%d frames=%llu,%llu,%llu,%llu malformed=%llu\n",bus,
 telemetry_fresh(t,0,now),telemetry_fresh(t,1,now),telemetry_fresh(t,2,now),telemetry_fresh(t,3,now),
 (unsigned long long)t->accepted[0],(unsigned long long)t->accepted[1],(unsigned long long)t->accepted[2],(unsigned long long)t->accepted[3],(unsigned long long)t->malformed);
 if(telemetry_fresh(t,0,now))printf(" MS3 rpm=%.0f pw1_ms=%.3f pw2_ms=%.3f\n",t->rpm,t->pw1_ms,t->pw2_ms);
 if(telemetry_fresh(t,1,now))printf(" MS3 baro_kPa=%.1f map_kPa=%.1f MAT_F=%.1f CLT_F=%.1f\n",t->baro_kpa,t->map_kpa,t->mat_f,t->clt_f);
 if(telemetry_fresh(t,2,now))printf(" MS3 TPS_pct=%.1f batt_V=%.1f AFR1_legacy=%.1f AFR2_legacy=%.1f (deprecated AFR fields)\n",t->tps_pct,t->battery_v,t->afr1_legacy,t->afr2_legacy);
 if(telemetry_fresh(t,3,now))printf(" TCU UNCALIBRATED ADC11=%u ADC12=%u ADC13=%u; not degrees/gear/torque percent\n",(unsigned)t->tcu_adc11_raw,(unsigned)t->tcu_adc12_raw,(unsigned)t->tcu_adc13_raw);
 }
}
