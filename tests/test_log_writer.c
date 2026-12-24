// Exercise real writer state transitions with a single-threaded fake clock,
// heap, task creation and storage. Not an RTOS scheduling or USB hardware test.
#include <assert.h>
#include "../main/logging.c"
static bool storage_ok=true,close_ok=true,opened;
static size_t stored;
void log_usb_init(void){}
bool log_usb_available(void){return true;}
bool log_usb_open(uint64_t sid,char *out,size_t n){(void)sid;snprintf(out,n,"/fake");stored=0;opened=true;return true;}
bool log_usb_write(const uint8_t *data,size_t n){assert(opened);assert(vp_block_validate(data,n));if(!storage_ok)return false;stored+=n;return true;}
bool log_usb_close(void){opened=false;return close_ok;}
void log_usb_report(void){}
static void stop_and_drain(void){
 assert(logging_command("log stop"));
 for(unsigned i=0;i<100&&state==DRAINING;i++){test_clock+=1000;writer_step();}
 assert(state!=DRAINING);
}
int main(void){
 test_clock=1000000;logging_init();assert(!logging_active()&&initialized);
 assert(logging_command("log start ram confirm"));writer_step();assert(state==ACTIVE&&logging_active());
 assert(!request_start(SINK_USB));uint8_t d[8]={0};
 // Old samples from before session start cannot leak into this session.
 logging_can_rx(1,0x321,false,false,8,d,999999);
 assert(queue.accepted==1);
 for(unsigned i=0;i<VP_QUEUE_CAPACITY+10;i++)logging_can_rx(2,0x321,false,false,8,d,test_clock+i);
 assert(queue.accepted==VP_QUEUE_CAPACITY&&queue.dropped==11);
 stop_and_drain();assert(state==COMPLETE&&!logging_active()&&written==VP_QUEUE_CAPACITY&&unwritten==0);
 size_t off=0;unsigned n=0;
 while(off<ram_len){
   unsigned count=vp_get32(ram+off+8);size_t len=VP_BLOCK_HEADER+count*VP_RECORD_SIZE;
   assert(vp_block_validate(ram+off,len));off+=len;n+=count;
 }
 assert(n==VP_QUEUE_CAPACITY+1);
 const uint8_t *end=ram+ram_len-VP_RECORD_SIZE;
 assert(end[12]==VP_END&&vp_get32(end+20)==11&&vp_get32(end+8)==VP_QUEUE_CAPACITY+11);
 // Simulate finite RAM full: retained valid prefix, fail-stop no overwrite.
 assert(request_start(SINK_RAM));writer_step();ram_cap=64;
 writer_step();test_clock+=100001;writer_step();assert(ram_len==64);
 logging_can_rx(2,1,false,false,8,d,test_clock);
 writer_step();test_clock+=100001;writer_step();
 assert(state==FULL&&!logging_active()&&ram_len==64&&unwritten==1);
 // USB write failure reports unpersisted records and closes the sink.
 assert(request_start(SINK_USB));writer_step();storage_ok=false;
 writer_step();test_clock+=100001;writer_step();
 assert(state==FAILED&&write_errors==1&&unwritten==1&&!opened&&!logging_active());
 // Test sink exercises full writer path and produces no persistent storage.
 assert(request_start(SINK_TEST));writer_step();stop_and_drain();
 assert(state==COMPLETE&&written==1&&bytes==128&&!ram);
 puts("PASS actual logger task-step state transitions, overflow, terminal loss counters, full and USB write failure (fake storage)");
 return 0;
}
