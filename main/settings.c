#include "settings.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define BASE 0x1200
#define SLOT 128
#define MAGIC 0x43464735u
typedef struct {uint32_t magic,version;uint64_t seq;uint32_t rate,crc;} record_t;
_Static_assert(sizeof(record_t)<=SLOT,"settings record too large");
static i2c_master_dev_handle_t dev;
static uint64_t seq;
static bool ready;
bool settings_rate_valid(unsigned rate){return rate==125||rate==250||rate==500||rate==1000;}
static uint32_t crc32(const void *p,size_t n){const uint8_t *b=p;uint32_t c=~0u;while(n--){c^=*b++;for(int i=0;i<8;i++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
static bool valid(const record_t *r){return r->magic==MAGIC&&r->version==1&&settings_rate_valid(r->rate)&&r->crc==crc32(r,offsetof(record_t,crc));}
static bool blank(const record_t *r){const uint8_t *p=(const uint8_t*)r;bool z=true,f=true;for(size_t i=0;i<sizeof(*r);i++){z&=p[i]==0;f&=p[i]==255;}return z||f;}
static esp_err_t read_slot(unsigned slot,record_t *r){uint16_t a=BASE+slot*SLOT;uint8_t addr[]={a>>8,a&255};return i2c_master_transmit_receive(dev,addr,2,(uint8_t*)r,sizeof(*r),100);}
esp_err_t settings_save(unsigned rate){
 if(!ready)return ESP_ERR_INVALID_STATE;
 if(!settings_rate_valid(rate))return ESP_ERR_INVALID_ARG;
 record_t r={0};r.magic=MAGIC;r.version=1;r.seq=seq+1;r.rate=rate;r.crc=crc32(&r,offsetof(record_t,crc));
 uint16_t a=BASE+(r.seq&1)*SLOT;uint8_t buf[2+sizeof(r)];buf[0]=a>>8;buf[1]=a&255;memcpy(buf+2,&r,sizeof(r));
 esp_err_t e=i2c_master_transmit(dev,buf,sizeof(buf),100);if(e!=ESP_OK)return e;
 record_t check;e=read_slot(r.seq&1,&check);if(e!=ESP_OK)return e;
 if(!valid(&check)||memcmp(&r,&check,offsetof(record_t,crc)))return ESP_FAIL;
 seq=r.seq;return ESP_OK;
}
esp_err_t settings_load(i2c_master_bus_handle_t bus,unsigned *rate){
 if(!rate)return ESP_ERR_INVALID_ARG;
 *rate=500;ready=false;
 i2c_device_config_t cfg={.dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=0x50,.scl_speed_hz=100000};
 esp_err_t e=i2c_master_bus_add_device(bus,&cfg,&dev);if(e!=ESP_OK)return e;
 record_t a,b;e=read_slot(0,&a);if(e!=ESP_OK)return e;e=read_slot(1,&b);if(e!=ESP_OK)return e;
 bool av=valid(&a),bv=valid(&b);
 if(!av&&!bv){if(!blank(&a)||!blank(&b))return ESP_ERR_INVALID_CRC;seq=0;ready=true;e=settings_save(500);if(e!=ESP_OK)ready=false;return e;}
 const record_t *r=av&&(!bv||a.seq>=b.seq)?&a:&b;seq=r->seq;*rate=r->rate;ready=true;return ESP_OK;
}
