#include "dash_source.h"
#include <math.h>
dash_values_t dash_source_dynamics(const telemetry_t *ms3,int64_t now){
 dash_values_t v={.kind=DASH_DYNAMICS,.flags=DASH_FLAG_BENCH};
 if(telemetry_fresh(ms3,TELEM_G42,now)){
  double speed=ms3->vss1_mps*2.2369362921;
  if(isfinite(speed)&&speed>=0&&speed<=999){v.speed=(uint16_t)lround(speed*10);v.flags|=DASH_VALID_FIRST;}
 }
 if(telemetry_fresh(ms3,TELEM_G2,now)){
  double p=(ms3->map_kpa-ms3->baro_kpa)*0.1450377377;
  if(isfinite(ms3->map_kpa)&&isfinite(ms3->baro_kpa)&&ms3->map_kpa>0&&ms3->baro_kpa>0&&p>=-20&&p<=100){
   v.pressure=(int32_t)lround(p*100);v.flags|=DASH_VALID_SECOND;
  }
 }
 return v;
}
dash_values_t dash_source_distance(dash_kind_t kind,bool valid,uint64_t mm){
 dash_values_t v={.kind=kind,.flags=DASH_FLAG_BENCH};
 /* Floor simulated totals to tenths mi; avoid multiplication overflow. */
 uint64_t tenths;
 tenths=mm/1609344u*10u+(mm%1609344u*10u)/1609344u;
 if(valid&&((kind==DASH_TRIP_A&&tenths<=99999u)||(kind==DASH_ODOMETER&&tenths<=9999990u))){
  v.distance=(uint32_t)tenths;v.flags|=DASH_VALID_FIRST;
 }
 return v;
}
