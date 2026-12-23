#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define BENCH_LIMIT 65536u
#define BENCH_SAMPLES 16u
#define BENCH_LONG_SERVICE_US 4000LL
#define BENCH_OVERFLOW_SAMPLES 8u
typedef struct {
 int64_t us,gap_us;
 uint32_t expected;
 uint8_t first,confirm,mask,after;
 bool confirm_ok,clear_ok,after_ok;
} bench_overflow_t;
typedef struct {
 int64_t visit_us,interval_us,frame_us;
 int64_t read_gap_us;
 uint32_t prev,seq,expected;
 bool have_prev;
} bench_timing_t;
typedef struct {
 uint8_t status,pending;
 bool int_before_status,int_before_rx,int_after_rx;
} bench_rx_t;
typedef struct {
 int64_t us;
 const char *reason;
 uint32_t id,next;
 bool ext,rtr;
 uint8_t dlc,len,data[8],header[5];
 int8_t buffer;
 bench_rx_t rx;
 bool have_status,have_frame,follow_ext,follow_duplicate,frame_before_status;
 uint8_t follow_status,follow_buffer,follow_data[8];
 uint32_t follow_id,follow_seq;
 int64_t follow_us;
} bench_sample_t;
typedef struct {
 int64_t us,prev_us,next_us;
 uint32_t prev_seq,next_seq,expected;
 uint8_t buffer,status,pending,flags;
 bool int_before_status,int_after_flags,have_prev,have_next;
} bench_rejection_t;
typedef struct {
 bool enabled;
 uint32_t unique,bad,duplicates,reordered,high,out_of_range;
 uint8_t seen[BENCH_LIMIT/8];
 unsigned saved,omitted;
 unsigned status_cursor,frame_cursor;
 bench_sample_t samples[BENCH_SAMPLES];
 unsigned rejects_saved,rejects_omitted,reject_cursor;
 uint32_t last_seq;
 int64_t last_us;
 bench_rejection_t rejects[BENCH_SAMPLES];
 int64_t visit_us,interval_us;
 bool visit_has_frame;
 unsigned long_visits,jumps;
 bench_timing_t longest[BENCH_SAMPLES],jump[BENCH_SAMPLES];
 int64_t read_us,read_gap_us,max_gap_us,max_gap_end_us;
 uint64_t gap_sum_us;
 unsigned gaps,long_gaps;
 uint8_t last_buffer,max_from,max_to;
 unsigned overflow_samples,overflow_omitted;
 bench_overflow_t overflow[BENCH_OVERFLOW_SAMPLES];
} bench_t;
static inline void bench_reset(bench_t *v,bool enabled){memset(v,0,sizeof(*v));v->enabled=enabled;}
// A rejected selection never consumed a frame. Keep its evidence separate.
static inline void bench_reject(bench_t *v,int64_t us,unsigned buffer,uint8_t pending,
                                const bench_rx_t *rx,uint8_t flags,bool int_after_flags){
 if(!v->enabled)return;
 if(v->rejects_saved==BENCH_SAMPLES){v->rejects_omitted++;return;}
 bench_rejection_t *r=&v->rejects[v->rejects_saved++];
 r->us=us;r->buffer=buffer;r->status=rx->status;r->pending=pending;r->flags=flags;
 r->int_before_status=rx->int_before_status;r->int_after_flags=int_after_flags;
 r->expected=v->high;r->have_prev=v->unique!=0;r->prev_seq=v->last_seq;r->prev_us=v->last_us;
}
static inline bool bench_unseen(const bench_t *v,uint32_t seq){
 return seq<BENCH_LIMIT && !(v->seen[seq>>3]&(1u<<(seq&7)));
}
// Same start-to-start interval as the driver's service counters.
static inline void bench_visit(bench_t *v,int64_t now){
 v->interval_us=v->visit_us?now-v->visit_us:0;
 v->visit_us=now;
 v->visit_has_frame=false;
}
// Successful buffer completions include discarded reads and retries.
static inline void bench_read_done(bench_t *v,int64_t now,unsigned buffer){
 if(v->read_us){
  int64_t gap=now-v->read_us;
  v->read_gap_us=gap;
  v->gaps++;
  v->gap_sum_us+=gap;
  if(gap>=BENCH_LONG_SERVICE_US)v->long_gaps++;
  if(gap>v->max_gap_us){
   v->max_gap_us=gap;v->max_gap_end_us=now;
   v->max_from=v->last_buffer;v->max_to=buffer;
  }
 }
 v->last_buffer=buffer;v->read_us=now;
}
static inline void bench_time_frame(bench_t *v,uint32_t seq,int64_t us){
 bool slow=!v->visit_has_frame && v->interval_us>=BENCH_LONG_SERVICE_US;
 v->visit_has_frame=true;
 if(!slow && seq<=v->high)return;
 bench_timing_t t={.visit_us=v->visit_us,.interval_us=v->interval_us,.frame_us=us,.read_gap_us=v->read_gap_us,
                   .prev=v->last_seq,.seq=seq,.expected=v->high,.have_prev=v->unique!=0};
 // Keep jumps separately so earlier slow visits cannot fill their slots.
 if(seq>v->high){
  if(v->jumps<BENCH_SAMPLES)v->jump[v->jumps]=t;
  v->jumps++;
 }
 if(slow){
  unsigned slot=v->long_visits++;
  if(slot>=BENCH_SAMPLES){
   slot=0;
   for(unsigned j=1;j<BENCH_SAMPLES;j++)
    if(v->longest[j].interval_us<v->longest[slot].interval_us)slot=j;
   if(t.interval_us<=v->longest[slot].interval_us)return;
  }
  v->longest[slot]=t;
 }
}
// One status can precede two reads. Resolve status and frame independently.
static inline void bench_next_status(bench_t *v,uint8_t status){
 while(v->status_cursor<v->saved){
  bench_sample_t *a=&v->samples[v->status_cursor++];
  a->follow_status=status;a->have_status=true;
 }
}
static inline void bench_feed(bench_t *v,uint32_t id,bool ext,bool rtr,unsigned dlc,const uint8_t *d,
                              int64_t us,int buffer,const uint8_t *header,const bench_rx_t *rx){
 if(!v->enabled)return;
 const char *reason;
 uint32_t next=v->high;
 if(header && dlc>8){
  // MCP discards these before frame accounting. Preserve existing bad counts.
  reason="discard_dlc";
 }else if(rtr||dlc!=8||id!=(ext?0x18ff0321u:0x321u)||d[4]!=0xa5||d[5]!=0x5a||d[6]!=0xc3||d[7]!=0x3c){
  v->bad++;reason="invalid";
 }else{
  uint32_t s=(uint32_t)d[0]|((uint32_t)d[1]<<8)|((uint32_t)d[2]<<16)|((uint32_t)d[3]<<24);
  if(s>=BENCH_LIMIT){v->out_of_range++;reason="range";}
  else{
   uint8_t mask=1u<<(s&7);
   if(rx){
    bench_time_frame(v,s,us);
    while(v->reject_cursor<v->rejects_saved){
     bench_rejection_t *r=&v->rejects[v->reject_cursor++];
     r->have_next=true;r->next_seq=s;r->next_us=us;
    }
    v->last_seq=s;v->last_us=us;
   }
   while(rx && v->frame_cursor<v->saved){
    bench_sample_t *a=&v->samples[v->frame_cursor++];
    a->follow_us=us;a->follow_id=id;a->follow_ext=ext;a->follow_seq=s;
    a->follow_buffer=buffer;a->follow_duplicate=(v->seen[s>>3]&mask)!=0;
    a->frame_before_status=!a->have_status;
    memcpy(a->follow_data,d,8);
    a->have_frame=true;
   }
   if(v->seen[s>>3]&mask){v->duplicates++;reason="duplicate";}
   else{
    v->seen[s>>3]|=mask;v->unique++;
    if(s<next){v->reordered++;reason="late";}
    else{v->high=s+1;return;}
   }
  }
 }
 if(v->saved==BENCH_SAMPLES){v->omitted++;return;}
 bench_sample_t *sample=&v->samples[v->saved++];
 sample->us=us;sample->reason=reason;sample->id=id;sample->next=next;
 sample->ext=ext;sample->rtr=rtr;sample->dlc=dlc;sample->buffer=buffer;
 sample->len=rtr?0:(dlc>8?8:dlc);
 if(sample->len)memcpy(sample->data,d,sample->len);
 if(header)memcpy(sample->header,header,5);
 if(rx)sample->rx=*rx;
}
static inline unsigned bench_missing(const bench_t *v,unsigned expected,uint32_t *first){
 unsigned count=0;
 for(unsigned s=0;s<expected;s++){
  if(v->seen[s>>3]&(1u<<(s&7)))continue;
  if(count<BENCH_SAMPLES)first[count]=s;
  count++;
 }
 return count;
}
static inline void bench_dump_time(const bench_t *v,unsigned channel,const char *kind,
                                   const bench_timing_t *t,unsigned expected){
 printf("CAN%u %s visit_us=%lld interval_us=%lld frame_us=%lld prev=",
        channel,kind,(long long)t->visit_us,(long long)t->interval_us,(long long)t->frame_us);
 if(t->have_prev)printf("%u",(unsigned)t->prev);else printf("none");
 printf(" read_gap_us=%lld",(long long)t->read_gap_us);
 printf(" seq=%u expected_seq=%u missing_at_dump=",(unsigned)t->seq,(unsigned)t->expected);
 if(t->expected<expected)printf("%d\n",bench_unseen(v,t->expected));else puts("na");
}
static inline void bench_dump(const bench_t *v,unsigned channel,unsigned expected){
 if(!v->enabled||!expected||expected>BENCH_LIMIT){puts("ERR enable bench before run, expected 1..65536");return;}
 uint32_t first[BENCH_SAMPLES];
 unsigned missing=bench_missing(v,expected,first);
 printf("CAN%u expected=%u missing=%u unexpected_unique=%u saved=%u omitted=%u first_missing=",
        channel,expected,missing,(unsigned)v->unique-(expected-missing),v->saved,v->omitted);
 for(unsigned i=0;i<missing&&i<BENCH_SAMPLES;i++)printf("%s%u",i?",":"",(unsigned)first[i]);
 puts("");
 if(channel!=1){
  printf("CAN%u read_gaps=%u read_gaps_ge4ms=%u mean_gap_us=%.1f max_gap_us=%lld max_end_us=%lld",
         channel,v->gaps,v->long_gaps,v->gaps?(double)v->gap_sum_us/v->gaps:0.0,
         (long long)v->max_gap_us,(long long)v->max_gap_end_us);
  if(v->gaps)printf(" max_buffers=%u->%u",v->max_from,v->max_to);
  printf(" overflow_samples=%u overflow_omitted=%u\n",v->overflow_samples,v->overflow_omitted);
  for(unsigned i=0;i<v->overflow_samples;i++){
   const bench_overflow_t *o=&v->overflow[i];
   printf("CAN%u overflow_us=%lld expected_seq=%u last_gap_us=%lld EFLG_first=0x%02X",
          channel,(long long)o->us,(unsigned)o->expected,(long long)o->gap_us,o->first);
   if(o->confirm_ok)printf(" confirm=0x%02X",o->confirm);else printf(" confirm=error");
   printf(" mask=0x%02X clear=%s",o->mask,!o->mask?"skipped":o->clear_ok?"ok":"error");
   if(o->after_ok)printf(" after=0x%02X\n",o->after);
   else puts(o->clear_ok?" after=error":" after=none");
  }
  printf("CAN%u long_threshold_us=%lld long_visits=%u jumps=%u limit_each=%u\n",
         channel,BENCH_LONG_SERVICE_US,v->long_visits,v->jumps,BENCH_SAMPLES);
  for(unsigned i=0;i<v->long_visits&&i<BENCH_SAMPLES;i++)
   bench_dump_time(v,channel,"slow",v->longest+i,expected);
  for(unsigned i=0;i<v->jumps&&i<BENCH_SAMPLES;i++)
   bench_dump_time(v,channel,"jump",v->jump+i,expected);
  printf("CAN%u rejects_saved=%u rejects_omitted=%u\n",channel,v->rejects_saved,v->rejects_omitted);
  for(unsigned i=0;i<v->rejects_saved;i++){
   const bench_rejection_t *r=&v->rejects[i];
   printf("CAN%u reject_us=%lld RXB%u rx_status=0x%02X pending=0x%X CANINTF=0x%02X",
          channel,(long long)r->us,r->buffer,r->status,r->pending,r->flags);
   printf(" int_before_status=%d int_before_flags=1 int_after_flags=%d expected_seq=%u",
          r->int_before_status,r->int_after_flags,(unsigned)r->expected);
   if(r->expected<expected)printf(" missing_at_dump=%d",bench_unseen(v,r->expected));
   else printf(" missing_at_dump=na");
   if(r->have_prev)printf(" prev_seq=%u since_prev_us=%lld",(unsigned)r->prev_seq,(long long)(r->us-r->prev_us));
   else printf(" prev_seq=none");
   if(r->have_next)printf(" next_seq=%u until_next_us=%lld",(unsigned)r->next_seq,(long long)(r->next_us-r->us));
   else printf(" next_seq=none");
   puts("");
  }
 }
 for(unsigned i=0;i<v->saved;i++){
  const bench_sample_t *s=&v->samples[i];
  printf("CAN%u us=%lld %s next=%u id=%08X ext=%d rtr=%d dlc=%u data=",
         channel,(long long)s->us,s->reason,(unsigned)s->next,(unsigned)s->id,s->ext,s->rtr,s->dlc);
  for(unsigned j=0;j<s->len;j++)printf("%02X",s->data[j]);
  if(s->buffer>=0){
   printf(" RXB%d header=",s->buffer);
   for(unsigned j=0;j<5;j++)printf("%02X",s->header[j]);
   printf(" rx_status=0x%02X pending=0x%X int_before_status=%d int_before_rx=%d",
          s->rx.status,s->rx.pending,s->rx.int_before_status,s->rx.int_before_rx);
   printf(" int_after_rx=%d",s->rx.int_after_rx);
   if(s->have_status)printf(" next_status=0x%02X",s->follow_status);
   else printf(" next_status=none");
   if(s->have_frame){
    printf(" next_seq=%u next_id=%08X next_ext=%d next_rxb=%u next_duplicate=%d frame_before_status=%d dt_us=%lld next_data=",
           (unsigned)s->follow_seq,(unsigned)s->follow_id,s->follow_ext,s->follow_buffer,
           s->follow_duplicate,s->frame_before_status,(long long)(s->follow_us-s->us));
    for(unsigned j=0;j<8;j++)printf("%02X",s->follow_data[j]);
   }else printf(" next_seq=none");
  }
  puts("");
 }
}
static inline unsigned bench_expected(const char *p){
 unsigned n=0;
 for(;*p;p++){
  if(*p<'0'||*p>'9')return 0;
  n=n*10+(*p-'0');
  if(n>BENCH_LIMIT)return 0;
 }
 return n;
}
// Copy only the counters, never the benchmark bitmap or sample buffers.
typedef struct {
 bool enabled;
 uint32_t unique,bad,duplicates,reordered,high,out_of_range;
} bench_counts_t;
static inline bench_counts_t bench_counts(const bench_t *v){
 return (bench_counts_t){v->enabled,v->unique,v->bad,v->duplicates,v->reordered,v->high,v->out_of_range};
}
static inline void bench_print_counts(const bench_counts_t *v){printf(" bench=%d unique=%lu bad=%lu duplicates=%lu reordered=%lu missing_to_high=%lu next=%lu out_of_range=%lu",v->enabled,(unsigned long)v->unique,(unsigned long)v->bad,(unsigned long)v->duplicates,(unsigned long)v->reordered,(unsigned long)(v->high-v->unique),(unsigned long)v->high,(unsigned long)v->out_of_range);}

static inline void bench_report(const bench_t *v){
 bench_counts_t counts=bench_counts(v);
 bench_print_counts(&counts);
}
