#include "can_mcp.h"
#include "logging.h"
#include "can_bench.h"
#include "can_config.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "esp_log.h"
#include <stdint.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#define TAG "can2"
static spi_device_handle_t dev;
static bool raw, soft, transport_ok;
typedef struct {
 unsigned rx_status_ff,dlc_gt8,overflow_unconfirmed;
} suspect_reads_t;
typedef struct {
 unsigned irq_checks,irq_rejected,flag_errors,zero_checks,zero_pending;
 unsigned zero_rejected,zero_recovered;
} rx_validation_t;
typedef struct {
 bool ready,logging;
 unsigned hw_pass,hw_fail,sw_pass,sw_fail,errors,frames,extended,remote,overruns,logged;
 int64_t log_epoch,last_tick;
 unsigned last_frames;
 suspect_reads_t suspect;
 rx_validation_t validation;
 double fps,peak_fps;
} channel_t;
static channel_t channels[2];
static uint64_t service_sum[2],service_count[2];
static int64_t service_last[2],service_max[2];
static unsigned overflow0[2],overflow1[2];
static unsigned first_channel;
static bool adaptive_poll=true;
static unsigned active_passes,extra_passes,productive_passes;
static int64_t last_register_poll[2];
static unsigned irq_mismatch[2];
#define FALLBACK_POLL_US 1000
#define OVERFLOW_POLL_US 10000
static int64_t last_overflow_poll[2];
static unsigned status_reads[2],paired_reads[2];
static bool poll_canintf;
static unsigned canintf_reads[2],canintf_ff[2];
static unsigned active;
static QueueHandle_t rx_queue[2];
static unsigned queue_drops[2],queue_peak[2];
static bench_t bench[2];
static esp_err_t start_reports(void);
esp_err_t can_mcp_queues_init(void){
 for(unsigned i=0;i<2;i++){rx_queue[i]=xQueueCreate(256,sizeof(can_mcp_frame_t));if(!rx_queue[i]){for(unsigned j=0;j<i;j++){vQueueDelete(rx_queue[j]);rx_queue[j]=NULL;}return ESP_ERR_NO_MEM;}}
 esp_err_t e=start_reports();
 if(e!=ESP_OK){
  for(unsigned i=0;i<2;i++){vQueueDelete(rx_queue[i]);rx_queue[i]=NULL;}
 }
 return e;
}
bool can_mcp_receive(unsigned channel,can_mcp_frame_t *frame){return channel<2&&rx_queue[channel]&&frame&&xQueueReceive(rx_queue[channel],frame,0)==pdTRUE;}

static unsigned rates[2]={500,500};
static bool rate_valid(unsigned r){return r==125||r==250||r==500||r==1000;}
esp_err_t can_mcp_set_rates(unsigned rate2,unsigned rate3){if(!rate_valid(rate2)||!rate_valid(rate3))return ESP_ERR_INVALID_ARG;rates[0]=rate2;rates[1]=rate3;return ESP_OK;}
#define C (channels[active])
#define CS (active?CAN_SPI_CS1:CAN_SPI_CS)
#define IRQ (active?CAN_SPI_INT1:CAN_SPI_INT)
void can_mcp_channel(unsigned channel){if(channel<2)active=channel;}
static unsigned gap_us=0;
static bool prefer_rx1[2];
static bool alternate_buffers=false;
static unsigned rx_count[2][2];
static unsigned spi_khz=250;

static int test_step=-1;
static int64_t test_due;
static const int test_pins[]={CAN_SPI_CS,CAN_SPI_SCK,CAN_SPI_MOSI};

static esp_err_t transfer(const uint8_t *tx,uint8_t *rx,unsigned n){
 spi_transaction_t t={.length=n*8,.tx_buffer=tx,.rx_buffer=rx};
 if(!transport_ok)return ESP_ERR_INVALID_STATE;
 gpio_set_level(CAN_SPI_CS,1);gpio_set_level(CAN_SPI_CS1,1);
 esp_rom_delay_us(gap_us);
 gpio_set_level(CS,0);esp_rom_delay_us(5);
 esp_err_t e=ESP_OK;
 if(soft){
  for(unsigned i=0;i<n;i++){
   uint8_t v=0;
   for(int bit=7;bit>=0;bit--){
    gpio_set_level(CAN_SPI_MOSI,(tx[i]>>bit)&1);
    esp_rom_delay_us(50);
    gpio_set_level(CAN_SPI_SCK,1);
    esp_rom_delay_us(25);
    v=(uint8_t)((v<<1)|gpio_get_level(CAN_SPI_MISO));
    esp_rom_delay_us(25);
    gpio_set_level(CAN_SPI_SCK,0);
   }
   if(rx)rx[i]=v;
  }
 }else e=spi_device_polling_transmit(dev,&t);
 esp_rom_delay_us(5);gpio_set_level(CS,1);
 if(raw){printf("SPI TX:");for(unsigned i=0;i<n;i++)printf(" %02X",tx[i]);if(rx){printf(" RX:");for(unsigned i=0;i<n;i++)printf(" %02X",rx[i]);}printf(" %s\n",esp_err_to_name(e));}
 if(e!=ESP_OK)C.errors++;
 return e;
}
static esp_err_t read_regs(uint8_t a,uint8_t *out,unsigned n){
 uint8_t tx[16]={3,a},rx[16]={0};
 if(n>14)return ESP_ERR_INVALID_ARG;
 esp_err_t e=transfer(tx,rx,n+2);
 if(e==ESP_OK)memcpy(out,rx+2,n);
 return e;
}
static esp_err_t read_rx(unsigned b,uint8_t *r){
 uint8_t tx[14]={b?0x94:0x90},rx[14]={0};
 esp_err_t e=transfer(tx,rx,sizeof(tx));
 if(e==ESP_OK){r[0]=0;memcpy(r+1,rx+1,13);}
 return e;
}
static esp_err_t wr(uint8_t a,uint8_t v){uint8_t tx[]={2,a,v};return transfer(tx,NULL,3);}
static esp_err_t modify(uint8_t a,uint8_t mask,uint8_t v){uint8_t tx[]={5,a,mask,v};return transfer(tx,NULL,4);}
#define TRY(x) do{esp_err_t e=(x);if(e!=ESP_OK)return e;}while(0)
static esp_err_t verify_register(uint8_t address,uint8_t mask,uint8_t expected){
 uint8_t value;
 TRY(read_regs(address,&value,1));
 // An all-high SPI response also matches the RX mode bits.
 if(value==0xff || (value&mask)!=expected){
  printf("CAN%u init register %02X read %02X mask %02X expected %02X\n",
         active+2,address,value,mask,expected);
  return ESP_ERR_INVALID_RESPONSE;
 }
 return ESP_OK;
}
static esp_err_t configure(void){
 if(!transport_ok)return ESP_ERR_INVALID_STATE;
 uint8_t reset=0xc0,v;
 TRY(transfer(&reset,NULL,1));
 vTaskDelay(pdMS_TO_TICKS(20)+1);
 TRY(read_regs(0x0e,&v,1));
 printf("Reset CANSTAT=0x%02X\n",v);
 if((v&0xe0)!=0x80)return ESP_ERR_INVALID_RESPONSE;
 TRY(wr(0x2a,0x55));TRY(read_regs(0x2a,&v,1));printf("CNF1 write 55 read %02X\n",v);if(v!=0x55)return ESP_ERR_INVALID_RESPONSE;
 TRY(wr(0x2a,0xaa));TRY(read_regs(0x2a,&v,1));printf("CNF1 write AA read %02X\n",v);if(v!=0xaa)return ESP_ERR_INVALID_RESPONSE;
 // Assumed 16 MHz: 16 TQ at 125/250/500; 8 TQ at 1000.
 uint8_t cnf1=rates[active]==125?3:rates[active]==250?1:0;
 uint8_t cnf2=rates[active]==1000?0x91:0xac;
 uint8_t cnf3=rates[active]==1000?0x01:0x03;
 TRY(wr(0x2a,cnf1));TRY(wr(0x29,cnf2));TRY(wr(0x28,cnf3));
 uint8_t timing[3];TRY(read_regs(0x28,timing,3));
 if(timing[0]!=cnf3||timing[1]!=cnf2||timing[2]!=cnf1)return ESP_ERR_INVALID_RESPONSE;
 // Accept standard and extended frames; rollover RXB0 to RXB1.
 TRY(wr(0x60,0x64));TRY(wr(0x70,0x60));
 TRY(wr(0x2c,0));TRY(wr(0x2b,3));
 TRY(modify(0x0f,0xe0,0x60));
 for(unsigned i=0;i<20;i++){
  TRY(read_regs(0x0e,&v,1));
  if((v&0xe0)==0x60){
   // Check only configured RX mode and rollover bits. Filter hits,
   // RTR status and the read-only rollover mirror may change.
   TRY(verify_register(0x60,0x64,0x64));
   TRY(verify_register(0x70,0x60,0x60));
   TRY(verify_register(0x2b,0xff,0x03));
   return ESP_OK;
  }
  vTaskDelay(1);
 }
 return ESP_ERR_TIMEOUT;
}
esp_err_t can_mcp_deselect_second(void){
 TRY(gpio_reset_pin(CAN_SPI_CS1));
 TRY(gpio_set_level(CAN_SPI_CS1,1));
 TRY(gpio_set_direction(CAN_SPI_CS1,GPIO_MODE_INPUT_OUTPUT));
 return ESP_OK;
}
static esp_err_t setup_transport(void){
 TRY(can_mcp_deselect_second());
 transport_ok=false;
 TRY(gpio_reset_pin(CAN_SPI_CS));TRY(gpio_set_level(CAN_SPI_CS,1));TRY(gpio_set_direction(CAN_SPI_CS,GPIO_MODE_INPUT_OUTPUT));
 if(soft){
  TRY(gpio_reset_pin(CAN_SPI_SCK));TRY(gpio_reset_pin(CAN_SPI_MOSI));TRY(gpio_reset_pin(CAN_SPI_MISO));
  TRY(gpio_set_direction(CAN_SPI_SCK,GPIO_MODE_OUTPUT));TRY(gpio_set_direction(CAN_SPI_MOSI,GPIO_MODE_OUTPUT));
  TRY(gpio_set_direction(CAN_SPI_MISO,GPIO_MODE_INPUT));TRY(gpio_set_pull_mode(CAN_SPI_MISO,GPIO_FLOATING));
  TRY(gpio_set_level(CAN_SPI_SCK,0));TRY(gpio_set_level(CAN_SPI_MOSI,0));
 }else{
 spi_bus_config_t bus={.mosi_io_num=CAN_SPI_MOSI,.miso_io_num=CAN_SPI_MISO,.sclk_io_num=CAN_SPI_SCK,.quadwp_io_num=-1,.quadhd_io_num=-1,.max_transfer_sz=32};
 TRY(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_DISABLED));
 spi_device_interface_config_t cfg={.clock_speed_hz=spi_khz*1000,.mode=0,.spics_io_num=-1,.queue_size=1};
 esp_err_t add=spi_bus_add_device(SPI2_HOST,&cfg,&dev);if(add!=ESP_OK){spi_bus_free(SPI2_HOST);return add;}
 }
 gpio_config_t irq={.pin_bit_mask=(1ULL<<CAN_SPI_INT)|(1ULL<<CAN_SPI_INT1),.mode=GPIO_MODE_INPUT,.pull_up_en=GPIO_PULLUP_ENABLE};
 TRY(gpio_config(&irq));
 transport_ok=true;return ESP_OK;
}
static esp_err_t attempt(void){
 C.ready=false;esp_err_t e=configure();C.ready=e==ESP_OK;
 if(!C.last_tick){C.last_tick=esp_timer_get_time();C.last_frames=C.frames;}
 if(soft){if(C.ready)C.sw_pass++;else C.sw_fail++;}else{if(C.ready)C.hw_pass++;else C.hw_fail++;}
 return e;
}
static esp_err_t initialize_channel(void){
 esp_err_t result;
 for(unsigned trial=1;trial<=3;trial++){
  result=attempt();
  if(result==ESP_OK)return ESP_OK;
  printf("CAN%u init attempt %u/3 failed: %s\n",active+2,trial,esp_err_to_name(result));
 }
 return result;
}
esp_err_t can_mcp_init(void){
 channels[0].ready=false;channels[1].ready=false;
 TRY(setup_transport());
 unsigned previous=active;active=0;esp_err_t e=initialize_channel();printf("CAN2 init: %s\n",esp_err_to_name(e));
 active=1;esp_err_t e1=initialize_channel();printf("CAN3 init: %s\n",esp_err_to_name(e1));active=previous;
 return e!=ESP_OK?e:e1;
}
static esp_err_t release_transport(void){
 channels[0].ready=false;channels[1].ready=false;transport_ok=false;
 gpio_set_level(CAN_SPI_CS,1);gpio_set_level(CAN_SPI_CS1,1);
 if(dev){TRY(spi_bus_remove_device(dev));dev=NULL;TRY(spi_bus_free(SPI2_HOST));}
 return ESP_OK;
}
void can_mcp_select(bool software){
 if(test_step>=0){puts("GPIO test active");return;}
 esp_err_t e=release_transport();if(e!=ESP_OK){printf("SPI release: %s\n",esp_err_to_name(e));return;}
 soft=software;e=can_mcp_init();printf("CAN2 %s init: %s\n",soft?"software":"hardware",esp_err_to_name(e));
}
void can_mcp_speed(unsigned khz){
 if(khz!=100&&khz!=250&&khz!=500&&khz!=1000){puts("ERR SPI kHz: 100/250/500/1000");return;}
 if(test_step>=0||soft){puts("ERR hardware SPI required; stop GPIO test");return;}
 esp_err_t e=release_transport();
 if(e!=ESP_OK){printf("SPI release: %s\n",esp_err_to_name(e));return;}
 spi_khz=khz;
 e=can_mcp_init();
 printf("Shared SPI %u kHz init: %s\n",spi_khz,esp_err_to_name(e));
}
void can_mcp_repeat(void){
 if(!transport_ok||test_step>=0){puts("CAN2 SPI unavailable");return;}
 for(unsigned i=0;i<10;i++){esp_err_t e=attempt();printf("Trial %u: %s\n",i+1,esp_err_to_name(e));vTaskDelay(1);}
 can_mcp_report();
}
void can_mcp_set_log(bool enabled){C.logging=enabled;}
// Read interrupt flags without consuming a receive buffer.
static bool rx_flags(uint8_t *flags){
 if(read_regs(0x2c,flags,1)!=ESP_OK||*flags==0xff){
  C.validation.flag_errors++;
  return false;
 }
 return true;
}
static void check_overflow(int64_t now){
 uint8_t first,confirm=0;
 if(read_regs(0x2d,&first,1)!=ESP_OK||!(first&0xc0))return;
 bool confirmed=read_regs(0x2d,&confirm,1)==ESP_OK;
 uint8_t mask=confirmed&&confirm!=0xff?(first&confirm&0xc0):0;
 bool cleared=false;
 if(!mask)C.suspect.overflow_unconfirmed++;
 else if(modify(0x2d,mask,0)==ESP_OK){
  cleared=true;
  C.overruns++;
  if(mask&0x40)overflow0[active]++;
  if(mask&0x80)overflow1[active]++;
 }
 bench_t *v=&bench[active];
 if(!v->enabled)return;
 if(v->overflow_samples>=BENCH_OVERFLOW_SAMPLES){v->overflow_omitted++;return;}
 bench_overflow_t *o=&v->overflow[v->overflow_samples++];
 o->us=now;o->gap_us=v->read_gap_us;o->expected=v->high;
 o->first=first;o->confirm=confirm;o->confirm_ok=confirmed;o->mask=mask;o->clear_ok=cleared;
 if(cleared)o->after_ok=read_regs(0x2d,&o->after,1)==ESP_OK;
}
static void poll_channel(void){
 if(test_step>=0){
  if(esp_timer_get_time()<test_due)return;
  if(test_step>0)gpio_set_level(test_pins[(test_step-1)/2],(test_step-1)/2==0?1:0);
  if(test_step==6){test_step=-1;esp_err_t e=can_mcp_init();printf("GPIO test complete; SPI restore: %s\n",esp_err_to_name(e));return;}
  int pin=test_pins[test_step/2],level=test_step%2;
  gpio_set_level(pin,level);printf("GPIO%d = %d for 5 seconds\n",pin,level);test_step++;test_due=esp_timer_get_time()+5000000;return;
 }
 if(!C.ready||soft)return;
 int64_t service_now=esp_timer_get_time();
 if(service_last[active]){int64_t dt=service_now-service_last[active];service_sum[active]+=dt;service_count[active]++;if(dt>service_max[active])service_max[active]=dt;}
 service_last[active]=service_now;
 if(bench[active].enabled)bench_visit(&bench[active],service_now);
 bool irq_high=gpio_get_level(IRQ)!=0;
 if(irq_high&&last_register_poll[active]&&service_now-last_register_poll[active]<FALLBACK_POLL_US)return;
 last_register_poll[active]=service_now;
 uint8_t f=0;
 uint8_t retry_mask=0;
 bench_rx_t trace={0};
 bool capture=bench[active].enabled;
 const unsigned budget=adaptive_poll?2:8;
 for(unsigned i=0;i<budget;i++){
  if(!f){
   uint8_t status;
   if(capture)trace.int_before_status=gpio_get_level(IRQ)!=0;
   if(poll_canintf){
    if(read_regs(0x2c,&status,1)!=ESP_OK)return;
    canintf_reads[active]++;
   }else{
    uint8_t tx[2]={0xb0,0},rx[2]={0};
    if(transfer(tx,rx,2)!=ESP_OK)return;
    status=rx[1];
   }
   status_reads[active]++;
   if(capture)bench_next_status(&bench[active],status);
   if(status==0xff){
    if(poll_canintf)canintf_ff[active]++;
    else C.suspect.rx_status_ff++;
    break;
   }
   // CANINTF RX0IF/RX1IF occupy bits 0/1. RX STATUS uses bits 6/7.
   f=poll_canintf?(status&3):((status>>6)&3);
   if(capture)trace.status=status;
   if(!f)break;
   if(f==3)paired_reads[active]++;
  }
  unsigned b=alternate_buffers&&(f&3)==3?(prefer_rx1[active]?1:0):((f&1)?0:1);uint8_t r[14];
  // A paired read reuses the pending mask but samples INT again.
  if(gpio_get_level(IRQ)){
   // Check each selection, including the second half of a paired status.
   if(i==0&&irq_high)irq_mismatch[active]++;
   C.validation.irq_checks++;
   uint8_t flags;
   if(!rx_flags(&flags))break;
   if(!(flags&(1u<<b))){
    C.validation.irq_rejected++;
    if(capture){
     bool high_after_flags=gpio_get_level(IRQ)!=0;
     bench_reject(&bench[active],esp_timer_get_time(),b,f,&trace,flags,high_after_flags);
    }
    // Discard the cached selection. A real pending frame stays in hardware.
    break;
   }
  }
  if(capture){trace.pending=f;trace.int_before_rx=gpio_get_level(IRQ)!=0;}
  if(read_rx(b,r)!=ESP_OK)return;
  bool zero_header=!(r[1]|r[2]|r[3]|r[4]|r[5]);
  if(capture||zero_header)trace.int_after_rx=gpio_get_level(IRQ)!=0;
  if(capture)bench_read_done(&bench[active],esp_timer_get_time(),b);
  f&=(uint8_t)~(1u<<b);
  prefer_rx1[active]=(b==0);
  rx_count[active][b]++;
  bool retry=(retry_mask&(1u<<b))!=0;
  retry_mask&=~(1u<<b);
  if(zero_header){
   uint8_t flags;
   C.validation.zero_checks++;
   if(rx_flags(&flags)&&(flags&(1u<<b))){
    C.validation.zero_pending++;
    // A genuine ID 0/DLC 0 frame followed by a refill is possible.
    // Only the isolated simulator contract excludes this header.
    if(capture&&!trace.int_after_rx){
     C.validation.zero_rejected++;
     bench_feed(&bench[active],0,false,false,0,r+6,esp_timer_get_time(),b,r+1,&trace);
     if(retry)break;
     retry_mask|=1u<<b;
     f=0; // Refresh from the selected source within the remaining budget.
     continue;
    }
   }
  }
  bool ext=(r[2]&8)!=0;
  bool rtr=ext?(r[5]&0x40)!=0:(r[2]&0x10)!=0;
  uint32_t id=((uint32_t)r[1]<<3)|(r[2]>>5);
  if(ext)id=(id<<18)|((uint32_t)(r[2]&3)<<16)|((uint32_t)r[3]<<8)|r[4];
  unsigned dlc=r[5]&15;unsigned len=dlc>8?8:dlc;
  if(dlc>8){
   C.suspect.dlc_gt8++;
   if(capture)bench_feed(&bench[active],id,ext,rtr,dlc,r+6,esp_timer_get_time(),b,r+1,&trace);
   continue;
  }
  C.frames++;C.extended+=ext;C.remote+=rtr;
  can_mcp_frame_t frame={.id=id,.extended=ext,.remote=rtr,.dlc=len,.timestamp_us=esp_timer_get_time()};
  if(!rtr)memcpy(frame.data,r+6,len);
  logging_can_rx(active+2,id,ext,rtr,len,frame.data,frame.timestamp_us);
  if(capture){
   uint32_t before=bench[active].unique;
   bench_feed(&bench[active],id,ext,rtr,dlc,frame.data,frame.timestamp_us,b,r+1,&trace);
   if(retry&&bench[active].unique!=before)C.validation.zero_recovered++;
  }
  if(rx_queue[active]){if(xQueueSend(rx_queue[active],&frame,0)!=pdTRUE)queue_drops[active]++;unsigned depth=uxQueueMessagesWaiting(rx_queue[active]);if(depth>queue_peak[active])queue_peak[active]=depth;}
  int64_t now=esp_timer_get_time();
  if(now-C.log_epoch>=1000000){C.log_epoch=now;C.logged=0;}
  if(C.logging&&C.logged<5){C.logged++;printf("CAN%u id=%08lx ext=%d rtr=%d dlc=%u",active+2,(unsigned long)id,ext,rtr,dlc);if(!rtr)for(unsigned j=0;j<len;j++)printf(" %02X",r[6+j]);puts("");}
 }
 // Sticky overflow flags are sampled periodically, not on every receive pass.
 int64_t now=esp_timer_get_time();
 if(now-last_overflow_poll[active]<OVERFLOW_POLL_US)return;
 last_overflow_poll[active]=now;
 check_overflow(now);
}
void can_mcp_regs(void){
 if(!transport_ok){puts("CAN2 SPI unavailable");return;}
 const uint8_t a[]={0x0e,0x0f,0x28,0x29,0x2a,0x2b,0x2c,0x2d,0x1c,0x1d,0x60,0x70};
 const char *names[]={"CANSTAT","CANCTRL","CNF3","CNF2","CNF1","CANINTE","CANINTF","EFLG","TEC","REC","RXB0CTRL","RXB1CTRL"};
 for(unsigned i=0;i<sizeof(a);i++){uint8_t v;if(read_regs(a[i],&v,1)==ESP_OK)printf("%s=0x%02X\n",names[i],v);else printf("%s read failed\n",names[i]);}
}
// Only can_rx touches SPI and live counters. Queue both channels as one
// item so a busy console cannot split a report or delay the next poll.
typedef struct {
 channel_t state;
 bench_counts_t counts;
 unsigned number,rates,gap,khz,overflow0,overflow1,reads[2];
 unsigned status_reads,paired_reads,canintf_reads,canintf_ff;
 unsigned irq_mismatch,depth,queue_peak,queue_drops;
 uint64_t visits,sum_us;
 int64_t service_max;
 const char *source; // static string literal
 int cs1,irq;
 bool software,alternate,mode_ok,errors_ok;
 uint8_t mode,eflg,errors[2];
} mcp_snapshot_t;
typedef struct {
 mcp_snapshot_t channel[2];
 const char *schedule;
 unsigned passes,extra,productive;
} mcp_report_t;
static QueueHandle_t reports;
static atomic_uint skipped_reports;

static void snapshot(mcp_snapshot_t *r){
 const unsigned i=active;
 *r=(mcp_snapshot_t){
  .state=C,.counts=bench_counts(&bench[i]),.number=i+2,.rates=rates[i],
  .gap=gap_us,.khz=spi_khz,.cs1=gpio_get_level(CAN_SPI_CS1),.software=soft,
  .overflow0=overflow0[i],.overflow1=overflow1[i],.alternate=alternate_buffers,
  .reads={rx_count[i][0],rx_count[i][1]},.visits=service_count[i],
  .sum_us=service_sum[i],.service_max=service_max[i],.source=can_mcp_poll_source(),
  .status_reads=status_reads[i],.paired_reads=paired_reads[i],
  .canintf_reads=canintf_reads[i],.canintf_ff=canintf_ff[i],
  .irq_mismatch=irq_mismatch[i],.depth=uxQueueMessagesWaiting(rx_queue[i]),
  .queue_peak=queue_peak[i],.queue_drops=queue_drops[i]
 };
 if(C.ready){
  r->mode_ok=read_regs(0x0e,&r->mode,1)==ESP_OK && read_regs(0x2d,&r->eflg,1)==ESP_OK;
  r->irq=gpio_get_level(IRQ);
  r->errors_ok=read_regs(0x1c,r->errors,2)==ESP_OK;
 }
}

static void print_snapshot(const mcp_snapshot_t *r){
 printf("CS1 GPIO%d=%d gap_us=%u spi_khz=%u\n",CAN_SPI_CS1,r->cs1,r->gap,r->khz);
 printf("CAN%u SPI=%s hw_pass=%u hw_fail=%u sw_pass=%u sw_fail=%u\n",r->number,r->software?"software":"hardware",r->state.hw_pass,r->state.hw_fail,r->state.sw_pass,r->state.sw_fail);
 printf("CAN%u rate=%u kbps ready=%d frames=%u ext=%u rtr=%u overflow_events=%u spi_errors=%u",r->number,r->rates,r->state.ready,r->state.frames,r->state.extended,r->state.remote,r->state.overruns,r->state.errors);
 const suspect_reads_t s=r->state.suspect;
 printf(" fps=%.1f peak_fps=%.1f suspect_reads=%u",r->state.fps,r->state.peak_fps,s.rx_status_ff+s.dlc_gt8+s.overflow_unconfirmed+r->canintf_ff);
 printf(" rx_status_ff=%u dlc_gt8=%u overflow_unconfirmed=%u",s.rx_status_ff,s.dlc_gt8,s.overflow_unconfirmed);
 printf(" RXB0_overflow=%u RXB1_overflow=%u service_avg_us=%.1f service_max_us=%lld",r->overflow0,r->overflow1,r->visits?(double)r->sum_us/r->visits:0.0,(long long)r->service_max);
 printf(" buffer_policy=%s RXB0_reads=%u RXB1_reads=%u",r->alternate?"alternate":"rx0",r->reads[0],r->reads[1]);
 printf(" status_reads=%u paired_status=%u",r->status_reads,r->paired_reads);
 printf(" poll_source=%s canintf_reads=%u canintf_ff=%u",r->source,r->canintf_reads,r->canintf_ff);
 const rx_validation_t *v=&r->state.validation;
 printf(" irq_checks=%u irq_rejected=%u flag_errors=%u zero_checks=%u zero_pending=%u zero_rejected=%u zero_recovered=%u",
        v->irq_checks,v->irq_rejected,v->flag_errors,v->zero_checks,v->zero_pending,v->zero_rejected,v->zero_recovered);
 bench_print_counts(&r->counts);
 printf(" irq_mismatch=%u queue_depth=%u queue_peak=%u queue_drops=%u",r->irq_mismatch,r->depth,r->queue_peak,r->queue_drops);
 if(r->mode_ok)printf(" mode=0x%02X EFLG=0x%02X INT=%d",r->mode&0xe0,r->eflg,r->irq);
 if(r->errors_ok)printf(" TEC=%u REC=%u",r->errors[0],r->errors[1]);
 puts("");
}

static void report_task(void *arg){
 (void)arg;
 mcp_report_t report;
 for(;;){
  if(xQueueReceive(reports,&report,portMAX_DELAY)!=pdTRUE)continue;
  unsigned skipped=atomic_exchange(&skipped_reports,0);
  if(skipped)printf("ERR MCP report queue full; skipped=%u\n",skipped);
  if(report.schedule){
   printf("MCP schedule=%s active_passes=%u extra_passes=%u productive_passes=%u\n",
          report.schedule,report.passes,report.extra,report.productive);
  }
  print_snapshot(&report.channel[0]);
  if(report.schedule)print_snapshot(&report.channel[1]);
 }
}

static esp_err_t start_reports(void){
 reports=xQueueCreate(3,sizeof(mcp_report_t));
 if(!reports)return ESP_ERR_NO_MEM;
 if(xTaskCreatePinnedToCore(report_task,"can_report",4096,NULL,1,NULL,0)!=pdPASS){
  vQueueDelete(reports);
  reports=NULL;
  return ESP_ERR_NO_MEM;
 }
 return ESP_OK;
}

static void queue_report(bool both){
 // Single producer. Skip even the SPI reads if there is no room.
 if(!uxQueueSpacesAvailable(reports)){atomic_fetch_add(&skipped_reports,1);return;}
 mcp_report_t report={0};
 unsigned previous=active;
 if(both){
  report.schedule=can_mcp_schedule();
  report.passes=active_passes;
  report.extra=extra_passes;
  report.productive=productive_passes;
  active=0;
 }
 snapshot(&report.channel[0]);
 if(both){active=1;snapshot(&report.channel[1]);active=previous;}
 if(xQueueSend(reports,&report,0)!=pdTRUE)atomic_fetch_add(&skipped_reports,1);
}
void can_mcp_report(void){queue_report(false);}
void can_mcp_report_all(void){queue_report(true);}

void can_mcp_test(void){
 if(!transport_ok||test_step>=0){puts("CAN2 SPI unavailable or GPIO test active");return;}
 raw=true;esp_err_t e=initialize_channel();raw=false;
 printf("CAN%u test: %s\n",active+2,esp_err_to_name(e));
}
void can_mcp_raw(void){
 if(!transport_ok||test_step>=0){puts("CAN2 SPI unavailable");return;}
 raw=true;can_mcp_regs();raw=false;
}
void can_mcp_pins(void){
 if(!transport_ok||test_step>=0){puts("CAN2 SPI unavailable");return;}
 gpio_set_level(CAN_SPI_CS,1);gpio_set_level(CAN_SPI_CS1,1);
 gpio_set_pull_mode(CAN_SPI_MISO,GPIO_PULLUP_ONLY);esp_rom_delay_us(100);int up=gpio_get_level(CAN_SPI_MISO);
 gpio_set_pull_mode(CAN_SPI_MISO,GPIO_PULLDOWN_ONLY);esp_rom_delay_us(100);int down=gpio_get_level(CAN_SPI_MISO);
 gpio_set_pull_mode(CAN_SPI_MISO,GPIO_FLOATING);
 printf("MISO CS high: pullup=%d pulldown=%d INT=%d\n",up,down,gpio_get_level(IRQ));
}
void can_mcp_gpio_test(void){
 if(active){puts("GPIO test is CAN2 only");return;}
 if(!transport_ok||test_step>=0){puts("CAN2 SPI unavailable or test active");return;}
 C.ready=false;
 esp_err_t e=release_transport();if(e!=ESP_OK){printf("SPI release: %s\n",esp_err_to_name(e));return;}
 for(unsigned i=0;i<3;i++){gpio_reset_pin(test_pins[i]);gpio_set_direction(test_pins[i],GPIO_MODE_OUTPUT);gpio_set_level(test_pins[i],i==0?1:0);}
 test_step=0;test_due=0;puts("GPIO test starting; measure at MCP2515, CAN bus disconnected");
}

void can_mcp_delay(unsigned us){
 if(us>10000){puts("ERR gap must be 0..10000 us");return;}
 gap_us=us;printf("CAN2 gap_us=%u\n",gap_us);
}
void can_mcp_patterns(bool reverse){
 if(!transport_ok||test_step>=0){puts("CAN2 SPI unavailable");return;}
 C.ready=false;
 const uint8_t patterns[]={0x55,0xaa,0x00,0xff,0x33,0xcc};
 unsigned passed=0,failed=0;
 raw=true;
 uint8_t reset=0xc0;
 esp_err_t e=transfer(&reset,NULL,1);
 vTaskDelay(pdMS_TO_TICKS(20)+1);
 if(e==ESP_OK){
  for(unsigned i=0;i<6;i++){
   uint8_t p=patterns[reverse&&i<2?1-i:i],mode=0,v=0;
   e=read_regs(0x0e,&mode,1);
   if(e!=ESP_OK||(mode&0xe0)!=0x80){printf("ABORT: CANSTAT=%02X %s\n",mode,esp_err_to_name(e));break;}
   e=wr(0x2a,p);
   if(e!=ESP_OK){failed++;continue;}
   bool ok=true;
   for(unsigned j=0;j<3;j++){
    e=read_regs(0x2a,&v,1);
    printf("Pattern %02X read %u: %02X %s\n",p,j+1,v,e==ESP_OK&&v==p?"PASS":"FAIL");
    if(e!=ESP_OK||v!=p)ok=false;
   }
   if(ok)passed++;else failed++;
   vTaskDelay(1);
  }
 }
 raw=false;
 printf("Patterns: pass=%u fail=%u of 6; restoring configuration\n",passed,failed);
 e=initialize_channel();printf("Restore: %s\n",esp_err_to_name(e));
}

const char *can_mcp_schedule(void){return adaptive_poll?"adaptive":"fixed";}
void can_mcp_set_schedule(bool adaptive){
 if(bench[0].enabled||bench[1].enabled){puts("ERR disable bench validation before changing schedule");return;}
 adaptive_poll=adaptive;
 printf("Shared MCP schedule=%s (temporary)\n",can_mcp_schedule());
}
static bool poll_pair(void){
 unsigned before0=channels[0].frames,before1=channels[1].frames;
 active=first_channel;poll_channel();
 active=1-first_channel;poll_channel();
 return channels[0].frames!=before0||channels[1].frames!=before1;
}
void can_mcp_poll(void){
 unsigned previous=active;
 if(test_step>=0){
  active=0;poll_channel();
 }else{
  if(poll_pair()){
   active_passes++;
   // Keep ABAB order on the extra pass. Always return to the worker
   // for its normal delay and command processing after at most two passes.
   if(adaptive_poll){
    extra_passes++;
    if(poll_pair())productive_passes++;
   }
  }
  first_channel^=1;
 }
 active=previous;
}
void can_mcp_tick(void){
 int64_t now=esp_timer_get_time();
 for(unsigned i=0;i<2;i++){channel_t *c=&channels[i];if(c->last_tick&&now>c->last_tick){c->fps=(c->frames-c->last_frames)*1000000.0/(now-c->last_tick);if(c->fps>c->peak_fps)c->peak_fps=c->fps;}c->last_tick=now;c->last_frames=c->frames;}
}

const char *can_mcp_poll_source(void){return poll_canintf?"canintf":"rxstatus";}
void can_mcp_set_poll_source(bool direct){
 if(bench[0].enabled||bench[1].enabled){puts("ERR disable bench validation before changing poll source");return;}
 poll_canintf=direct;
 printf("Shared MCP poll_source=%s (temporary)\n",can_mcp_poll_source());
}
void can_mcp_bench(bool enabled){for(unsigned i=0;i<2;i++){bench_reset(&bench[i],enabled);}printf("MCP bench validation %s; expected sequence starts at zero\n",enabled?"on":"off");}
void can_mcp_dump(unsigned channel,unsigned expected){
 if(channel==2||channel==3){
  printf("CAN%u poll_source=%s\n",channel,can_mcp_poll_source());
  bench_dump(&bench[channel-2],channel,expected);
 }
}
void can_mcp_clear_stats(void){
 active_passes=extra_passes=productive_passes=0;
 for(unsigned i=0;i<2;i++){
  channel_t *p=&channels[i];
  p->suspect=(suspect_reads_t){0};
  p->validation=(rx_validation_t){0};
  rx_count[i][0]=rx_count[i][1]=0;status_reads[i]=paired_reads[i]=0;
  canintf_reads[i]=canintf_ff[i]=0;
  last_overflow_poll[i]=0;prefer_rx1[i]=false;
  p->frames=p->extended=p->remote=p->overruns=p->errors=p->last_frames=0;
  p->fps=p->peak_fps=0;p->last_tick=esp_timer_get_time();
  service_sum[i]=service_count[i]=0;service_last[i]=service_max[i]=0;
  bench[i].visit_us=bench[i].interval_us=0;
  overflow0[i]=overflow1[i]=irq_mismatch[i]=queue_drops[i]=queue_peak[i]=0;
 }
 puts("MCP statistics cleared; stop traffic before reset");
}

void can_mcp_buffer_policy(bool alternate){alternate_buffers=alternate;prefer_rx1[0]=prefer_rx1[1]=false;printf("Shared MCP buffer policy=%s\n",alternate?"alternate":"rx0");}

