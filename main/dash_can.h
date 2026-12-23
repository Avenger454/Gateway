#pragma once
/* Firebird dedicated dashboard CAN v1, isolated BENCH ONLY.
 * Byte-identical in Gateway, CAN-Simulator and SPEEDO. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#define DASH_CAN_RATE 500u
#define DASH_ID_DYNAMICS 0x500u
#define DASH_ID_TRIP_A 0x501u
#define DASH_ID_ODOMETER 0x502u
#define DASH_VERSION 1u
#define DASH_FLAG_BENCH 0x80u
#define DASH_VALID_FIRST 0x01u
#define DASH_VALID_SECOND 0x02u
typedef enum {DASH_DYNAMICS,DASH_TRIP_A,DASH_ODOMETER,DASH_KIND_COUNT} dash_kind_t;
typedef struct {
 dash_kind_t kind;
 uint8_t flags,seq;
 /* speed: tenths MPH; pressure: hundredths gauge PSI; distance: tenths mi. */
 uint16_t speed;
 int32_t pressure;
 uint32_t distance;
} dash_values_t;
static inline uint16_t dash_u16(const uint8_t *d){return (uint16_t)((uint16_t)d[0]<<8|d[1]);}
static inline uint32_t dash_u32(const uint8_t *d){return ((uint32_t)d[0]<<24)|((uint32_t)d[1]<<16)|((uint32_t)d[2]<<8)|d[3];}
static inline void dash_put16(uint8_t *d,uint16_t n){d[0]=(uint8_t)(n>>8);d[1]=(uint8_t)n;}
static inline void dash_put32(uint8_t *d,uint32_t n){d[0]=(uint8_t)(n>>24);d[1]=(uint8_t)(n>>16);d[2]=(uint8_t)(n>>8);d[3]=(uint8_t)n;}
static inline bool dash_kind_for_id(uint32_t id,dash_kind_t *kind){
 if(id<DASH_ID_DYNAMICS||id>DASH_ID_ODOMETER)return false;
 *kind=(dash_kind_t)(id-DASH_ID_DYNAMICS);return true;
}
static inline bool dash_values_valid(const dash_values_t *v){
 if((unsigned)v->kind>=DASH_KIND_COUNT)return false;
 uint8_t allowed=DASH_FLAG_BENCH|DASH_VALID_FIRST|(v->kind==DASH_DYNAMICS?DASH_VALID_SECOND:0u);
 if(!(v->flags&DASH_FLAG_BENCH)||(v->flags&~allowed))return false;
 if(v->kind==DASH_DYNAMICS){
  return (v->flags&DASH_VALID_FIRST?v->speed<=9990u:v->speed==0u)&&
         (v->flags&DASH_VALID_SECOND?v->pressure>=-2000&&v->pressure<=10000:v->pressure==0);
 }
 return v->flags&DASH_VALID_FIRST?v->distance<=(v->kind==DASH_TRIP_A?99999u:9999990u):v->distance==0u;
}
static inline bool dash_encode(const dash_values_t *v,uint32_t *id,uint8_t d[8]){
 if(!dash_values_valid(v))return false;
 memset(d,0,8);*id=DASH_ID_DYNAMICS+(unsigned)v->kind;d[0]=DASH_VERSION;d[1]=v->flags;
 if(v->kind==DASH_DYNAMICS){dash_put16(d+2,v->speed);dash_put16(d+4,(uint16_t)v->pressure);}
 else dash_put32(d+2,v->distance);
 d[6]=v->seq;return true;
}
static inline bool dash_decode(uint32_t id,bool ext,bool rtr,unsigned dlc,const uint8_t *d,dash_values_t *out){
 dash_values_t v={0};
 if(!dash_kind_for_id(id,&v.kind)||ext||rtr||dlc!=8||!d||d[0]!=DASH_VERSION||d[7]!=0)return false;
 v.flags=d[1];v.seq=d[6];
 if(v.kind==DASH_DYNAMICS){uint16_t p=dash_u16(d+4);v.speed=dash_u16(d+2);v.pressure=p&0x8000u?(int32_t)p-65536:p;}
 else v.distance=dash_u32(d+2);
 if(!dash_values_valid(&v))return false;
 *out=v;return true;
}
