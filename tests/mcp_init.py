"""Run with python tests/mcp_init.py [--qemu]. Requires cc or ESP RISC-V GCC and QEMU."""
from pathlib import Path
import subprocess
import sys
import tempfile

source = (Path(__file__).resolve().parents[1] / "main/can_mcp.c").read_text()


def section(start, end):
    pos = source.index(start)
    return source[pos:source.index(end, pos)]


# Compile the driver routines unchanged against a minimal SPI register model.
mock = r"""
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
typedef int esp_err_t;
enum {ESP_OK, ESP_ERR_INVALID_STATE, ESP_ERR_INVALID_RESPONSE, ESP_ERR_TIMEOUT};
#define printf(...) ((void)0)
#define vTaskDelay(...) ((void)0)
#define esp_timer_get_time() 1
static unsigned active, rates[]={500,500}, resets[2];
static bool soft, transport_ok=true;
static struct {bool ready; unsigned last_tick,last_frames,frames,sw_fail,sw_pass,hw_fail,hw_pass;} channels[2];
#define C channels[active]
static unsigned fault_reg, fault_value, failures;
static uint8_t regs[2][256];
static int setup_transport(void){return transport_ok?0:ESP_ERR_INVALID_STATE;}
static int transfer(const uint8_t *tx,uint8_t *rx,unsigned n){
 resets[active]++;
 regs[active][0x0e]=0x80;
 return 0;
}
static int wr(uint8_t a,uint8_t v){regs[active][a]=v;return 0;}
static int modify(uint8_t a,uint8_t mask,uint8_t v){return wr(0x0e,v);}
static int read_regs(uint8_t a,uint8_t *out,unsigned n){
 for(unsigned i=0;i<n;i++)out[i]=regs[active][a+i];
 if(a==0x60)out[0]|=2;
 if(active==0 && a==fault_reg && resets[0]<=failures){
  if(fault_value==256)return ESP_ERR_TIMEOUT;
  out[0]=fault_value;
 }
 return 0;
}
"""

tests = r"""
static int trial(unsigned reg,unsigned value,unsigned count,unsigned expected,int error){
 fault_reg=reg;fault_value=value;failures=count;
 resets[0]=resets[1]=0;
 active=1;
 return can_mcp_init()==error && active==1 && resets[0]==expected &&
        resets[1]==1 && channels[1].ready && channels[0].ready==(error==0);
}
#define CHECK(expr) do {if(!(expr))return __LINE__;}while(0)
int main(void){
 CHECK(trial(0,0,0,1,0));
 CHECK(trial(0x60,0,1,2,0));
 CHECK(trial(0x70,0xff,2,3,0));
 CHECK(trial(0x60,0,3,3,ESP_ERR_INVALID_RESPONSE));
 CHECK(trial(0x60,0x60,3,3,ESP_ERR_INVALID_RESPONSE));
 CHECK(trial(0x60,0xff,3,3,ESP_ERR_INVALID_RESPONSE));
 CHECK(trial(0x70,0,3,3,ESP_ERR_INVALID_RESPONSE));
 CHECK(trial(0x2b,0,3,3,ESP_ERR_INVALID_RESPONSE));
 CHECK(trial(0x2b,256,3,3,ESP_ERR_TIMEOUT));
 CHECK(trial(0x2a,0x55,3,3,ESP_ERR_INVALID_RESPONSE));
 CHECK(trial(0x60,0x6d,3,1,0));
 CHECK(trial(0x70,0x6d,3,1,0));
 transport_ok=false;
 CHECK(can_mcp_init()==ESP_ERR_INVALID_STATE && !channels[0].ready && !channels[1].ready);
 return 0;
}
#ifdef EMULATED
// QEMU virt test finisher returns a failing line number to the host.
__asm__(".section .init,\"ax\"\n.global _start\n_start:\n"
        "li sp,0x81000000\ncall finish\n.previous");
void finish(void){
 unsigned line=main();
 *(volatile unsigned *)0x100000=line?(line<<16)|0x3333:0x5555;
 for(;;){}
}
#endif
"""

with tempfile.TemporaryDirectory() as folder:
    code = Path(folder) / "test.c"
    binary = Path(folder) / "test.exe"
    code.write_text(mock + section("#define TRY(", "esp_err_t can_mcp_deselect_second")
                    + section("static esp_err_t attempt(", "static esp_err_t release_transport") + tests)
    compiler, runner = ["cc"], []
    if "--qemu" in sys.argv:
        compiler = ["riscv32-esp-elf-gcc", "-DEMULATED", "-march=rv32im", "-mabi=ilp32",
                    "-mno-relax", "-nostdlib", "-Wl,-Ttext-segment=0x80000000",
                    "-Wl,--section-start=.init=0x80000000", "-Wl,-Ttext=0x80001000"]
        runner = ["qemu-system-riscv32", "-machine", "virt", "-bios", "none",
                  "-nographic", "-kernel"]
    subprocess.run([*compiler, "-O1", str(code), "-o", str(binary)], check=True)
    subprocess.run([*runner, str(binary)], check=True, timeout=90)
    print("MCP initialization checks passed")
