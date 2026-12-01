#include "trips.h"
#include <stddef.h>
#include <string.h>
#define BASE 0x1100
#define SLOT 128
#define MAGIC 0x54524950u
typedef struct {uint32_t magic,version;uint64_t seq;trips_t trips;uint32_t crc;} record_t;
_Static_assert(sizeof(record_t)<=SLOT,"trip record too large");
static i2c_master_dev_handle_t dev;
static uint64_t seq;
static bool ready;
static uint32_t crc32(const void *p,size_t n){
 const uint8_t *b=p;uint32_t c=~0u;
 while(n--){c^=*b++;for(int i=0;i<8;i++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;
}
static bool valid(const record_t *r){return r->magic==MAGIC&&r->version==1&&r->crc==crc32(r,offsetof(record_t,crc));}
static esp_err_t read_slot(unsigned slot,record_t *r){
 uint16_t a=BASE+slot*SLOT;uint8_t addr[]={a>>8,a&255};
 return i2c_master_transmit_receive(dev,addr,2,(uint8_t*)r,sizeof(*r),100);
}
esp_err_t trips_init(i2c_master_bus_handle_t bus){
 ready=false;
 esp_err_t e=i2c_master_probe(bus,0x50,100);if(e!=ESP_OK)return e;
 i2c_device_config_t cfg={.dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=0x50,.scl_speed_hz=100000};
 return i2c_master_bus_add_device(bus,&cfg,&dev);
}
esp_err_t trips_save(const trips_t *t){
 if(!ready)return ESP_ERR_INVALID_STATE;
 if(!t)return ESP_ERR_INVALID_ARG;
 record_t r;memset(&r,0,sizeof(r));r.magic=MAGIC;r.version=1;r.seq=seq+1;r.trips=*t;r.crc=crc32(&r,offsetof(record_t,crc));
 uint16_t a=BASE+(r.seq&1)*SLOT;uint8_t buf[2+sizeof(r)];buf[0]=a>>8;buf[1]=a&255;memcpy(buf+2,&r,sizeof(r));
 esp_err_t e=i2c_master_transmit(dev,buf,sizeof(buf),100);if(e!=ESP_OK)return e;
 record_t check;e=read_slot(r.seq&1,&check);if(e!=ESP_OK)return e;
 if(!valid(&check)||memcmp(&r,&check,offsetof(record_t,crc)))return ESP_FAIL;
 seq=r.seq;return ESP_OK;
}
esp_err_t trips_load(trips_t *t,const totals_t *current){
 if(!dev)return ESP_ERR_INVALID_STATE;
 if(!t||!current)return ESP_ERR_INVALID_ARG;
 ready=false;record_t a,b;esp_err_t e=read_slot(0,&a);if(e!=ESP_OK)return e;
 e=read_slot(1,&b);if(e!=ESP_OK)return e;
 bool av=valid(&a),bv=valid(&b);
 if(!av&&!bv){
  // Only initialize uniformly blank slots; preserve evidence of corruption.
  const uint8_t *p=(const uint8_t*)&a,*q=(const uint8_t*)&b;
  bool az=true,af=true,bz=true,bf=true;
  for(size_t i=0;i<sizeof(a);i++){az&=p[i]==0;af&=p[i]==255;bz&=q[i]==0;bf&=q[i]==255;}
  if(!(az||af)||!(bz||bf))return ESP_ERR_INVALID_CRC;
  t->baseline[0]=t->baseline[1]=*current;seq=0;ready=true;
  e=trips_save(t);if(e!=ESP_OK)ready=false;return e;
 }
 const record_t *r=av&&(!bv||a.seq>=b.seq)?&a:&b;
 *t=r->trips;seq=r->seq;ready=true;return ESP_OK;
}
esp_err_t trips_reset(trips_t *t,unsigned index,const totals_t *current){
 if(!t||!current||index>1)return ESP_ERR_INVALID_ARG;
 trips_t next=*t;next.baseline[index]=*current;
 esp_err_t e=trips_save(&next);if(e==ESP_OK)*t=next;return e;
}
static uint64_t diff(uint64_t a,uint64_t b){return a>=b?a-b:0;}
totals_t trips_value(const trips_t *t,unsigned index,const totals_t *current){
 totals_t out={0};if(!t||!current||index>1)return out;
 const totals_t *b=&t->baseline[index];
 out.distance_mm=diff(current->distance_mm,b->distance_mm);
 out.fuel_ul=diff(current->fuel_ul,b->fuel_ul);
 out.engine_ms=diff(current->engine_ms,b->engine_ms);return out;
}

esp_err_t trips_recover(trips_t *t,const totals_t *current){
 if(!dev||!t||!current)return ESP_ERR_INVALID_STATE;
 // Re-read both slots; never overwrite a valid record or proceed on I/O failure.
 record_t a,b;esp_err_t e=read_slot(0,&a);if(e!=ESP_OK)return e;
 e=read_slot(1,&b);if(e!=ESP_OK)return e;
 if(valid(&a)||valid(&b))return ESP_ERR_INVALID_STATE;
 trips_t next={0};next.baseline[0]=next.baseline[1]=*current;
 seq=0;ready=true;
 e=trips_save(&next);if(e!=ESP_OK){ready=false;return e;}
 *t=next;
 e=trips_save(&next);
 if(e!=ESP_OK){ready=false;return e;}
 return ESP_OK;
}
