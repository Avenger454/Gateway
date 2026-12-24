#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
typedef struct {
 uint64_t bytes, good, bad;
 bool rmc_valid, gga_valid;
 double mph, latitude, longitude, hdop;
 unsigned satellites;
 int64_t rmc_us, gga_us;
 bool utc_valid;
 uint64_t utc_unix_us; // checksum-valid RMC date/time, receipt timestamp is rmc_us
 char line[128];
 size_t len;
 bool collecting;
} gps_t;
void gps_feed(gps_t *g,const uint8_t *data,size_t n,int64_t now_us);
bool gps_speed_valid(const gps_t *g,int64_t now_us);
bool gps_position_valid(const gps_t *g,int64_t now_us);

