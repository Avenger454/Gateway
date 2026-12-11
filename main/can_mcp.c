#include "can_mcp.h"
#include "can_config.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_log.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define TAG "can2"
static spi_device_handle_t dev;
static bool ready, logging;
static unsigned errors, frames, extended, remote, overruns;
static int64_t log_epoch;
static unsigned logged;
static esp_err_t transfer(const uint8_t *tx,uint8_t *rx,unsigned n){
 spi_transaction_t t={.length=n*8,.tx_buffer=tx,.rx_buffer=rx};
 esp_err_t e=spi_device_polling_transmit(dev,&t);
 if(e!=ESP_OK)errors++;
 return e;
}
static esp_err_t read_regs(uint8_t a,uint8_t *out,unsigned n){
 uint8_t tx[16]={3,a},rx[16]={0};
 if(n>14)return ESP_ERR_INVALID_ARG;
 esp_err_t e=transfer(tx,rx,n+2);
 if(e==ESP_OK)memcpy(out,rx+2,n);
 return e;
}
static esp_err_t wr(uint8_t a,uint8_t v){uint8_t tx[]={2,a,v};return transfer(tx,NULL,3);}
static esp_err_t modify(uint8_t a,uint8_t mask,uint8_t v){uint8_t tx[]={5,a,mask,v};return transfer(tx,NULL,4);}
#define TRY(x) do{esp_err_t e=(x);if(e!=ESP_OK)return e;}while(0)
static esp_err_t configure(void){
 uint8_t reset=0xc0,v;
 TRY(transfer(&reset,NULL,1));
 vTaskDelay(pdMS_TO_TICKS(20)+1);
 TRY(read_regs(0x0e,&v,1));
 if((v&0xe0)!=0x80)return ESP_ERR_INVALID_RESPONSE;
 // 16 MHz oscillator assumed; 16 TQ, 500 kbps, 75% sample point.
 TRY(wr(0x2a,0x00));TRY(wr(0x29,0xac));TRY(wr(0x28,0x03));
 uint8_t timing[3];TRY(read_regs(0x28,timing,3));
 if(timing[0]!=3||timing[1]!=0xac||timing[2]!=0)return ESP_ERR_INVALID_RESPONSE;
 // Accept standard and extended frames; rollover RXB0 to RXB1.
 TRY(wr(0x60,0x64));TRY(wr(0x70,0x60));
 TRY(wr(0x2c,0));TRY(wr(0x2b,3));
 TRY(modify(0x0f,0xe0,0x60));
 for(unsigned i=0;i<20;i++){
  TRY(read_regs(0x0e,&v,1));
  if((v&0xe0)==0x60)return ESP_OK;
  vTaskDelay(1);
 }
 return ESP_ERR_TIMEOUT;
}
esp_err_t can_mcp_init(void){
 spi_bus_config_t bus={.mosi_io_num=CAN_SPI_MOSI,.miso_io_num=CAN_SPI_MISO,.sclk_io_num=CAN_SPI_SCK,.quadwp_io_num=-1,.quadhd_io_num=-1,.max_transfer_sz=32};
 TRY(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_DISABLED));
 spi_device_interface_config_t cfg={.clock_speed_hz=1000000,.mode=0,.spics_io_num=CAN_SPI_CS,.queue_size=1};
 TRY(spi_bus_add_device(SPI2_HOST,&cfg,&dev));
 gpio_config_t irq={.pin_bit_mask=1ULL<<CAN_SPI_INT,.mode=GPIO_MODE_INPUT,.pull_up_en=GPIO_PULLUP_ENABLE};
 TRY(gpio_config(&irq));
 esp_err_t e=configure();ready=e==ESP_OK;
 if(ready)ESP_LOGI(TAG,"MCP2515 listen-only 500 kbps (16 MHz assumed), SPI 1 MHz");
 return e;
}
void can_mcp_set_log(bool enabled){logging=enabled;}
void can_mcp_poll(void){
 if(!ready)return;
 for(unsigned i=0;i<8;i++){
  uint8_t f;if(read_regs(0x2c,&f,1)!=ESP_OK)return;
  if(!(f&3))break;
  unsigned b=(f&1)?0:1;uint8_t r[14];
  if(read_regs(b?0x70:0x60,r,sizeof(r))!=ESP_OK)return;
  bool ext=(r[2]&8)!=0,rtr=(r[0]&8)!=0;
  uint32_t id=((uint32_t)r[1]<<3)|(r[2]>>5);
  if(ext)id=(id<<18)|((uint32_t)(r[2]&3)<<16)|((uint32_t)r[3]<<8)|r[4];
  unsigned dlc=r[5]&15;if(dlc>8)dlc=8;
  if(modify(0x2c,1u<<b,0)!=ESP_OK)return;
  frames++;extended+=ext;remote+=rtr;
  int64_t now=esp_timer_get_time();
  if(now-log_epoch>=1000000){log_epoch=now;logged=0;}
  if(logging&&logged<5){logged++;printf("CAN2 id=%08lx ext=%d rtr=%d dlc=%u",(unsigned long)id,ext,rtr,dlc);if(!rtr)for(unsigned j=0;j<dlc;j++)printf(" %02X",r[6+j]);puts("");}
 }
 uint8_t e;if(read_regs(0x2d,&e,1)==ESP_OK&&(e&0xc0)){
  overruns++;modify(0x2d,0xc0,0);
 }
}
void can_mcp_regs(void){
 if(!dev){puts("CAN2 SPI unavailable");return;}
 const uint8_t a[]={0x0e,0x0f,0x28,0x29,0x2a,0x2b,0x2c,0x2d,0x1c,0x1d,0x60,0x70};
 const char *names[]={"CANSTAT","CANCTRL","CNF3","CNF2","CNF1","CANINTE","CANINTF","EFLG","TEC","REC","RXB0CTRL","RXB1CTRL"};
 for(unsigned i=0;i<sizeof(a);i++){uint8_t v;if(read_regs(a[i],&v,1)==ESP_OK)printf("%s=0x%02X\n",names[i],v);else printf("%s read failed\n",names[i]);}
}
void can_mcp_report(void){
 printf("CAN2 ready=%d frames=%u ext=%u rtr=%u overflow_events=%u spi_errors=%u",ready,frames,extended,remote,overruns,errors);
 if(ready){uint8_t mode,e;if(read_regs(0x0e,&mode,1)==ESP_OK&&read_regs(0x2d,&e,1)==ESP_OK)printf(" mode=0x%02X EFLG=0x%02X INT=%d",mode&0xe0,e,gpio_get_level(CAN_SPI_INT));}
 puts("");
}
