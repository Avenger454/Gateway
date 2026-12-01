#include "adc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdint.h>
static i2c_master_dev_handle_t adc;
esp_err_t adc_init(i2c_master_bus_handle_t bus){
 esp_err_t e=i2c_master_probe(bus,0x48,100);
 if(e!=ESP_OK)return e;
 i2c_device_config_t cfg={.dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=0x48,.scl_speed_hz=100000};
 return i2c_master_bus_add_device(bus,&cfg,&adc);
}
esp_err_t adc_read(unsigned channel,double *volts){
 if(!adc)return ESP_ERR_INVALID_STATE;
 if(channel>3||!volts)return ESP_ERR_INVALID_ARG;
 // Single-ended, +/-4.096 V PGA, single-shot, 128 SPS.
 uint16_t cfg=0x8000|((4+channel)<<12)|0x0200|0x0100|0x0080|3;
 uint8_t tx[]={1,cfg>>8,cfg&255},reg=1,rx[2];
 esp_err_t e=i2c_master_transmit(adc,tx,3,100);
 if(e!=ESP_OK)return e;
 for(unsigned i=0;i<20;i++){
  vTaskDelay(1);
  e=i2c_master_transmit_receive(adc,&reg,1,rx,2,100);
  if(e!=ESP_OK)return e;
  if(rx[0]&0x80){
   reg=0;e=i2c_master_transmit_receive(adc,&reg,1,rx,2,100);
   if(e==ESP_OK)*volts=(int16_t)((rx[0]<<8)|rx[1])*0.000125;
   return e;
  }
 }
 return ESP_ERR_TIMEOUT;
}
