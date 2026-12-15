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

/* Separate journal preserves the native CAN v1 record and rollback compatibility. */
#define MCP_BASE 0x1300
#define MCP_MAGIC 0x43464737u
typedef struct {uint32_t magic,version;uint64_t seq;uint32_t rate[2],crc;} mcp_record_t;
_Static_assert(sizeof(mcp_record_t)<=SLOT,"MCP settings record too large");
static i2c_master_dev_handle_t mcp_dev;
static uint64_t mcp_seq;
static bool mcp_ready;
static bool mcp_valid(const mcp_record_t *r){return r->magic==MCP_MAGIC&&r->version==1&&settings_rate_valid(r->rate[0])&&settings_rate_valid(r->rate[1])&&r->crc==crc32(r,offsetof(mcp_record_t,crc));}
static bool mcp_blank(const mcp_record_t *r){const uint8_t *p=(const uint8_t*)r;bool z=true,f=true;for(size_t i=0;i<sizeof(*r);i++){z&=p[i]==0;f&=p[i]==255;}return z||f;}
static esp_err_t mcp_read(unsigned slot,mcp_record_t *r){uint16_t a=MCP_BASE+slot*SLOT;uint8_t addr[]={a>>8,a&255};return i2c_master_transmit_receive(mcp_dev,addr,2,(uint8_t*)r,sizeof(*r),100);}
esp_err_t settings_save_mcp(const unsigned rates[2]){
 if(!mcp_ready)return ESP_ERR_INVALID_STATE;
 if(!rates||!settings_rate_valid(rates[0])||!settings_rate_valid(rates[1]))return ESP_ERR_INVALID_ARG;
 mcp_record_t r;memset(&r,0,sizeof(r));r.magic=MCP_MAGIC;r.version=1;r.seq=mcp_seq+1;r.rate[0]=rates[0];r.rate[1]=rates[1];r.crc=crc32(&r,offsetof(mcp_record_t,crc));
 uint16_t a=MCP_BASE+(r.seq&1)*SLOT;uint8_t buf[2+sizeof(r)];buf[0]=a>>8;buf[1]=a&255;memcpy(buf+2,&r,sizeof(r));
 esp_err_t e=i2c_master_transmit(mcp_dev,buf,sizeof(buf),100);if(e!=ESP_OK)return e;
 mcp_record_t check;e=mcp_read(r.seq&1,&check);if(e!=ESP_OK)return e;
 if(!mcp_valid(&check)||memcmp(&r,&check,offsetof(mcp_record_t,crc)))return ESP_FAIL;
 mcp_seq=r.seq;return ESP_OK;
}
esp_err_t settings_load_mcp(i2c_master_bus_handle_t bus,unsigned rates[2]){
 if(!rates)return ESP_ERR_INVALID_ARG;
 rates[0]=rates[1]=500;mcp_ready=false;
 i2c_device_config_t cfg={.dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=0x50,.scl_speed_hz=100000};
 esp_err_t e=i2c_master_bus_add_device(bus,&cfg,&mcp_dev);if(e!=ESP_OK)return e;
 mcp_record_t a,b;e=mcp_read(0,&a);if(e!=ESP_OK)return e;e=mcp_read(1,&b);if(e!=ESP_OK)return e;
 bool av=mcp_valid(&a),bv=mcp_valid(&b);
 if(!av&&!bv){if(!mcp_blank(&a)||!mcp_blank(&b))return ESP_ERR_INVALID_CRC;mcp_seq=0;mcp_ready=true;e=settings_save_mcp(rates);if(e!=ESP_OK)mcp_ready=false;return e;}
 const mcp_record_t *r=av&&(!bv||a.seq>=b.seq)?&a:&b;mcp_seq=r->seq;rates[0]=r->rate[0];rates[1]=r->rate[1];mcp_ready=true;return ESP_OK;
}

/* Independent timing journal; older firmware ignores these slots. */
#define TIMING_BASE 0x1400
#define TIMING_MAGIC 0x54494d36u
typedef struct {uint32_t magic,version;uint64_t seq;uint32_t profile,sjw,crc;} timing_record_t;
static uint64_t timing_seq;
static bool timing_ready;
static bool timing_valid(const timing_record_t *r){
 return r->magic==TIMING_MAGIC&&r->version==1&&(r->profile==0||r->profile==75||r->profile==85||r->profile==875)&&r->sjw<=4&&r->crc==crc32(r,offsetof(timing_record_t,crc));
}
static bool timing_blank(const timing_record_t *r){const uint8_t *p=(const uint8_t*)r;bool z=true,f=true;for(size_t i=0;i<sizeof(*r);i++){z&=p[i]==0;f&=p[i]==255;}return z||f;}
static esp_err_t timing_read(unsigned slot,timing_record_t *r){uint16_t a=TIMING_BASE+slot*SLOT;uint8_t addr[]={a>>8,a&255};return i2c_master_transmit_receive(dev,addr,2,(uint8_t*)r,sizeof(*r),100);}
esp_err_t settings_save_timing(unsigned profile,unsigned sjw){
 if(!timing_ready)return ESP_ERR_INVALID_STATE;
 timing_record_t r;memset(&r,0,sizeof(r));r.magic=TIMING_MAGIC;r.version=1;r.seq=timing_seq+1;r.profile=profile;r.sjw=sjw;r.crc=crc32(&r,offsetof(timing_record_t,crc));
 if(!timing_valid(&r))return ESP_ERR_INVALID_ARG;
 uint16_t a=TIMING_BASE+(r.seq&1)*SLOT;uint8_t buf[2+sizeof(r)];buf[0]=a>>8;buf[1]=a&255;memcpy(buf+2,&r,sizeof(r));
 esp_err_t e=i2c_master_transmit(dev,buf,sizeof(buf),100);if(e!=ESP_OK)return e;
 timing_record_t check;e=timing_read(r.seq&1,&check);if(e!=ESP_OK)return e;
 if(!timing_valid(&check)||memcmp(&r,&check,offsetof(timing_record_t,crc)))return ESP_FAIL;
 timing_seq=r.seq;return ESP_OK;
}
esp_err_t settings_load_timing(unsigned *profile,unsigned *sjw){
 *profile=0;*sjw=0;timing_ready=false;if(!ready)return ESP_ERR_INVALID_STATE;
 timing_record_t a,b;esp_err_t e=timing_read(0,&a);if(e!=ESP_OK)return e;e=timing_read(1,&b);if(e!=ESP_OK)return e;
 bool av=timing_valid(&a),bv=timing_valid(&b);
 if(!av&&!bv){if(!timing_blank(&a)||!timing_blank(&b))return ESP_ERR_INVALID_CRC;timing_seq=0;timing_ready=true;e=settings_save_timing(0,0);if(e!=ESP_OK)timing_ready=false;return e;}
 const timing_record_t *r=av&&(!bv||a.seq>=b.seq)?&a:&b;timing_seq=r->seq;*profile=r->profile;*sjw=r->sjw;timing_ready=true;return ESP_OK;
}
