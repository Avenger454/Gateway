#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
void log_usb_init(void);
bool log_usb_available(void);
bool log_usb_open(uint64_t session,char *path,size_t size);
bool log_usb_write(const uint8_t *data,size_t n);
bool log_usb_close(void);
void log_usb_report(void);
