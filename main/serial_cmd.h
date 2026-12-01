#pragma once
#include <stdbool.h>
void serial_cmd_init(void);
void serial_cmd_poll(void (*handler)(const char *));
