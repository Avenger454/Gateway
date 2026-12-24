#include "log_format.h"
#include <string.h>
void vp_put16(uint8_t *p,uint16_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
void vp_put32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));}
void vp_put64(uint8_t *p,uint64_t v){for(unsigned i=0;i<8;i++)p[i]=(uint8_t)(v>>(8*i));}
uint16_t vp_get16(const uint8_t *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
uint32_t vp_get32(const uint8_t *p){uint32_t v=0;for(unsigned i=0;i<4;i++)v|=(uint32_t)p[i]<<(8*i);return v;}
uint64_t vp_get64(const uint8_t *p){uint64_t v=0;for(unsigned i=0;i<8;i++)v|=(uint64_t)p[i]<<(8*i);return v;}
uint32_t vp_crc32(const uint8_t *p,size_t n){
    uint32_t c=UINT32_MAX;
    for(size_t i=0;i<n;i++){c^=p[i];for(unsigned b=0;b<8;b++)c=(c>>1)^(0xedb88320u & (0u-(c&1u)));}
    return c^UINT32_MAX;
}
bool vp_record(vp_record_t *r,uint64_t us,uint8_t type,uint8_t source,uint8_t flags,const uint8_t *payload,uint8_t n){
    if(!r||!type||type>=VP_TYPE_LIMIT||n>VP_PAYLOAD_SIZE||(n&&!payload))return false;
    memset(r,0,sizeof(*r));vp_put64(r->bytes,us);
    r->bytes[12]=type;r->bytes[13]=source;r->bytes[14]=flags|VP_FLAG_BENCH;r->bytes[15]=n;
    if(n)memcpy(r->bytes+16,payload,n);
    return true;
}
size_t vp_block_seal(uint8_t *b,unsigned n,uint32_t index,uint64_t session){
    if(!b||!n||n>VP_BLOCK_RECORDS)return 0;
    size_t payload=n*VP_RECORD_SIZE;
    memcpy(b,"VPB1",4);vp_put16(b+4,1);vp_put16(b+6,VP_RECORD_SIZE);
    vp_put32(b+8,n);vp_put32(b+12,index);vp_put64(b+16,session);
    vp_put32(b+24,vp_crc32(b+VP_BLOCK_HEADER,payload));
    vp_put32(b+28,vp_crc32(b,28));
    return VP_BLOCK_HEADER+payload;
}
bool vp_block_validate(const uint8_t *b,size_t n){
    if(!b||n<VP_BLOCK_HEADER||memcmp(b,"VPB1",4)||vp_get16(b+4)!=1||vp_get16(b+6)!=VP_RECORD_SIZE)return false;
    unsigned count=vp_get32(b+8);
    if(!count||count>VP_BLOCK_RECORDS||n!=VP_BLOCK_HEADER+count*VP_RECORD_SIZE)return false;
    if(vp_crc32(b,28)!=vp_get32(b+28)||vp_crc32(b+VP_BLOCK_HEADER,n-VP_BLOCK_HEADER)!=vp_get32(b+24))return false;
    for(unsigned i=0;i<count;i++){
        const uint8_t *r=b+VP_BLOCK_HEADER+i*VP_RECORD_SIZE;
        if(!r[12]||r[12]>=VP_TYPE_LIMIT||r[15]>VP_PAYLOAD_SIZE||!(r[14]&VP_FLAG_BENCH))return false;
    }
    return true;
}
void vp_queue_reset(vp_queue_t *q){
    q->head=q->count=q->peak=q->next=q->accepted=q->dropped=0;
    memset(q->admitted,0,sizeof(q->admitted));memset(q->lost,0,sizeof(q->lost));
}
bool vp_queue_push(vp_queue_t *q,vp_record_t r){
    unsigned type=r.bytes[12];
    if(!type||type>=VP_TYPE_LIMIT)return false;
    vp_put32(r.bytes+8,q->next++);
    if(q->count==VP_QUEUE_CAPACITY){q->dropped++;q->lost[type]++;return false;}
    q->slots[(q->head+q->count)%VP_QUEUE_CAPACITY]=r;
    q->count++;q->accepted++;q->admitted[type]++;
    if(q->count>q->peak)q->peak=q->count;
    return true;
}
bool vp_queue_pop(vp_queue_t *q,vp_record_t *r){
    if(!q->count)return false;
    *r=q->slots[q->head];q->head=(q->head+1)%VP_QUEUE_CAPACITY;q->count--;return true;
}
