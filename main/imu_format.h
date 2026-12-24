#pragma once
#include <stdbool.h>
#include <stdint.h>
enum { IMU_PACKET_SIZE=16, IMU_ODR_HZ=1000, IMU_PERIOD_US=1000 };
typedef struct {
    int16_t accel[3],gyro[3];
    int8_t temperature;
    uint16_t delta_us;
    uint8_t header;
} imu_sample_t;
// ICM-42688-P FIFO packet 3 (16-bit accel/gyro with temperature and ODR timestamp).
bool imu_decode(const uint8_t packet[IMU_PACKET_SIZE],imu_sample_t *sample);
void imu_payload(const imu_sample_t *s,uint8_t data[16]);
// Host timestamp estimated from FIFO count, not a PPS-synchronized timestamp.
uint64_t imu_estimated_us(uint64_t anchor,unsigned count,unsigned index);
