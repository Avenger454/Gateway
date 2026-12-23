#pragma once
/* Initial tune snapshot, 2026-12-18. Keep identical in Gateway/CAN-Simulator.
 * MS3 advanced realtime, NOT simplified dash or TCU v2. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#define TUNE_MS3_BASE 1536u
#define TUNE_TCU_RAW_ID 1600u
#define TUNE_FRESH_US 500000LL
#define TUNE_MS3_ID(g) (TUNE_MS3_BASE+(g))
#define TUNE_DRIVE_SLOTS 9u
static inline uint16_t tune_u16(const uint8_t *p){return (uint16_t)((uint16_t)p[0]<<8|p[1]);}
static inline int32_t tune_i16(const uint8_t *p){uint16_t x=tune_u16(p);return x&0x8000u?(int32_t)x-65536:x;}
static inline void tune_put16(uint8_t *p,uint16_t x){p[0]=(uint8_t)(x>>8);p[1]=(uint8_t)x;}
/* Deterministic bench fixture; total rate 150 -> 50 Hz per MS3 group.
 * include_tcu adds a RAW, uncalibrated ID1600 diagnostic, not a TCU model.
 * total rate 200 -> 50 Hz per fixture frame. */
static inline uint32_t tune_fixture(uint32_t sequence,bool include_tcu,uint8_t data[8]){
 unsigned slot=sequence%(include_tcu?4u:3u);memset(data,0,8);
 switch(slot){
 case 0:tune_put16(data,10);tune_put16(data+2,3500);tune_put16(data+4,3500);tune_put16(data+6,2200);return TUNE_MS3_BASE;
 case 1:tune_put16(data,1013);tune_put16(data+2,1500);tune_put16(data+4,860);tune_put16(data+6,1850);return TUNE_MS3_BASE+2;
 case 2:tune_put16(data,250);tune_put16(data+2,142);tune_put16(data+4,147);tune_put16(data+6,147);return TUNE_MS3_BASE+3;
 default:tune_put16(data,850);tune_put16(data+2,40);data[4]=25;return TUNE_TCU_RAW_ID;
 }
}
