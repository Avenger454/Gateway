#include "logging.h"
#include "log_usb.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <inttypes.h>
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { IDLE, STARTING, ACTIVE, DRAINING, COMPLETE, FULL, FAILED, DUMPING } log_state_t;
typedef enum { SINK_RAM, SINK_TEST, SINK_USB } sink_t;
static const char *const states[]={"idle","starting","active","draining","complete","full","failed","dumping"};
static const char *const sinks[]={"ram","test","usb"};
static portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
static _Atomic bool accepting;
static vp_queue_t queue;
static log_state_t state,pre_dump_state;
static sink_t sink;
static bool initialized;
static uint64_t session,bytes,started_us,ended_us;
static uint32_t blocks,written,unwritten,write_errors,max_write_us;
static uint32_t by_bus[3];
static uint8_t *ram;
static size_t ram_cap,ram_len;
static uint8_t block[VP_BLOCK_SIZE];
static char path[64];
static const size_t usb_limit=256u*1024u*1024u; // stop, never silently overwrite

bool logging_active(void){return atomic_load_explicit(&accepting,memory_order_relaxed);}
void logging_submit(uint64_t us,uint8_t type,uint8_t source,uint8_t flags,const uint8_t *data,uint8_t n){
    if(!logging_active())return;
    vp_record_t r;
    if(!vp_record(&r,us,type,source,flags,data,n))return;
    portENTER_CRITICAL(&lock);
    if(state==ACTIVE && us>=started_us && atomic_load_explicit(&accepting,memory_order_relaxed)){
        if(type==VP_CAN_RX&&source>=1&&source<=3)by_bus[source-1]++;
        vp_queue_push(&queue,r);
    }
    portEXIT_CRITICAL(&lock);
}
void logging_can_rx(unsigned bus,uint32_t id,bool ext,bool rtr,unsigned dlc,const uint8_t *data,uint64_t us){
    if(!logging_active()||bus<1||bus>3)return;
    uint8_t p[16]={0};vp_put32(p,id);p[4]=(uint8_t)dlc;p[5]=(ext?1:0)|(rtr?2:0);
    if(!rtr&&data)memcpy(p+8,data,dlc>8?8:dlc);
    logging_submit(us,VP_CAN_RX,(uint8_t)bus,0,p,sizeof(p));
}
static int32_t scaled(double v,double scale){
    double x=v*scale;
    if(!isfinite(x))return 0;
    if(x>INT32_MAX)return INT32_MAX;
    if(x<INT32_MIN)return INT32_MIN;
    return (int32_t)llround(x);
}
void logging_adc(unsigned ch,bool valid,double volts,uint64_t us){
    if(!logging_active())return;
    uint8_t p[4];valid=valid&&isfinite(volts);
    vp_put32(p,(uint32_t)(valid?scaled(volts,1e6):0));
    logging_submit(us,VP_ADC,(uint8_t)ch,valid?VP_FLAG_VALID:0,p,sizeof(p));
}
void logging_gps_speed(bool valid,double mph,uint64_t us){
    if(!logging_active())return;
    uint8_t p[4];valid=valid&&isfinite(mph);
    vp_put32(p,(uint32_t)(valid?scaled(mph,447.04):0)); // mm/s
    logging_submit(us,VP_GPS_SPEED,0,valid?VP_FLAG_VALID:0,p,sizeof(p));
}
void logging_gps_fix(bool valid,double lat,double lon,double hdop,unsigned sats,uint64_t us){
    if(!logging_active())return;
    uint8_t p[16]={0};valid=valid&&isfinite(lat)&&isfinite(lon);
    vp_put32(p,(uint32_t)(valid?scaled(lat,1e7):0));vp_put32(p+4,(uint32_t)(valid?scaled(lon,1e7):0));
    vp_put32(p+8,(uint32_t)(isfinite(hdop)?scaled(hdop,100):-1));p[12]=(uint8_t)(sats>255?255:sats);
    logging_submit(us,VP_GPS_FIX,0,valid?VP_FLAG_VALID:0,p,sizeof(p));
}
void logging_utc(uint64_t utc,uint64_t receive_us){
    if(!logging_active())return;
    uint8_t p[8];vp_put64(p,utc);
    // NMEA sentence receipt, not hardware PPS. Never change the monotonic clock.
    logging_submit(receive_us,VP_UTC,1,VP_FLAG_VALID|VP_FLAG_ESTIMATED,p,sizeof(p));
}
static bool inactive(log_state_t s){return s==IDLE||s==COMPLETE||s==FULL||s==FAILED;}

static void report(void){
    unsigned count,peak;uint32_t accepted,dropped,next,types[VP_TYPE_LIMIT],lost[VP_TYPE_LIMIT];
    uint32_t b,w,u,err,maxus,buses[3];uint64_t len,begin,end,sid;
    log_state_t s;sink_t sk;size_t cap;char name[64];
    portENTER_CRITICAL(&lock);
    s=state;sk=sink;sid=session;count=queue.count;peak=queue.peak;accepted=queue.accepted;dropped=queue.dropped;next=queue.next;
    memcpy(types,queue.admitted,sizeof(types));memcpy(lost,queue.lost,sizeof(lost));memcpy(buses,by_bus,sizeof(buses));
    len=bytes;b=blocks;w=written;u=unwritten;err=write_errors;maxus=max_write_us;begin=started_us;end=ended_us;cap=ram_cap;
    memcpy(name,path,sizeof(name));portEXIT_CRITICAL(&lock);
    if(!end)end=esp_timer_get_time();
    printf("LOG BENCH state=%s sink=%s sid=%016" PRIx64 " bytes=%" PRIu64
           " blocks=%" PRIu32 " accepted=%" PRIu32 " dropped=%" PRIu32 " next=%" PRIu32
           " written=%" PRIu32 " unwritten=%" PRIu32 " queue=%u peak=%u/%u errors=%" PRIu32
           " max_write_us=%" PRIu32 " elapsed_ms=%" PRIu64 " ram_cap=%u\n",
           states[s],sinks[sk],sid,len,b,accepted,dropped,next,w,u,count,peak,VP_QUEUE_CAPACITY,err,maxus,
           begin&&end>=begin?(end-begin)/1000:0,(unsigned)cap);
    printf("LOG CAN attempts 1=%" PRIu32 " 2=%" PRIu32 " 3=%" PRIu32 " types accepted/lost CAN=%" PRIu32 "/%" PRIu32
           " IMU=%" PRIu32 "/%" PRIu32 " ADC=%" PRIu32 "/%" PRIu32 " GPS=%" PRIu32 "/%" PRIu32 " UTC=%" PRIu32 "/%" PRIu32 "\n",
           buses[0],buses[1],buses[2],types[VP_CAN_RX],lost[VP_CAN_RX],types[VP_IMU_RAW],lost[VP_IMU_RAW],types[VP_ADC],lost[VP_ADC],
           types[VP_GPS_SPEED]+types[VP_GPS_FIX],lost[VP_GPS_SPEED]+lost[VP_GPS_FIX],types[VP_UTC],lost[VP_UTC]);
    if(name[0])printf("LOG file=%s\n",name);
    log_usb_report();
}
static bool request_start(sink_t requested){
    bool ok=false;
    portENTER_CRITICAL(&lock);
    // Explicit new start discards previous RAM capture. Never touches USB files.
    if(initialized&&inactive(state)){sink=requested;state=STARTING;ok=true;}
    portEXIT_CRITICAL(&lock);
    return ok;
}
bool logging_command(const char *cmd){
    if(strncmp(cmd,"log ",4))return false;
    if(!strcmp(cmd,"log status"))report();
    else if(!strcmp(cmd,"log start ram confirm")||!strcmp(cmd,"log start test confirm")||!strcmp(cmd,"log start usb confirm")){
        sink_t sk=strstr(cmd," ram ")?SINK_RAM:strstr(cmd," test ")?SINK_TEST:SINK_USB;
        if(sk==SINK_USB&&!log_usb_available())puts("ERR USB MSC unavailable; see logging guide");
        else puts(request_start(sk)?"OK LOG BENCH start requested; check log status":"ERR logger busy/unavailable");
    }else if(!strcmp(cmd,"log stop")){
        portENTER_CRITICAL(&lock);
        bool ok=state==ACTIVE;
        if(ok){atomic_store(&accepting,false);state=DRAINING;}
        portEXIT_CRITICAL(&lock);
        puts(ok?"OK LOG drain requested; wait for complete":"ERR log not active");
    }else if(!strcmp(cmd,"log dump")){
        portENTER_CRITICAL(&lock);
        bool ok=inactive(state)&&sink==SINK_RAM&&ram_len>0;
        if(ok){pre_dump_state=state;state=DUMPING;}
        portEXIT_CRITICAL(&lock);
        puts(ok?"OK LOG RAM dump requested; save monitor text":"ERR no stopped RAM capture");
    }else puts("ERR log status | log start ram/test/usb confirm | log stop | log dump");
    return true;
}

static void start_session(void){
    // Only writer owns storage or changes buffer addresses.
    free(ram);ram=NULL;ram_len=0;
    size_t cap=0;
    uint64_t sid=((uint64_t)esp_random()<<32)|esp_random();
    if(!sid)sid=1;
    char name[64]={0};
    bool ok=true;
    if(sink==SINK_RAM){
        cap=256u*1024u;
        ram=heap_caps_malloc(cap,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        if(!ram){
            cap=64u*1024u;
            if(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>=cap+48u*1024u)
                ram=heap_caps_malloc(cap,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
        }
        if(!ram){ok=false;cap=0;}
    }else if(sink==SINK_USB)ok=log_usb_open(sid,name,sizeof(name));
    uint64_t now=esp_timer_get_time();
    uint8_t p[16]={0};
    p[0]=0;p[1]=9;p[2]=0; // firmware major/minor/patch
    vp_put16(p+4,1000);p[6]=4;vp_put16(p+8,500); // IMU nominal ODR/ranges, not proof present
    vp_record_t meta;vp_record(&meta,now,VP_META,0,0,p,sizeof(p));
    portENTER_CRITICAL(&lock);
    vp_queue_reset(&queue);memset(by_bus,0,sizeof(by_bus));ram_cap=cap;
    session=sid;bytes=0;blocks=written=unwritten=write_errors=max_write_us=0;started_us=now;ended_us=0;
    memcpy(path,name,sizeof(path));
    if(ok){vp_queue_push(&queue,meta);state=ACTIVE;atomic_store(&accepting,true);}
    else{state=FAILED;write_errors=1;ended_us=now;}
    portEXIT_CRITICAL(&lock);
}
static bool emit_block(unsigned n,unsigned producer_count){
    size_t len=vp_block_seal(block,n,blocks,session);
    int64_t begin=esp_timer_get_time();
    bool full=(sink==SINK_RAM&&len>ram_cap-ram_len)||(sink==SINK_USB&&bytes+len>usb_limit);
    bool ok=!full;
    if(ok&&sink==SINK_RAM){memcpy(ram+ram_len,block,len);}
    else if(ok&&sink==SINK_USB)ok=log_usb_write(block,len);
    uint32_t elapsed=(uint32_t)(esp_timer_get_time()-begin);
    portENTER_CRITICAL(&lock);
    if(elapsed>max_write_us)max_write_us=elapsed;
    if(ok){if(sink==SINK_RAM)ram_len+=len;bytes+=len;blocks++;written+=producer_count;}
    else{
        atomic_store(&accepting,false);
        unwritten+=producer_count+queue.count;queue.count=0;
        if(!full)write_errors++;
        state=DRAINING; // keep start rejected until close completes
    }
    portEXIT_CRITICAL(&lock);
    if(!ok){
        bool closed=sink!=SINK_USB||log_usb_close();
        portENTER_CRITICAL(&lock);
        if(!closed)write_errors++;
        state=full&&closed?FULL:FAILED;ended_us=esp_timer_get_time();
        portEXIT_CRITICAL(&lock);
    }
    return ok;
}
static void dump_ram(void){
    // Finite capture, after stop. Console is deliberately not a live hot-path sink.
    printf("VPLOG BEGIN %016" PRIx64 " %u\n",session,(unsigned)ram_len);
    const char digits[]="0123456789abcdef";
    for(size_t off=0;off<ram_len;off+=64){
        char line[160];unsigned n=(unsigned)(ram_len-off<64?ram_len-off:64);
        int prefix=snprintf(line,sizeof(line),"VPLOG %08lx ",(unsigned long)off);
        for(unsigned i=0;i<n;i++){line[prefix+2*i]=digits[ram[off+i]>>4];line[prefix+2*i+1]=digits[ram[off+i]&15];}
        line[prefix+2*n]=0;puts(line);vTaskDelay(1);
    }
    printf("VPLOG END %016" PRIx64 "\n",session);
    portENTER_CRITICAL(&lock);
    state=pre_dump_state;
    portEXIT_CRITICAL(&lock);
}
static void writer_step(void){
    static unsigned n;static uint64_t first;
    {
        portENTER_CRITICAL(&lock);log_state_t s=state;portEXIT_CRITICAL(&lock);
        if(s==STARTING){n=0;start_session();}
        else if(s==DUMPING)dump_ram();
        else if(s==ACTIVE||s==DRAINING){
            for(;n<VP_BLOCK_RECORDS;){
                vp_record_t r;
                portENTER_CRITICAL(&lock);bool got=vp_queue_pop(&queue,&r);portEXIT_CRITICAL(&lock);
                if(!got)break;
                if(!n)first=esp_timer_get_time();
                memcpy(block+VP_BLOCK_HEADER+n*VP_RECORD_SIZE,r.bytes,VP_RECORD_SIZE);n++;
            }
            portENTER_CRITICAL(&lock);s=state;bool empty=queue.count==0;portEXIT_CRITICAL(&lock);
            if(n&&(n==VP_BLOCK_RECORDS||s==DRAINING||esp_timer_get_time()-first>=100000)){
                emit_block(n,n);n=0;
                // Re-snapshot next loop: a full batch can leave more queued.
                return;
            }
            if(s==DRAINING&&empty&&!n){
                // End record discloses queue drops, even trailing gaps; end not counted in producer accepted.
                uint8_t p[16]={0};vp_record_t r;
                portENTER_CRITICAL(&lock);
                vp_put32(p,queue.accepted);vp_put32(p+4,queue.dropped);vp_put32(p+8,queue.next);
                uint32_t next=queue.next;
                portEXIT_CRITICAL(&lock);
                vp_record(&r,esp_timer_get_time(),VP_END,0,0,p,sizeof(p));vp_put32(r.bytes+8,next);
                memcpy(block+VP_BLOCK_HEADER,r.bytes,VP_RECORD_SIZE);
                if(emit_block(1,0)){
                    bool closed=sink!=SINK_USB||log_usb_close();
                    portENTER_CRITICAL(&lock); // terminal marker excluded from producer count
                    if(!closed)write_errors++;
                    ended_us=esp_timer_get_time();state=closed?COMPLETE:FAILED;portEXIT_CRITICAL(&lock);
                }
            }
        }
    }
}
static void writer(void *arg){(void)arg;for(;;){writer_step();vTaskDelay(1);}}
void logging_init(void){
    initialized=xTaskCreatePinnedToCore(writer,"log_writer",4096,NULL,2,NULL,0)==pdPASS;
    if(initialized)log_usb_init();
    else puts("ERR logger task allocation failed; CAN remains available");
}
