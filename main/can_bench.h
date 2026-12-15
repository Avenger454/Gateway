#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define BENCH_LIMIT 65536u
typedef struct {bool enabled; uint32_t unique,bad,duplicates,reordered,high,out_of_range; uint8_t seen[BENCH_LIMIT/8];} bench_t;
static inline void bench_reset(bench_t *v,bool enabled){memset(v,0,sizeof(*v));v->enabled=enabled;}
static inline void bench_feed(bench_t *v,uint32_t id,bool ext,bool rtr,unsigned dlc,const uint8_t *d){
 if(!v->enabled)return;
 if(rtr||dlc!=8||id!=(ext?0x18ff0321u:0x321u)||d[4]!=0xa5||d[5]!=0x5a||d[6]!=0xc3||d[7]!=0x3c){v->bad++;return;}
 uint32_t s=(uint32_t)d[0]|((uint32_t)d[1]<<8)|((uint32_t)d[2]<<16)|((uint32_t)d[3]<<24);
 if(s>=BENCH_LIMIT){v->out_of_range++;return;}
 uint8_t mask=1u<<(s&7);
 if(v->seen[s>>3]&mask){v->duplicates++;return;}
 v->seen[s>>3]|=mask;v->unique++;
 if(s<v->high)v->reordered++;
 if(s>=v->high)v->high=s+1;
}
static inline void bench_report(const bench_t *v){printf(" bench=%d unique=%lu bad=%lu duplicates=%lu reordered=%lu missing_to_high=%lu next=%lu out_of_range=%lu",v->enabled,(unsigned long)v->unique,(unsigned long)v->bad,(unsigned long)v->duplicates,(unsigned long)v->reordered,(unsigned long)(v->high-v->unique),(unsigned long)v->high,(unsigned long)v->out_of_range);}
