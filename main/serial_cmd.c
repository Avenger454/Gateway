#include "serial_cmd.h"
#include "esp_log.h"
#include <stdio.h>
#include "driver/usb_serial_jtag.h"
#include "esp_vfs_usb_serial_jtag.h"
#include <ctype.h>
static char line[96];
static unsigned used;
static bool overflow,ready;
void serial_cmd_init(void){
 usb_serial_jtag_driver_config_t cfg={.rx_buffer_size=1024,.tx_buffer_size=1024};
 esp_err_t e=usb_serial_jtag_driver_install(&cfg);
 if(e!=ESP_OK){ESP_LOGE("serial","USB Serial/JTAG init: %s",esp_err_to_name(e));return;}
 esp_vfs_usb_serial_jtag_use_driver();
 ready=true;ESP_LOGI("serial","Commands ready; type help and Enter");
}
void serial_cmd_poll(void (*handler)(const char *)){
 if(!ready)return;
 for(unsigned i=0;i<64;i++){
  unsigned char c;
  if(usb_serial_jtag_read_bytes(&c,1,0)!=1)break;
  if(c=='\r'||c=='\n'){
   if(overflow)puts("ERR command too long");
   else if(used){while(used&&line[used-1]==' ')used--;line[used]=0;char *p=line;while(*p==' ')p++;if(*p)handler(p);}
   used=0;overflow=false;
  }else if(c==8||c==127){if(used&&!overflow)used--;}
  else if(c>=32&&c<=126){if(used<sizeof(line)-1&&!overflow)line[used++]=(char)tolower(c);else overflow=true;}
 }
}
