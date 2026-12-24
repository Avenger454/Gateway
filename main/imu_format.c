#include "imu_format.h"
#include "log_format.h"
static uint16_t be16(const uint8_t *b){return (uint16_t)(((uint16_t)b[0]<<8)|b[1]);}
static int16_t signed16(uint16_t v){return (int16_t)(v>32767?(int32_t)v-65536:v);}
bool imu_decode(const uint8_t p[IMU_PACKET_SIZE],imu_sample_t *out){
    if(!p||!out||(p[0]&0xfc)!=0x68)return false; // packet 3, ODR timestamp, no message/hires
    imu_sample_t s={0};s.header=p[0];
    for(unsigned i=0;i<3;i++){
        s.accel[i]=signed16(be16(p+1+2*i));s.gyro[i]=signed16(be16(p+7+2*i));
        if(s.accel[i]==INT16_MIN||s.gyro[i]==INT16_MIN)return false;
    }
    if(p[13]==0x80)return false; // invalid temperature sentinel
    s.temperature=(int8_t)(p[13]>127?(int)p[13]-256:p[13]);
    s.delta_us=be16(p+14);
    *out=s;return true;
}
void imu_payload(const imu_sample_t *s,uint8_t p[16]){
    for(unsigned i=0;i<3;i++){vp_put16(p+2*i,(uint16_t)s->accel[i]);vp_put16(p+6+2*i,(uint16_t)s->gyro[i]);}
    vp_put16(p+12,s->delta_us);p[14]=(uint8_t)s->temperature;p[15]=s->header;
}
uint64_t imu_estimated_us(uint64_t anchor,unsigned count,unsigned index){
    if(index>=count)return anchor;
    uint64_t age=(uint64_t)(count-index-1)*IMU_PERIOD_US;
    return anchor>=age?anchor-age:0;
}
