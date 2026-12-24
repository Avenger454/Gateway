#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "log_format.h"

void logging_init(void);
bool logging_command(const char *cmd);
bool logging_active(void);
// All producers are task-context only. No allocation, IO or waiting for space.
void logging_submit(uint64_t us,uint8_t type,uint8_t source,uint8_t flags,const uint8_t *data,uint8_t n);
void logging_can_rx(unsigned bus,uint32_t id,bool ext,bool rtr,unsigned dlc,const uint8_t *data,uint64_t us);
void logging_adc(unsigned channel,bool valid,double volts,uint64_t us);
void logging_gps_speed(bool valid,double mph,uint64_t us);
void logging_gps_fix(bool valid,double lat,double lon,double hdop,unsigned satellites,uint64_t us);
void logging_utc(uint64_t unix_us,uint64_t receive_us);
