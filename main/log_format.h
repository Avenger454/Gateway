#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// On-disk protocol version 1. All integers are little endian; no C struct ABI.
enum { VP_RECORD_SIZE=32, VP_PAYLOAD_SIZE=16, VP_BLOCK_HEADER=32,
       VP_BLOCK_SIZE=4096, VP_BLOCK_RECORDS=(VP_BLOCK_SIZE-VP_BLOCK_HEADER)/VP_RECORD_SIZE };
enum { VP_META=1, VP_CAN_RX, VP_IMU_RAW, VP_ADC, VP_GPS_SPEED, VP_GPS_FIX,
       VP_UTC, VP_IMU_EVENT, VP_END, VP_TYPE_LIMIT };
enum { VP_FLAG_BENCH=0x80, VP_FLAG_VALID=1, VP_FLAG_ESTIMATED=2 };
typedef struct { uint8_t bytes[VP_RECORD_SIZE]; } vp_record_t;
void vp_put16(uint8_t *p, uint16_t value);
void vp_put32(uint8_t *p, uint32_t value);
void vp_put64(uint8_t *p, uint64_t value);
uint16_t vp_get16(const uint8_t *p);
uint32_t vp_get32(const uint8_t *p);
uint64_t vp_get64(const uint8_t *p);
uint32_t vp_crc32(const uint8_t *data, size_t n);
bool vp_record(vp_record_t *r, uint64_t us, uint8_t type, uint8_t source,
               uint8_t flags, const uint8_t *payload, uint8_t n);
// block payload must already contain n complete records at offset VP_BLOCK_HEADER.
size_t vp_block_seal(uint8_t *block, unsigned n, uint32_t index, uint64_t session);
bool vp_block_validate(const uint8_t *block, size_t n);

// Caller owns synchronization; sequence is consumed even on a full queue.
// A rejected record never overwrites an admitted record.
enum { VP_QUEUE_CAPACITY=512 };
typedef struct {
    vp_record_t slots[VP_QUEUE_CAPACITY];
    unsigned head, count, peak;
    uint32_t next, accepted, dropped;
    uint32_t admitted[VP_TYPE_LIMIT], lost[VP_TYPE_LIMIT];
} vp_queue_t;
void vp_queue_reset(vp_queue_t *q);
bool vp_queue_push(vp_queue_t *q, vp_record_t record);
bool vp_queue_pop(vp_queue_t *q, vp_record_t *record);
