#include "log_format.h"
#include "imu_format.h"
#include "gps.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void feed(gps_t *g,const char *body,int64_t now){
    unsigned checksum=0;
    for(const char *p=body;*p;p++)checksum^=(unsigned char)*p;
    char line[160];int n=snprintf(line,sizeof(line),"$%s*%02X\r\n",body,checksum);
    assert(n>0&&n<(int)sizeof(line));gps_feed(g,(const uint8_t *)line,(size_t)n,now);
}
int main(void){
    assert(vp_crc32((const uint8_t *)"123456789",9)==0xcbf43926);
    vp_record_t r;uint8_t p[]={1,2,3,4};
    assert(vp_record(&r,UINT64_C(0x123456789abcdef0),VP_CAN_RX,2,0,p,sizeof(p)));
    assert(vp_get64(r.bytes)==UINT64_C(0x123456789abcdef0));
    assert(r.bytes[14]==VP_FLAG_BENCH&&r.bytes[15]==4&&r.bytes[20]==0);
    assert(!vp_record(&r,1,VP_CAN_RX,1,0,p,17));
    static vp_queue_t q;vp_queue_reset(&q);
    for(unsigned i=0;i<VP_QUEUE_CAPACITY;i++)assert(vp_queue_push(&q,r));
    assert(!vp_queue_push(&q,r)&&q.dropped==1&&q.peak==VP_QUEUE_CAPACITY&&q.lost[VP_CAN_RX]==1);
    vp_record_t got;assert(vp_queue_pop(&q,&got)&&vp_get32(got.bytes+8)==0);
    assert(vp_queue_push(&q,r));
    for(unsigned i=1;i<VP_QUEUE_CAPACITY;i++){assert(vp_queue_pop(&q,&got));assert(vp_get32(got.bytes+8)==i);}
    assert(vp_queue_pop(&q,&got)&&vp_get32(got.bytes+8)==VP_QUEUE_CAPACITY+1);
    assert(!vp_queue_pop(&q,&got)&&q.accepted==VP_QUEUE_CAPACITY+1);
    uint8_t b[VP_BLOCK_SIZE]={0};
    memcpy(b+VP_BLOCK_HEADER,got.bytes,VP_RECORD_SIZE);
    size_t n=vp_block_seal(b,1,4,1234);
    assert(n==64&&vp_block_validate(b,n));
    assert(!vp_block_validate(b,n-1));
    b[12]^=1;assert(!vp_block_validate(b,n));b[12]^=1;
    b[45]^=1;assert(!vp_block_validate(b,n));b[45]^=1;assert(vp_block_validate(b,n));
    // One sensor sample: X=+8192 (1g), Y=-8192, Z=0, gyro X=+256, Y=-256.
    uint8_t packet[]={0x68,0x20,0x00,0xe0,0x00,0,0,1,0,0xff,0,0,0,0x10,3,0xe8};
    imu_sample_t s;
    assert(imu_decode(packet,&s)&&s.accel[0]==8192&&s.accel[1]==-8192&&s.gyro[0]==256&&s.gyro[1]==-256&&s.delta_us==1000);
    uint8_t sample[16];imu_payload(&s,sample);
    assert(vp_get16(sample)==8192&&vp_get16(sample+12)==1000&&sample[15]==0x68);
    packet[0]=0x80;assert(!imu_decode(packet,&s));packet[0]=0x68;
    packet[1]=0x80;packet[2]=0;assert(!imu_decode(packet,&s));
    assert(imu_estimated_us(10000,3,0)==8000&&imu_estimated_us(10000,3,2)==10000&&imu_estimated_us(5,3,0)==0);
    gps_t gps={0};
    feed(&gps,"GPRMC,120000.123,A,4250.0,N,07355.0,W,10.0,0.0,291200,,,A",10000);
    assert(gps.utc_valid&&gps.rmc_valid&&gps.utc_unix_us==UINT64_C(978091200123000));
    feed(&gps,"GPRMC,235959.9999999,A,4250.0,N,07355.0,W,0.0,0.0,290224,,,A",20000);
    assert(gps.utc_valid&&gps.utc_unix_us==UINT64_C(1709251199999999));
    feed(&gps,"GPRMC,235959,A,4250.0,N,07355.0,W,0.0,0.0,290223,,,A",30000);
    assert(!gps.utc_valid&&gps.rmc_valid);
    feed(&gps,"GPRMC,120000,V,4250.0,N,07355.0,W,0.0,0.0,241226,,,A",40000);
    assert(!gps.utc_valid&&!gps.rmc_valid);
    feed(&gps,"GPRMC,240000,A,4250.0,N,07355.0,W,0.0,0.0,241226,,,A",50000);
    assert(!gps.utc_valid);
    puts("PASS log framing, CRC, bounded queue/gaps, IMU packet and UTC validation");
    return 0;
}
