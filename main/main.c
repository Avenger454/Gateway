#include "vehicle.h"
#include "telemetry.h"
#include "dash_source.h"
#include "storage.h"
#include "adc.h"
#include "gps.h"
#include "trips.h"
#include "can_config.h"
#include "can_native.h"
#include "can_bench.h"
#include "can_mcp.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/uart.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "esp_app_desc.h"
#include "serial_cmd.h"
#include "settings.h"
#include "logging.h"
#include "motion.h"
#define TAG "gateway"
static bool diag=false,status_requested;
static unsigned poll_ms=1;
// Owned by can_rx. Resume automatically if the bench console disconnects.
static int64_t poll_resume_us;
static QueueHandle_t can_commands;
typedef struct {char text[96];} can_command_t;
static totals_t totals;
static trips_t trips;
static bool fram,trip_ok,settings_ok,can_ok;
static esp_err_t trip_load_error=ESP_ERR_INVALID_STATE;
static unsigned active_rate=500,saved_rate=500;
static unsigned mcp_active[2]={500,500},mcp_saved[2]={500,500};
static bool mcp_settings_ok,timing_settings_ok;
static unsigned saved_profile,saved_sjw;
static void config_report(void){
 puts("CAN role assignment: CAN1 DASH; CAN2 MS3; CAN3 TURBOLAMIK; dashboard TX requires isolated bench confirmation");
 can_native_dashboard_report();
 printf("CAN active=%u kbps running=%d saved=%u kbps FRAM config=%s reboot_required=%d\n",active_rate,can_ok,saved_rate,settings_ok?"OK":"unavailable",active_rate!=saved_rate);
 printf("CAN1 timing saved profile=%u sjw_override=%u FRAM=%s\n",saved_profile,saved_sjw,timing_settings_ok?"OK":"unavailable");
 for(unsigned i=0;i<2;i++)printf("CAN%u active=%u kbps saved=%u kbps FRAM config=%s reboot_required=%d\n",i+2,mcp_active[i],mcp_saved[i],mcp_settings_ok?"OK":"unavailable",mcp_active[i]!=mcp_saved[i]);
}
static void trip_report(void){
 if(!trip_ok){puts("ERR trips unavailable");return;}
 for(unsigned i=0;i<2;i++){totals_t t=trips_value(&trips,i,&totals);printf("SIM Trip %c miles=%.4f fuel_gal=%.4f engine_s=%.1f\n",'A'+i,t.distance_mm/1609344.0,t.fuel_ul/3785411.784,t.engine_ms/1000.0);}
}
static void reset_trip(unsigned i){
 if(!fram||!trip_ok){puts("ERR trip storage unavailable");return;}
 esp_err_t e=storage_save(&totals);
 if(e==ESP_OK)e=trips_reset(&trips,i,&totals);
 if(e==ESP_OK)printf("OK SIM Trip %c reset\n",'A'+i);
 else printf("ERR trip reset: %s\n",esp_err_to_name(e));
}
static void command_impl(const char *s){
 if(!strncmp(s,"can bench dump ",15)){
  unsigned expected=(s[15]>='1'&&s[15]<='3'&&s[16]==' ')?bench_expected(s+17):0;
  if(!expected)puts("ERR can bench dump <1..3> <1..65536>");
  else if(s[15]=='1')can_native_dump(expected);
  else can_mcp_dump(s[15]-'0',expected);
  return;
 }
 unsigned mcp_index=!strncmp(s,"can3 ",5)?1:0;
 if((!strncmp(s,"can2 ",5)||!strncmp(s,"can3 ",5))&&strncmp(s+5,"bitrate",7))can_mcp_channel(mcp_index);
 if(!strcmp(s,"can2 bitrate")||!strcmp(s,"can3 bitrate")){config_report();return;}
 if(!strncmp(s,"can2 bitrate ",13)||!strncmp(s,"can3 bitrate ",13)){
  const char *p=s+13;unsigned rate=!strcmp(p,"125")?125:!strcmp(p,"250")?250:!strcmp(p,"500")?500:!strcmp(p,"1000")?1000:0;
  if(!settings_rate_valid(rate)){puts("ERR supported rates: 125 250 500 1000");return;}
  if(!mcp_settings_ok){puts("ERR MCP configuration storage unavailable");return;}
  unsigned next[2]={mcp_saved[0],mcp_saved[1]};next[mcp_index]=rate;
  esp_err_t e=rate==mcp_saved[mcp_index]?ESP_OK:settings_save_mcp(next);
  if(e==ESP_OK){mcp_saved[mcp_index]=rate;printf("OK CAN%u bitrate saved; reset board to apply\n",mcp_index+2);config_report();}
  else printf("ERR configuration save: %s\n",esp_err_to_name(e));
  return;
 }
 char can_alias[96];
 if(!strncmp(s,"can3 ",5)){snprintf(can_alias,sizeof(can_alias),"can2 %s",s+5);s=can_alias;}
 if(!strcmp(s,"help"))puts("help | version | status | vehicle status | vehicle stats clear | can status | can timing | can timing default/75/85/875 | can timing save | can timing factory | can sjw 0/1/2/3/4 | can all | can poll 1/2/5/10/pause/status | can poll source rxstatus/canintf | can poll schedule fixed/adaptive | can log on/off | can2/can3 status (same commands) | can2 regs | can2 log on/off | can2 test | can2 reset | can2 raw | can2 pins | can2 gpio test | can2 spi hw/sw | can2 spi 100/250/500/1000 | can2 repeat | can2 patterns | can2 patterns reverse | can2 gap 0/10/25/50/100/1000/10000 | can bench on/off | can bench dump <channel> <expected> | can stats clear | can2 bench on/off | can2 stats clear | can2 buffer rx0/alternate | diag on/off | config | can/can2/can3 bitrate 125/250/500/1000 | dash bench start confirm | dash bench stop | dash status | trip status | trip reset a/b | trip recover confirm | log status | log start ram/test/usb confirm | log stop | log dump | imu status | imu start confirm | imu stop");
 else if(!strcmp(s,"version"))printf("Firmware %s\n",esp_app_get_description()->version);
 else if(!strcmp(s,"status"))status_requested=true;
 else if(!strcmp(s,"dash status"))can_native_dashboard_report();
 else if(!strcmp(s,"dash bench start confirm")){
  esp_err_t e=can_native_dashboard_start();can_ok=can_native_ready();
  printf("DASH BENCH start: %s (CAN1 only; 500 kbps, benchmark off, 120 s max; isolated bus required)\n",esp_err_to_name(e));
 }
 else if(!strcmp(s,"dash bench stop")){esp_err_t e=can_native_dashboard_stop();can_ok=can_native_ready();printf("DASH BENCH stop/listen-only: %s\n",esp_err_to_name(e));}
 else if(!strcmp(s,"vehicle status"))telemetry_report(esp_timer_get_time());
 else if(!strcmp(s,"vehicle stats clear")){telemetry_clear();puts("OK telemetry RAM cleared; accounting and CAN counters unchanged");}
 else if(!strcmp(s,"can2 spi 100"))can_mcp_speed(100);
 else if(!strcmp(s,"can2 spi 250"))can_mcp_speed(250);
 else if(!strcmp(s,"can2 spi 500"))can_mcp_speed(500);
 else if(!strcmp(s,"can2 spi 1000"))can_mcp_speed(1000);
 else if(!strcmp(s,"can2 spi hw"))can_mcp_select(false);
 else if(!strcmp(s,"can2 spi sw"))can_mcp_select(true);
 else if(!strcmp(s,"can2 repeat"))can_mcp_repeat();
 else if(!strcmp(s,"can2 patterns"))can_mcp_patterns(false);
 else if(!strcmp(s,"can2 patterns reverse"))can_mcp_patterns(true);
 else if(!strcmp(s,"can2 bench on"))can_mcp_bench(true);
 else if(!strcmp(s,"can2 bench off"))can_mcp_bench(false);
 else if(!strcmp(s,"can2 buffer rx0"))can_mcp_buffer_policy(false);
 else if(!strcmp(s,"can2 buffer alternate"))can_mcp_buffer_policy(true);
 else if(!strcmp(s,"can2 stats clear"))can_mcp_clear_stats();
 else if(!strcmp(s,"can2 gap 10"))can_mcp_delay(10);
 else if(!strcmp(s,"can2 gap 25"))can_mcp_delay(25);
 else if(!strcmp(s,"can2 gap 50"))can_mcp_delay(50);
 else if(!strcmp(s,"can2 gap 0"))can_mcp_delay(0);
 else if(!strcmp(s,"can2 gap 100"))can_mcp_delay(100);
 else if(!strcmp(s,"can2 gap 1000"))can_mcp_delay(1000);
 else if(!strcmp(s,"can2 gap 10000"))can_mcp_delay(10000);
 else if(!strcmp(s,"can2 test")||!strcmp(s,"can2 reset"))can_mcp_test();
 else if(!strcmp(s,"can2 raw"))can_mcp_raw();
 else if(!strcmp(s,"can2 pins"))can_mcp_pins();
 else if(!strcmp(s,"can2 gpio test"))can_mcp_gpio_test();
 else if(!strcmp(s,"can2 status"))can_mcp_report();
 else if(!strcmp(s,"can2 regs"))can_mcp_regs();
 else if(!strcmp(s,"can2 log on")){can_mcp_set_log(true);printf("OK CAN%u log on\n",mcp_index+2);}
 else if(!strcmp(s,"can2 log off")){can_mcp_set_log(false);printf("OK CAN%u log off\n",mcp_index+2);}
 else if(!strcmp(s,"can poll pause")){
  poll_resume_us=esp_timer_get_time()+120000000LL;
  puts("MCP polling paused for 120 s");
 }
 else if(!strcmp(s,"can poll source canintf"))can_mcp_set_poll_source(true);
 else if(!strcmp(s,"can poll source rxstatus"))can_mcp_set_poll_source(false);
 else if(!strncmp(s,"can poll source",15))puts("ERR can poll source rxstatus/canintf");
 else if(!strcmp(s,"can poll schedule adaptive"))can_mcp_set_schedule(true);
 else if(!strcmp(s,"can poll schedule fixed"))can_mcp_set_schedule(false);
 else if(!strncmp(s,"can poll schedule",17))puts("ERR can poll schedule fixed/adaptive");
 else if(!strcmp(s,"can poll status"))printf("Poll requested=%u ms tick=%u ms paused=%d poll_source=%s schedule=%s\n",poll_ms,(unsigned)portTICK_PERIOD_MS,poll_resume_us!=0,can_mcp_poll_source(),can_mcp_schedule());
 else if(!strncmp(s,"can poll ",9)){
  const char *p=s+9;unsigned n=!strcmp(p,"1")?1:!strcmp(p,"2")?2:!strcmp(p,"5")?5:!strcmp(p,"10")?10:0;
  if(!n)puts("ERR poll interval: 1/2/5/10 ms");
  else{poll_resume_us=0;poll_ms=n;printf("Poll requested=%u ms tick=%u ms\n",poll_ms,(unsigned)portTICK_PERIOD_MS);}
 }
 else if(!strcmp(s,"mcp report"))can_mcp_report_all();
 else if(!strcmp(s,"can timing"))can_native_timing_report();
 else if(!strcmp(s,"can timing save")){
  if(!timing_settings_ok||!can_native_ready()){puts("ERR timing storage or CAN unavailable");return;}
  unsigned p=can_native_profile(),j=can_native_sjw_override();esp_err_t e=settings_save_timing(p,j);
  if(e==ESP_OK){saved_profile=p;saved_sjw=j;}printf("Timing save: %s\n",esp_err_to_name(e));config_report();
 }
 else if(!strcmp(s,"can timing factory")){
  esp_err_t e=can_native_retime(active_rate,0,active_rate==500?2:0);can_ok=can_native_ready();printf("Factory timing (temporary): %s\n",esp_err_to_name(e));can_native_timing_report();
 }
 else if(!strncmp(s,"can timing ",11)||!strncmp(s,"can sjw ",8)){
  unsigned p=can_native_profile(),j=can_native_sjw_override();
  if(!strncmp(s,"can timing ",11)){const char *v=s+11;if(!strcmp(v,"default"))p=0;else if(!strcmp(v,"75"))p=75;else if(!strcmp(v,"85"))p=85;else if(!strcmp(v,"875"))p=875;else{puts("ERR timing default/75/85/875");return;}j=0;}
  else{const char *v=s+8;if(strlen(v)!=1||*v<'0'||*v>'4'){puts("ERR SJW 0..4");return;}j=*v-'0';}
  esp_err_t e=can_native_retime(active_rate,p,j);can_ok=can_native_ready();printf("Native timing change: %s; successful reinit clears native statistics and benchmark\n",esp_err_to_name(e));can_native_timing_report();
 }
 else if(!strcmp(s,"can status")){can_native_timing_report();can_native_report();}
 else if(!strcmp(s,"can log on")){can_native_set_log(true);puts("OK CAN log on");}
 else if(!strcmp(s,"can log off")){can_native_set_log(false);puts("OK CAN log off");}
 else if(!strcmp(s,"diag on")){diag=true;puts("OK diagnostics on");}
 else if(!strcmp(s,"diag off")){diag=false;puts("OK diagnostics off");}
 else if(!strcmp(s,"config")||!strcmp(s,"can bitrate"))config_report();
 else if(!strncmp(s,"can bitrate ",12)){
  const char *p=s+12;unsigned rate=!strcmp(p,"125")?125:!strcmp(p,"250")?250:!strcmp(p,"500")?500:!strcmp(p,"1000")?1000:0;
  if(!settings_rate_valid(rate)){puts("ERR supported rates: 125 250 500 1000");return;}
  if(!settings_ok){puts("ERR configuration storage unavailable");return;}
  esp_err_t e=rate==saved_rate?ESP_OK:settings_save(rate);
  if(e==ESP_OK){saved_rate=rate;puts("OK CAN bitrate saved; reset board to apply");config_report();}
  else printf("ERR configuration save: %s\n",esp_err_to_name(e));
 }
 else if(!strcmp(s,"trip status"))trip_report();
 else if(!strcmp(s,"trip recover confirm")){
  if(!fram||trip_ok||trip_load_error!=ESP_ERR_INVALID_CRC){puts("ERR recovery requires invalid trip CRC and available odometer");return;}
  esp_err_t e=storage_save(&totals);
  if(e==ESP_OK)e=trips_recover(&trips,&totals);
  if(e==ESP_OK){trip_ok=true;trip_load_error=ESP_OK;puts("OK both SIM trips recovered");}
  else printf("ERR recovery: %s; reboot and check status\n",esp_err_to_name(e));
 }
 else if(!strcmp(s,"trip reset a"))reset_trip(0);
 else if(!strcmp(s,"trip reset b"))reset_trip(1);
 else puts("ERR unknown command; type help");
}
static void enqueue_can(const char *s){
 can_command_t cmd={0};snprintf(cmd.text,sizeof(cmd.text),"%s",s);
 if(xQueueSend(can_commands,&cmd,0)!=pdTRUE)puts("ERR CAN command queue full");
}
static void command(const char *s){
 if(logging_command(s)||motion_command(s))return;
 if(can_native_dashboard_mode()&&(!strncmp(s,"can timing ",11)||!strncmp(s,"can sjw ",8)||!strncmp(s,"can bitrate ",12)||!strcmp(s,"can bench on"))){puts("ERR stop dashboard bench first");return;}
 if(!strncmp(s,"can bench dump ",15)&&(s[15]=='2'||s[15]=='3')){enqueue_can(s);return;}
 if(!strcmp(s,"can bench on")||!strcmp(s,"can bench off")){bool on=!strcmp(s,"can bench on");can_native_bench(on);enqueue_can(on?"can2 bench on":"can2 bench off");return;}
 if(!strcmp(s,"can stats clear")){can_native_clear_stats();enqueue_can("can2 stats clear");return;}
 if(!strcmp(s,"mcp report")){enqueue_can(s);return;}
 if(!strcmp(s,"can all")){can_native_timing_report();can_native_report();enqueue_can("mcp report");return;}
 if((!strncmp(s,"can2 ",5)||!strncmp(s,"can3 ",5))&&strncmp(s+5,"bitrate",7)){enqueue_can(s);return;}
 if(!strncmp(s,"can poll",8)){enqueue_can(s);return;}
 command_impl(s);
}
static void can_worker(void *arg){
 (void)arg;
 esp_err_t e=can_mcp_init();ESP_LOGI(TAG,"MCP2515 init: %s",esp_err_to_name(e));
 int64_t tick=esp_timer_get_time();
 for(;;){
  can_command_t cmd;
  if(xQueueReceive(can_commands,&cmd,0)==pdTRUE)command_impl(cmd.text);
  if(poll_resume_us && esp_timer_get_time()>=poll_resume_us)poll_resume_us=0;
  if(!poll_resume_us)can_mcp_poll();
  int64_t now=esp_timer_get_time();
  if(now-tick>=1000000){can_mcp_tick();tick=now;}
  TickType_t delay=(poll_ms+portTICK_PERIOD_MS-1)/portTICK_PERIOD_MS;
  vTaskDelay(delay?delay:1);
 }
}
void app_main(void){
 esp_err_t cs1_result=can_mcp_deselect_second();ESP_LOGI(TAG,"CS1 deselect: %s",esp_err_to_name(cs1_result));
 i2c_master_bus_handle_t bus;
 i2c_master_bus_config_t i2c={.i2c_port=I2C_NUM_0,.sda_io_num=8,.scl_io_num=9,.clk_source=I2C_CLK_SRC_DEFAULT,.glitch_ignore_cnt=7,.flags.enable_internal_pullup=true};
 ESP_ERROR_CHECK(i2c_new_master_bus(&i2c,&bus));

 esp_err_t e=i2c_master_probe(bus,0x50,100);
 if(e==ESP_OK)e=storage_init(bus);
 if(e==ESP_OK){e=storage_load(&totals);fram=e==ESP_OK||e==ESP_ERR_NOT_FOUND;}
 ESP_LOGI(TAG,"Bench FRAM load: %s",esp_err_to_name(e));
 if(fram){e=trips_init(bus);if(e==ESP_OK)e=trips_load(&trips,&totals);trip_load_error=e;trip_ok=e==ESP_OK;ESP_LOGI(TAG,"Bench trips load: %s",esp_err_to_name(e));}
 e=adc_init(bus);bool adc_ok=e==ESP_OK;ESP_LOGI(TAG,"ADS1115 init: %s",esp_err_to_name(e));
 uart_config_t uart={.baud_rate=9600,.data_bits=UART_DATA_8_BITS,.parity=UART_PARITY_DISABLE,.stop_bits=UART_STOP_BITS_1,.flow_ctrl=UART_HW_FLOWCTRL_DISABLE,.source_clk=UART_SCLK_DEFAULT};
 ESP_ERROR_CHECK(uart_param_config(UART_NUM_1,&uart));ESP_ERROR_CHECK(uart_set_pin(UART_NUM_1,17,18,UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE));ESP_ERROR_CHECK(uart_driver_install(UART_NUM_1,4096,0,0,NULL,0));
 e=settings_load(bus,&saved_rate);settings_ok=e==ESP_OK;active_rate=saved_rate;
 ESP_LOGI(TAG,"FRAM configuration: %s; CAN rate=%u",esp_err_to_name(e),active_rate);
 e=settings_load_timing(&saved_profile,&saved_sjw);timing_settings_ok=e==ESP_OK;
 ESP_LOGI(TAG,"Native timing storage: %s",esp_err_to_name(e));
 e=can_native_retime(active_rate,saved_profile,saved_sjw);
 if(e!=ESP_OK){ESP_LOGW(TAG,"Saved timing incompatible; using default");e=can_native_retime(active_rate,0,0);}
 can_ok=e==ESP_OK;ESP_LOGI(TAG,"Native CAN init: %s",esp_err_to_name(e));
 e=settings_load_mcp(bus,mcp_saved);mcp_settings_ok=e==ESP_OK;
 mcp_active[0]=mcp_saved[0];mcp_active[1]=mcp_saved[1];
 ESP_LOGI(TAG,"FRAM MCP configuration: %s; CAN2=%u CAN3=%u",esp_err_to_name(e),mcp_active[0],mcp_active[1]);
 e=can_mcp_set_rates(mcp_active[0],mcp_active[1]);
 ESP_ERROR_CHECK(e);
 ESP_ERROR_CHECK(can_mcp_queues_init());
 can_commands=xQueueCreate(8,sizeof(can_command_t));
 configASSERT(can_commands);
 BaseType_t worker=xTaskCreatePinnedToCore(can_worker,"can_rx",6144,NULL,10,NULL,1);
 ESP_ERROR_CHECK(worker==pdPASS?ESP_OK:ESP_ERR_NO_MEM);
 ESP_LOGW(TAG,"BENCH SIMULATION ONLY: all CAN interfaces listen-only; mileage simulated");
 const fuel_config_t cfg={60,43.5,6.2};
 const vehicle_t v={.rpm=2200,.pw_ms=3.5,.dead_ms=1,.rail_gauge_psi=43.5,.map_abs_psi=14.7,.baro_abs_psi=14.7,.mph=65,.valid=true};
 gps_t gps={0};double volts[4]={NAN,NAN,NAN,NAN};unsigned adc_errors=0,fram_errors=0,channel=0;
 can_native_set_log(false);
 serial_cmd_init();
 logging_init();
 int64_t last=esp_timer_get_time(),last_adc=last;
 while(1){
  serial_cmd_poll(command);
  can_native_poll();
  can_mcp_frame_t frame;
  for(unsigned i=0;i<2;i++)for(unsigned j=0;j<256&&can_mcp_receive(i,&frame);j++){telemetry_feed(i+2,frame.id,frame.extended,frame.remote,frame.dlc,frame.data,frame.timestamp_us);}
  uint8_t buf[256];int n;int64_t now=esp_timer_get_time();
  while((n=uart_read_bytes(UART_NUM_1,buf,sizeof(buf),0))>0){
   // Log each completed NMEA sentence separately even when UART reads batch several.
   unsigned start=0;
   for(unsigned k=0;k<(unsigned)n;k++)if(buf[k]=='\r'||buf[k]=='\n'||k+1==(unsigned)n){
    int64_t old_rmc=gps.rmc_us,old_gga=gps.gga_us;
    gps_feed(&gps,buf+start,k-start+1,esp_timer_get_time());start=k+1;
    if(gps.rmc_us!=old_rmc){
     logging_gps_speed(gps.rmc_valid,gps.mph,gps.rmc_us);
     if(gps.utc_valid)logging_utc(gps.utc_unix_us,gps.rmc_us);
    }
    if(gps.gga_us!=old_gga)logging_gps_fix(gps.gga_valid,gps.latitude,gps.longitude,gps.hdop,gps.satellites,gps.gga_us);
   }
  }
  if(adc_ok&&now-last_adc>=25000){last_adc=now;e=adc_read(channel,&volts[channel]);if(e!=ESP_OK){volts[channel]=NAN;adc_errors++;}logging_adc(channel,e==ESP_OK,volts[channel],esp_timer_get_time());channel=(channel+1)%4;}
  now=esp_timer_get_time();
  if(can_native_dashboard_active()){
   /* Publish only CAN2 MS3 observations. Distances are explicitly SIM and
    * read-only snapshots; never from real vehicle data or incoming CAN. */
   totals_t trip_a={0};
   if(trip_ok)trip_a=trips_value(&trips,0,&totals);
   dash_values_t values[DASH_KIND_COUNT]={
    dash_source_dynamics(telemetry_get(CAN_MS3_BUS),now),
    dash_source_distance(DASH_TRIP_A,trip_ok,trip_a.distance_mm),
    dash_source_distance(DASH_ODOMETER,fram,totals.distance_mm)
   };
   can_native_dashboard_service(values,now);can_ok=can_native_ready();
  }
  if(now-last>=1000000){
   double dt=(now-last)/1e6;last=now;double gph;
   if(fuel_gph(&v,&cfg,&gph)){accumulate(&totals,&v,gph,dt);if(diag||status_requested)ESP_LOGI(TAG,"SIM mph=%.1f mpg=%.2f miles=%.4f",v.mph,gph>0?v.mph/gph:0,totals.distance_mm/1609344.0);if(fram&&storage_save(&totals)!=ESP_OK)fram_errors++;}
   can_native_tick();
   if(diag||status_requested){
   ESP_LOGI(TAG,"Peripheral status: ADC=%d FRAM=%d trips=%d",adc_ok,fram,trip_ok);
   ESP_LOGI(TAG,"ADC V: A0=%.4f A1=%.4f A2=%.4f A3=%.4f errors=%u",volts[0],volts[1],volts[2],volts[3],adc_errors);
   ESP_LOGI(TAG,"GPS bytes=%llu good=%llu bad=%llu speed_valid=%d mph=%.2f fix=%d sats=%u HDOP=%.2f lat=%.6f lon=%.6f",(unsigned long long)gps.bytes,(unsigned long long)gps.good,(unsigned long long)gps.bad,gps_speed_valid(&gps,now),gps_speed_valid(&gps,now)?gps.mph:NAN,gps_position_valid(&gps,now),gps.satellites,gps.hdop,gps_position_valid(&gps,now)?gps.latitude:NAN,gps_position_valid(&gps,now)?gps.longitude:NAN);
   if(trip_ok){totals_t a=trips_value(&trips,0,&totals),b=trips_value(&trips,1,&totals);ESP_LOGI(TAG,"SIM trips A=%.4f B=%.4f miles",a.distance_mm/1609344.0,b.distance_mm/1609344.0);}
   ESP_LOGI(TAG,"FRAM write errors=%u",fram_errors);
   motion_report();
   can_native_report();
   enqueue_can("mcp report");
   config_report();
   status_requested=false;
   }
  }
  vTaskDelay(1);
 }
}

