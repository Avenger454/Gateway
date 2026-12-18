"""Exercise the MCP receive loop with scripted SPI and INT responses.
Run with python tests/mcp_receive.py [--qemu].
"""
from pathlib import Path
import subprocess
import sys
import tempfile

main = Path(__file__).resolve().parents[1] / "main"
src = (main / "can_mcp.c").read_text()
schedule_default = next(line for line in src.splitlines() if line.startswith("static bool adaptive_poll"))
types = src[src.index("typedef struct {"):src.index("static channel_t channels")]
flags = src[src.index("static bool rx_flags"):src.index("static void poll_channel")]
start = src.index("uint8_t f=0;", src.index("static void poll_channel"))
loop = src[start:src.index("if(rx_queue[active])", start)]
schedule = src[src.index("const char *can_mcp_schedule("):src.index("void can_mcp_report_all(")]
code = r"""
#include "can_bench.h"
#define ESP_OK 0
#define IRQ 0
#define esp_timer_get_time() 123
TYPES
static channel_t C;
static bench_t bench[2];
static channel_t channels[2];
DEFAULT_POLICY
static unsigned first_channel,active_passes,extra_passes,productive_passes;
static int test_step=-1;
static unsigned active,status_reads[1],paired_reads[1],irq_mismatch[1],rx_count[1][2];
static bool prefer_rx1[1],alternate_buffers,irq_high;
static bool poll_canintf;
static unsigned canintf_reads[1],canintf_ff[1],status_commands;
typedef struct {unsigned id,extended,remote,dlc,timestamp_us;uint8_t data[8];} can_mcp_frame_t;
static unsigned reads,checks,status_index,zeros;
static unsigned overflow0[1],overflow1[1],eflg_reads,fail_at,writes;
static uint8_t eflg[3],written;
static bool write_fail;
static int modify(uint8_t a,uint8_t mask,uint8_t value){
 writes++;written=mask;return write_fail||a!=0x2d||value!=0;
}
static uint8_t status[10],irq_flags;
static int gpio_get_level(unsigned pin){return irq_high;}
static int transfer(uint8_t *tx,uint8_t *rx,unsigned n){status_commands++;rx[1]=status[status_index++];return 0;}
static int read_regs(uint8_t a,uint8_t *v,unsigned n){
 if(a==0x2d){*v=eflg[eflg_reads++%3];return eflg_reads==fail_at;}
 checks++;*v=poll_canintf?status[status_index++]:irq_flags;return a!=0x2c||n!=1;
}
static int read_rx(unsigned b,uint8_t *r){
 memset(r,0,14);
 if(reads++>=zeros){
  r[1]=0x64;r[2]=0x20;r[5]=8;r[6]=b;
  r[10]=0xa5;r[11]=0x5a;r[12]=0xc3;r[13]=0x3c;
 }
 return 0;
}
FLAGS
static unsigned visits,order,traffic;
static void poll_channel(void){
 order=order*10+active+1;
 if(traffic&(1u<<visits))channels[active].frames++;
 visits++;
}
#define puts(...) ((void)0)
#define printf(...) ((void)0)
SCHEDULE
static void poll(void){
LOOP
}}
static void run(bool capture,bool high,unsigned flags,unsigned zero_count,uint8_t first,uint8_t second){
 bench_reset(bench,capture);
 memset(&C,0,sizeof(C));
 reads=checks=status_index=0;
 irq_high=high;irq_flags=flags;zeros=zero_count;
 status[0]=first;status[1]=second;
 poll();
}
#define CHECK(x) do{if(!(x))return __LINE__;}while(0)
int main(void){
 CHECK(adaptive_poll);
 can_mcp_set_schedule(false);
 CHECK(!adaptive_poll);
 active=1;traffic=15;
 can_mcp_poll();
 CHECK(order==12 && active==1 && first_channel==1 && !extra_passes);
 can_mcp_set_schedule(true);
 visits=order=0;traffic=0;
 can_mcp_poll();
 CHECK(order==21 && first_channel==0 && !extra_passes);
 visits=order=0;traffic=15;
 can_mcp_poll();
 CHECK(order==1212 && active==1 && extra_passes==1 && productive_passes==1);
 visits=order=0;traffic=2;
 can_mcp_poll();
 CHECK(order==2121 && active_passes==3 && extra_passes==2 && productive_passes==1);
 visits=order=0;test_step=0;
 can_mcp_poll();
 CHECK(order==1 && active==1 && first_channel==0);
 test_step=-1;active=0;
 bench[1].enabled=true;
 can_mcp_set_schedule(false);
 CHECK(adaptive_poll);
 bench[1].enabled=false;
 status[2]=0x40;
 run(true,false,0,0,0x40,0x40);
 CHECK(reads==2 && status_index==2);
 bench_reset(bench,false);
 can_mcp_set_schedule(false);
 CHECK(!adaptive_poll);
 run(true,false,0,0,0x40,0x40);
 CHECK(reads==3 && status_index==4);
 status[2]=0;
 run(true,true,0,0,0xc7,0);
 CHECK(!reads && C.validation.irq_rejected==1);
 CHECK(bench->rejects_saved==1 && !bench->saved && !bench->bad);
 CHECK(bench->rejects[0].status==0xc7 && bench->rejects[0].pending==3);
 CHECK(!bench->rejects[0].have_prev && !bench->rejects[0].have_next);
 CHECK(bench->rejects[0].int_before_status && bench->rejects[0].int_after_flags);
 run(true,true,1,0,0xc7,0);
 CHECK(reads==1 && bench->rejects_saved==1 && bench->rejects[0].buffer==1);
 CHECK(bench->rejects[0].pending==2 && bench->rejects[0].flags==1);
 CHECK(bench->rejects[0].have_prev && bench->rejects[0].prev_seq==0);
 CHECK(bench->rejects[0].expected==1 && bench->rejects[0].us==123);
 run(false,true,1,0,0xc7,0);
 CHECK(!bench->rejects_saved);
 CHECK(reads==1 && C.frames==1 && checks==2 && C.validation.irq_rejected==1);
 run(true,true,0xff,0,0x40,0);
 CHECK(!reads && C.validation.flag_errors==1);
 CHECK(!bench->rejects_saved);
 run(true,false,1,1,0x40,0x40);
 CHECK(reads==2 && C.frames==1 && bench->unique==1 && bench->bad==1);
 CHECK(C.validation.zero_rejected==1 && C.validation.zero_recovered==1);
 CHECK(bench->samples[0].follow_status==0x40 && bench->samples[0].have_frame);
 run(true,false,1,2,0x40,0x40);
 CHECK(reads==2 && C.validation.zero_rejected==2 && !C.frames && !C.validation.zero_recovered);
 run(false,false,1,1,0x40,0x40);
 CHECK(C.frames==2 && C.validation.zero_pending==1 && !C.validation.zero_rejected);
 run(false,false,0,1,0x40,0);
 CHECK(C.frames==1 && !C.validation.zero_pending);
 run(true,false,2,1,0xc0,0);
 CHECK(C.frames==2 && !C.validation.zero_rejected && bench->unique==1);
 run(true,false,0,0,0xc0,0);
 CHECK(reads==2 && !checks && bench->unique==2);
 CHECK(status_commands && !canintf_reads[0]);
 poll_canintf=true;
 status_commands=status_reads[0]=0;
 run(true,false,0,0,0xc0,0);
 CHECK(!reads && checks==1);
 run(true,false,0,0,0x82,0);
 CHECK(reads==1 && bench->seen[0]==2);
 run(true,false,0,0,0x43,0);
 CHECK(reads==2 && bench->unique==2 && checks==2);
 run(true,false,0,0,0xff,0);
 CHECK(!reads && canintf_ff[0]==1 && !C.suspect.rx_status_ff);
 run(true,true,0,0,1,0);
 CHECK(!reads && C.validation.irq_rejected==1 && bench->rejects[0].status==1);
 status[2]=1; // selection, verification and fresh selection after zero
 run(true,false,0,1,1,1);
 CHECK(reads==2 && C.validation.zero_recovered==1 && bench->unique==1);
 CHECK(bench->samples[0].follow_status==1 && bench->samples[0].rx.status==1);
 CHECK(!status_commands && status_reads[0]==canintf_reads[0]);
 bench_reset(bench,true);
 eflg[0]=0xc0;eflg[1]=0x40;eflg[2]=0x80;
 check_overflow(1234);
 CHECK(eflg_reads==3 && writes==1 && written==0x40);
 CHECK(overflow0[0]==1 && !overflow1[0] && C.overruns==1);
 CHECK(bench->overflow[0].after_ok && bench->overflow[0].after==0x80);
 eflg[1]=0xff;
 check_overflow(1235);
 CHECK(eflg_reads==5 && writes==1 && C.suspect.overflow_unconfirmed==1);
 CHECK(!bench->overflow[1].mask && !bench->overflow[1].after_ok);
 eflg_reads=0;eflg[1]=0x80;fail_at=3;
 check_overflow(1236);
 CHECK(!bench->overflow[2].after_ok && bench->overflow[2].clear_ok);
 CHECK(overflow1[0]==1 && written==0x80);
 write_fail=true;
 check_overflow(1237);
 CHECK(eflg_reads==5 && !bench->overflow[3].clear_ok && C.overruns==2);
 write_fail=false;fail_at=0;eflg_reads=0;
 for(int i=0;i<4;i++)check_overflow(1240+i);
 CHECK(eflg_reads==12 && bench->overflow_samples==8);
 check_overflow(1250);
 CHECK(eflg_reads==14 && bench->overflow_omitted==1);
 bench_reset(bench,false);eflg_reads=0;
 check_overflow(1251);
 CHECK(eflg_reads==2 && bench->overflow_samples==0);
 return 0;
}
#ifdef EMULATED
__asm__(".section .init,\"ax\"\n.global _start\n_start:\nli sp,0x81000000\ncall finish\n.previous");
void finish(void){
 unsigned line=main();
 *(volatile unsigned *)0x100000=line?(line<<16)|0x3333:0x5555;
 for(;;){}
}
#endif
"""
with tempfile.TemporaryDirectory() as folder:
    test = Path(folder) / "test.c"
    exe = Path(folder) / "test.exe"
    test.write_text(code.replace("DEFAULT_POLICY", schedule_default)
                    .replace("TYPES", types).replace("FLAGS", flags)
                    .replace("SCHEDULE", schedule).replace("LOOP", loop))
    compiler, runner = ["cc"], []
    if "--qemu" in sys.argv:
        compiler = ["riscv32-esp-elf-gcc", "-DEMULATED", "-march=rv32im", "-mabi=ilp32",
                    "-mno-relax", "-nostartfiles", "-Wl,-Ttext-segment=0x80000000",
                    "-Wl,--section-start=.init=0x80000000", "-Wl,-Ttext=0x80001000"]
        runner = ["qemu-system-riscv32", "-machine", "virt", "-bios", "none",
                  "-nographic", "-kernel"]
    subprocess.run([*compiler, "-O1", "-I", str(main), str(test), "-o", str(exe)], check=True)
    subprocess.run([*runner, str(exe)], check=True, timeout=90)
    print("MCP receive checks passed")
