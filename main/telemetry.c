#include "telemetry.h"
#include "tune_can.h"
#include <stdio.h>
/* Only app_main accesses this state, including native polling and MCP draining. */
static telemetry_t channels[3];
const telemetry_t *telemetry_get(unsigned bus){return bus>=1&&bus<=3?&channels[bus-1]:NULL;}
bool telemetry_fresh(const telemetry_t *t,unsigned group,int64_t now){
 return t&&group<TELEM_GROUP_COUNT&&t->accepted[group]&&now>=t->updated_us[group]&&now-t->updated_us[group]<=TUNE_FRESH_US;
}
void telemetry_clear(void){memset(channels,0,sizeof(channels));}
void telemetry_feed(unsigned bus,uint32_t id,bool ext,bool rtr,unsigned dlc,const uint8_t *d,int64_t timestamp){
 if(bus<1||bus>3||ext||rtr)return;
 unsigned group;
 switch(id){
 case TUNE_MS3_ID(0):group=TELEM_G0;break;
 case TUNE_MS3_ID(2):group=TELEM_G2;break;
 case TUNE_MS3_ID(3):group=TELEM_G3;break;
 case TUNE_TCU_RAW_ID:group=TELEM_RAW;break;
 case TUNE_MS3_ID(1):group=TELEM_G1;break;
 case TUNE_MS3_ID(13):group=TELEM_G13;break;
 case TUNE_MS3_ID(31):group=TELEM_G31;break;
 case TUNE_MS3_ID(42):group=TELEM_G42;break;
 case TUNE_MS3_ID(53):group=TELEM_G53;break;
 case TUNE_MS3_ID(59):group=TELEM_G59;break;
 default:return;
 }
 telemetry_t *t=&channels[bus-1];
 if(dlc!=8||!d||timestamp<0){t->malformed++;return;}
 /* Reject out-of-order queued frames rather than moving freshness backwards. */
 if(t->accepted[group]&&timestamp<t->updated_us[group]){t->malformed++;return;}
 switch(group){
 case TELEM_G0:t->seconds=tune_u16(d);t->pw1_ms=tune_u16(d+2)/1000.0;t->pw2_ms=tune_u16(d+4)/1000.0;t->rpm=tune_u16(d+6);break;
 case TELEM_G2:t->baro_kpa=tune_i16(d)/10.0;t->map_kpa=tune_i16(d+2)/10.0;t->mat_f=tune_i16(d+4)/10.0;t->clt_f=tune_i16(d+6)/10.0;break;
 case TELEM_G3:t->tps_pct=tune_i16(d)/10.0;t->battery_v=tune_i16(d+2)/10.0;t->afr1_legacy=tune_i16(d+4)/10.0;t->afr2_legacy=tune_i16(d+6)/10.0;break;
 case TELEM_RAW:t->tcu_adc11_raw=tune_u16(d);t->tcu_adc12_raw=tune_u16(d+2);t->tcu_adc13_raw=d[4];break;
 case TELEM_G1:t->advance_deg=tune_i16(d)/10.0;t->squirt_raw=d[2];t->engine_raw=d[3];t->afr_target1=d[4]/10.0;t->afr_target2=d[5]/10.0;break;
 case TELEM_G13:t->generic1_scaled=tune_i16(d)/10.0;break;
 case TELEM_G31:t->afr1=d[0]/10.0;break;
 case TELEM_G42:t->vss1_mps=tune_u16(d)/10.0;break;
 case TELEM_G53:t->fuel_press1_kpa=tune_i16(d)/10.0;break;
 case TELEM_G59:t->deadtime1_ms=tune_i16(d+6)/1000.0;break;
 }
 t->updated_us[group]=timestamp;t->accepted[group]++;
}
void telemetry_report(int64_t now){
 for(unsigned bus=1;bus<=3;bus++){
 const telemetry_t *t=telemetry_get(bus);
 printf("CAN%u telemetry observation only fresh[g0,g2,g3,raw1600]=%d,%d,%d,%d frames=%llu,%llu,%llu,%llu malformed=%llu\n",bus,
 telemetry_fresh(t,0,now),telemetry_fresh(t,1,now),telemetry_fresh(t,2,now),telemetry_fresh(t,3,now),
 (unsigned long long)t->accepted[0],(unsigned long long)t->accepted[1],(unsigned long long)t->accepted[2],(unsigned long long)t->accepted[3],(unsigned long long)t->malformed);
 if(telemetry_fresh(t,0,now))printf(" MS3 rpm=%.0f pw1_ms=%.3f pw2_ms=%.3f seconds=%u\n",t->rpm,t->pw1_ms,t->pw2_ms,(unsigned)t->seconds);
 if(telemetry_fresh(t,1,now))printf(" MS3 baro_kPa=%.1f map_kPa=%.1f MAT_F=%.1f CLT_F=%.1f\n",t->baro_kpa,t->map_kpa,t->mat_f,t->clt_f);
 if(telemetry_fresh(t,2,now))printf(" MS3 TPS_pct=%.1f batt_V=%.1f AFR1_legacy=%.1f AFR2_legacy=%.1f (deprecated AFR fields)\n",t->tps_pct,t->battery_v,t->afr1_legacy,t->afr2_legacy);
 if(telemetry_fresh(t,3,now))printf(" TCU UNCALIBRATED ADC11=%u ADC12=%u ADC13=%u; not degrees/gear/torque percent\n",(unsigned)t->tcu_adc11_raw,(unsigned)t->tcu_adc12_raw,(unsigned)t->tcu_adc13_raw);
 static const unsigned optional[]={TELEM_G1,TELEM_G13,TELEM_G31,TELEM_G42,TELEM_G53,TELEM_G59};
 static const unsigned ng[]={1,13,31,42,53,59};
 printf(" optional");
 for(unsigned i=0;i<sizeof(optional)/sizeof(optional[0]);i++){
  unsigned g=optional[i];
  printf(" g%u=%s/%llu",ng[i],!t->accepted[g]?"absent":telemetry_fresh(t,g,now)?"fresh":"stale",(unsigned long long)t->accepted[g]);
 }
 puts(" (frame freshness only; calibration not verified)");
 if(telemetry_fresh(t,TELEM_G1,now))printf(" MS3 advance_deg=%.1f squirt_raw=0x%02X engine_raw=0x%02X AFR_target1=%.1f AFR_target2=%.1f\n",t->advance_deg,(unsigned)t->squirt_raw,(unsigned)t->engine_raw,t->afr_target1,t->afr_target2);
 if(telemetry_fresh(t,TELEM_G13,now))printf(" MS3 generic1_scaled=%.1f (units unverified)\n",t->generic1_scaled);
 if(telemetry_fresh(t,TELEM_G31,now)){
  if(t->afr1>0)printf(" MS3 AFR1=%.1f (sensor validity unverified)\n",t->afr1);
  else puts(" MS3 AFR1=0.0 (unavailable; not a measured ratio)");
 }
 if(telemetry_fresh(t,TELEM_G42,now))printf(" MS3 VSS1_mps=%.1f VSS1_mph=%.1f (calibration unverified)\n",t->vss1_mps,t->vss1_mps*2.2369362921);
 if(telemetry_fresh(t,TELEM_G53,now))printf(" MS3 fuel_press1_kPa=%.1f (pressure reference unverified)\n",t->fuel_press1_kpa);
 if(telemetry_fresh(t,TELEM_G59,now))printf(" MS3 deadtime1_ms=%.3f\n",t->deadtime1_ms);
 }
}
