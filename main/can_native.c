#include "can_native.h"
#include "telemetry.h"
#include "can_bench.h"
#include "can_config.h"
#include "driver/twai.h"
#include "esp_log.h"
#include "esp_timer.h"
#include <stdint.h>
#include <stdio.h>
static const char *TAG="native_can";
static bool ready,installed;
static unsigned current_rate,profile,sjw_override;
static twai_timing_config_t active_timing;
static bench_t bench;
static uint32_t base_missed,base_overrun,base_errors;
static uint64_t frames,extended,rtr;
static unsigned shown;
static uint64_t last_frames;
static int64_t last_tick;
static double fps,peak_fps;
static bool log_frames=true;
void can_native_set_log(bool enabled){log_frames=enabled;}
void can_native_tick(void){int64_t now=esp_timer_get_time();if(last_tick&&now>last_tick){fps=(frames-last_frames)*1000000.0/(now-last_tick);if(fps>peak_fps)peak_fps=fps;}last_tick=now;last_frames=frames;shown=0;}
esp_err_t can_native_init(unsigned rate){
 if(!CAN_TWAI_ENABLED)return ESP_ERR_NOT_SUPPORTED;
 twai_general_config_t g=TWAI_GENERAL_CONFIG_DEFAULT(CAN_TWAI_TX,CAN_TWAI_RX,TWAI_MODE_LISTEN_ONLY);
 g.tx_queue_len=0;g.rx_queue_len=128;
 twai_timing_config_t t;
 switch(rate){
 case 125:t=(twai_timing_config_t)TWAI_TIMING_CONFIG_125KBITS();break;
 case 250:t=(twai_timing_config_t)TWAI_TIMING_CONFIG_250KBITS();break;
 case 500:t=(twai_timing_config_t)TWAI_TIMING_CONFIG_500KBITS();break;
 case 1000:t=(twai_timing_config_t)TWAI_TIMING_CONFIG_1MBITS();break;
 default:return ESP_ERR_INVALID_ARG;
 }
 if(profile){
  // Keep SDK automatic prescaler and the preset total TQ.
  unsigned tq=1+t.tseg_1+t.tseg_2;
  unsigned target=profile==875?875:profile*10;
  unsigned sample=(tq*target+500)/1000;
  if(sample<2||sample>=tq||sample-1>16||tq-sample>8)return ESP_ERR_INVALID_ARG;
  t.tseg_1=sample-1;t.tseg_2=tq-sample;
 }
 if(rate==500&&profile==0&&sjw_override==0)t.sjw=4;
 if(t.sjw>t.tseg_2)t.sjw=t.tseg_2;
 if(sjw_override){if(sjw_override>t.tseg_2)return ESP_ERR_INVALID_ARG;t.sjw=sjw_override;}
 twai_filter_config_t f=TWAI_FILTER_CONFIG_ACCEPT_ALL();
 esp_err_t e=twai_driver_install(&g,&t,&f);
 if(e!=ESP_OK)return e;
 installed=true;
 e=twai_start();if(e!=ESP_OK){if(twai_driver_uninstall()==ESP_OK)installed=false;return e;}
 current_rate=rate;active_timing=t;base_missed=base_overrun=base_errors=0;
 last_tick=esp_timer_get_time();last_frames=frames;ready=true;ESP_LOGI(TAG,"TWAI listen-only %u kbps TX=%d RX=%d",rate,CAN_TWAI_TX,CAN_TWAI_RX);return ESP_OK;
}
void can_native_poll(void){
 if(!ready)return;
 twai_message_t m;
 for(unsigned i=0;i<128&&twai_receive(&m,0)==ESP_OK;i++){
  telemetry_feed(1,m.identifier,m.extd,m.rtr,m.data_length_code,m.data,esp_timer_get_time());
  frames++;if(m.extd)extended++;if(m.rtr)rtr++;
  if(bench.enabled)bench_feed(&bench,m.identifier,m.extd,m.rtr,m.data_length_code,m.data,esp_timer_get_time(),-1,NULL,NULL);
  if(log_frames&&shown<5){
   char data[25]={0};unsigned len=m.data_length_code>8?8:m.data_length_code;
   if(!m.rtr)for(unsigned j=0;j<len;j++)snprintf(data+3*j,sizeof(data)-3*j,"%02X ",m.data[j]);
   ESP_LOGI(TAG,"RX %s ID=%08lX DLC=%u %s%s",m.extd?"EXT":"STD",(unsigned long)m.identifier,(unsigned)m.data_length_code,m.rtr?"RTR ":"",data);shown++;
  }
 }
}
void can_native_report(void){
 if(!ready){ESP_LOGW(TAG,"CAN not initialized");return;}
 twai_status_info_t s;
 if(twai_get_status_info(&s)==ESP_OK)ESP_LOGI(TAG,"frames=%llu ext=%llu rtr=%llu fps=%.1f peak_fps=%.1f queued=%lu missed=%lu overrun=%lu bus_errors=%lu REC=%lu TEC=%lu state=%d",(unsigned long long)frames,(unsigned long long)extended,(unsigned long long)rtr,fps,peak_fps,(unsigned long)s.msgs_to_rx,(unsigned long)(s.rx_missed_count-base_missed),(unsigned long)(s.rx_overrun_count-base_overrun),(unsigned long)(s.bus_error_count-base_errors),(unsigned long)s.rx_error_counter,(unsigned long)s.tx_error_counter,(int)s.state);
 bench_report(&bench);puts("");
}

void can_native_bench(bool enabled){bench_reset(&bench,enabled);}
void can_native_dump(unsigned expected){bench_dump(&bench,1,expected);}
void can_native_clear_stats(void){twai_status_info_t s;if(ready&&twai_get_status_info(&s)==ESP_OK){base_missed=s.rx_missed_count;base_overrun=s.rx_overrun_count;base_errors=s.bus_error_count;}frames=extended=rtr=last_frames=0;fps=peak_fps=0;last_tick=esp_timer_get_time();shown=0;}

void can_native_timing_report(void){
 if(!ready){puts("ERR native CAN not running");return;}
 unsigned tq=1+active_timing.tseg_1+active_timing.tseg_2;
 printf("CAN1 timing rate=%u kbps profile=%u BRP=%u TSEG1=%u TSEG2=%u SJW=%u sample=%.2f%% triple=%d\n",current_rate,profile,(unsigned)active_timing.brp,(unsigned)active_timing.tseg_1,(unsigned)active_timing.tseg_2,(unsigned)active_timing.sjw,100.0*(1+active_timing.tseg_1)/tq,active_timing.triple_sampling);
}
esp_err_t can_native_retime(unsigned rate,unsigned next_profile,unsigned next_sjw){
 if(next_profile!=0&&next_profile!=75&&next_profile!=85&&next_profile!=875)return ESP_ERR_INVALID_ARG;
 if(next_sjw>4)return ESP_ERR_INVALID_ARG;
 unsigned old_profile=profile,old_sjw=sjw_override;
 if(ready){esp_err_t e=twai_stop();if(e!=ESP_OK)return e;ready=false;}
 if(installed){esp_err_t e=twai_driver_uninstall();if(e!=ESP_OK)return e;installed=false;}
 profile=next_profile;sjw_override=next_sjw;
 esp_err_t e=can_native_init(rate);
 if(e!=ESP_OK){profile=old_profile;sjw_override=old_sjw;if(!installed){esp_err_t restore=can_native_init(rate);printf("Timing rollback: %s\n",esp_err_to_name(restore));}}
 can_native_clear_stats();bench_reset(&bench,bench.enabled);
 return e;
}
bool can_native_ready(void){return ready;}
unsigned can_native_profile(void){return profile;}
unsigned can_native_sjw_override(void){return sjw_override;}
