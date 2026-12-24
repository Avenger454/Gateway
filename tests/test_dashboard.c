#include <assert.h>
#include <stdio.h>
#include "dash_source.h"
#include "../main/can_native.c"
int main(void){
 uint8_t d[8]={1,0x23,0,0,0,0,0,0};
 telemetry_feed(2,1578,false,false,8,d,100);
 const uint8_t load[]={3,0xf5,2,0xbc,0,0,0,0};
 telemetry_feed(2,1538,false,false,8,load,100);
 dash_values_t values[DASH_KIND_COUNT]={
  dash_source_dynamics(telemetry_get(2),100),
  dash_source_distance(DASH_TRIP_A,true,198593050),
  dash_source_distance(DASH_ODOMETER,true,7293547008ull)
 };
 assert(values[0].speed==651&&values[0].pressure==-454&&values[0].flags==0x83);
 assert(values[1].distance==1234&&values[2].distance==45320);
 assert(dash_source_dynamics(telemetry_get(1),100).flags==0x80);
 assert(dash_source_dynamics(telemetry_get(2),500101).flags==0x80);
 assert(dash_source_distance(DASH_ODOMETER,true,UINT64_MAX).flags==0x80);
 assert(dash_source_distance(DASH_TRIP_A,false,123).flags==0x80);
 assert(can_native_init(250)==ESP_OK&&fake_mode==TWAI_MODE_LISTEN_ONLY);
 assert(can_native_dashboard_start()!=ESP_OK);
 assert(can_native_retime(500,0,0)==ESP_OK);
 can_native_dashboard_service(values,0);assert(fake_tx==0);
 can_native_bench(true);assert(can_native_dashboard_start()!=ESP_OK);can_native_bench(false);
 fake_fail_install=true;assert(can_native_dashboard_start()!=ESP_OK);
 assert(can_native_ready()&&fake_mode==TWAI_MODE_LISTEN_ONLY);
 test_clock=1000000;assert(can_native_dashboard_start()==ESP_OK&&fake_mode==TWAI_MODE_NO_ACK);
 assert(can_native_dashboard_mode()&&can_native_dashboard_active());
 can_native_dashboard_service(values,test_clock);assert(fake_tx==1&&fake_last.identifier==DASH_ID_DYNAMICS);
 assert(fake_last.data[0]==1&&fake_last.data[1]==0x83&&fake_last.data[2]==2&&fake_last.data[3]==0x8b);
 can_native_dashboard_service(values,test_clock+1);assert(fake_tx==1);
 fake_alert=TWAI_ALERT_TX_SUCCESS;can_native_dashboard_service(values,test_clock+2);assert(fake_tx==2&&fake_last.identifier==DASH_ID_TRIP_A);
 fake_alert=TWAI_ALERT_TX_SUCCESS;can_native_dashboard_service(values,test_clock+3);assert(fake_tx==3&&fake_last.identifier==DASH_ID_ODOMETER);
 fake_alert=TWAI_ALERT_TX_SUCCESS;can_native_dashboard_service(values,test_clock+4);assert(fake_tx==3);
 assert(can_native_retime(500,85,1)==ESP_ERR_INVALID_STATE);
 can_native_dashboard_service(values,test_clock+120000000);assert(fake_mode==TWAI_MODE_LISTEN_ONLY&&!can_native_dashboard_active());
 assert(can_native_dashboard_start()==ESP_OK);can_native_dashboard_service(values,test_clock);
 can_native_dashboard_service(values,test_clock+100000);assert(fake_mode==TWAI_MODE_LISTEN_ONLY&&!can_native_dashboard_active());
 assert(can_native_dashboard_start()==ESP_OK);fake_fail_tx=true;can_native_dashboard_service(values,test_clock);fake_fail_tx=false;
 assert(fake_mode==TWAI_MODE_LISTEN_ONLY&&!can_native_dashboard_mode());
 assert(can_native_dashboard_start()==ESP_OK);fake_alert=TWAI_ALERT_BUS_OFF;can_native_dashboard_service(values,test_clock);
 assert(fake_mode==TWAI_MODE_LISTEN_ONLY&&can_native_ready());
 assert(can_native_dashboard_start()==ESP_OK);assert(can_native_dashboard_stop()==ESP_OK);
 assert(fake_mode==TWAI_MODE_LISTEN_ONLY&&!can_native_dashboard_mode());
 puts("PASS CAN1 isolated bench session: source mapping, 500 kbps guard, stopped boot, scheduling, expiry, TX faults and listen-only restore (fake TWAI)");
 return 0;
}


// Logger disabled in this isolated CAN/dashboard regression test.
void logging_can_rx(unsigned bus,uint32_t id,bool ext,bool rtr,unsigned dlc,const uint8_t *data,uint64_t us){
 (void)bus;(void)id;(void)ext;(void)rtr;(void)dlc;(void)data;(void)us;
}
