#include "log_usb.h"
#include <stdio.h>
void log_usb_init(void){}
bool log_usb_available(void){return false;}
bool log_usb_open(uint64_t session,char *path,size_t size){(void)session;(void)path;(void)size;return false;}
bool log_usb_write(const uint8_t *data,size_t n){(void)data;(void)n;return false;}
bool log_usb_close(void){return false;}
void log_usb_report(void){puts("LOG USB MSC disabled (native USB Serial/JTAG preserved)");}
