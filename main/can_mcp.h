#pragma once
#include <stdbool.h>
#include "esp_err.h"
esp_err_t can_mcp_init(void);
void can_mcp_poll(void);
const char *can_mcp_schedule(void);
void can_mcp_set_schedule(bool adaptive);
const char *can_mcp_poll_source(void);
void can_mcp_set_poll_source(bool direct);
void can_mcp_report(void);
void can_mcp_regs(void);
void can_mcp_set_log(bool enabled);

void can_mcp_test(void);
void can_mcp_raw(void);
void can_mcp_pins(void);
void can_mcp_gpio_test(void);

void can_mcp_select(bool software);
void can_mcp_repeat(void);

esp_err_t can_mcp_deselect_second(void);
void can_mcp_patterns(bool reverse);
void can_mcp_delay(unsigned us);

void can_mcp_channel(unsigned channel);
void can_mcp_report_all(void);

esp_err_t can_mcp_set_rates(unsigned rate2,unsigned rate3);

void can_mcp_tick(void);

void can_mcp_speed(unsigned khz);

#include <stdint.h>
typedef struct {uint32_t id; bool extended,remote; uint8_t dlc,data[8]; int64_t timestamp_us;} can_mcp_frame_t;
esp_err_t can_mcp_queues_init(void);
bool can_mcp_receive(unsigned channel,can_mcp_frame_t *frame);

void can_mcp_bench(bool enabled);
void can_mcp_dump(unsigned channel,unsigned expected);
void can_mcp_clear_stats(void);

void can_mcp_buffer_policy(bool alternate);
