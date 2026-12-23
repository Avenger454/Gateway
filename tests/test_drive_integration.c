/* Build against the matching Simulator header and real Gateway decoder. */
#include "telemetry.h"
#include "drive_profile.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static void cycle(drive_scenario_t scenario,uint64_t ms){
 drive_sample_t sample=drive_sample(scenario,ms);
 for(unsigned slot=0;slot<TUNE_DRIVE_SLOTS;slot++){
  uint8_t data[8];uint32_t id;
  if(drive_frame(scenario,slot,ms,&sample,&id,data))
   for(unsigned bus=1;bus<=3;bus++)telemetry_feed(bus,id,false,false,8,data,(int64_t)ms*1000);
 }
}
int main(void){
 cycle(DRIVE_CRUISE,0);
 for(unsigned bus=1;bus<=3;bus++){
  const telemetry_t *t=telemetry_get(bus);
  assert(t->rpm==2200&&fabs(t->vss1_mps*2.2369362921-65.1)<0.1);
  assert(t->afr1==14.7&&t->fuel_press1_kpa==300&&t->deadtime1_ms==0.9);
  for(unsigned g=0;g<TELEM_GROUP_COUNT;g++)assert(telemetry_fresh(t,g,0)==(g!=TELEM_RAW));
 }
 telemetry_clear();
 for(unsigned ms=0;ms<=4000;ms+=50)cycle(DRIVE_DROPOUT,ms);
 for(unsigned bus=1;bus<=3;bus++){
  const telemetry_t *t=telemetry_get(bus);
  assert(t->accepted[TELEM_G31]==60&&!telemetry_fresh(t,TELEM_G31,4000000));
  for(unsigned g=0;g<TELEM_GROUP_COUNT;g++)if(g!=TELEM_RAW&&g!=TELEM_G31)
   assert(t->accepted[g]==81&&telemetry_fresh(t,g,4000000));
  assert(t->malformed==0&&!t->accepted[TELEM_RAW]);
 }
 puts("cross-repository drive fixture integration passed on all three logical buses");
 return 0;
}
