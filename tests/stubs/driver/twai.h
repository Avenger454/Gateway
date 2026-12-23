#pragma once
#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#define TWAI_MODE_LISTEN_ONLY 0
#define TWAI_MODE_NO_ACK 1
#define TWAI_STATE_RUNNING 1
#define TWAI_ALERT_TX_SUCCESS 1u
#define TWAI_ALERT_TX_FAILED 2u
#define TWAI_ALERT_BUS_OFF 4u
typedef struct{int mode,tx_queue_len,rx_queue_len,tx_io,rx_io;uint32_t alerts_enabled;}twai_general_config_t;
typedef struct{unsigned brp,tseg_1,tseg_2,sjw;int triple_sampling;}twai_timing_config_t;
typedef struct{int unused;}twai_filter_config_t;
typedef struct{unsigned extd,rtr,ss;uint32_t identifier;uint8_t data_length_code,data[8];}twai_message_t;
typedef struct{uint32_t msgs_to_rx,rx_missed_count,rx_overrun_count,bus_error_count,rx_error_counter,tx_error_counter;int state;}twai_status_info_t;
#define TWAI_GENERAL_CONFIG_DEFAULT(a,b,c) ((twai_general_config_t){.tx_io=(a),.rx_io=(b),.mode=(c)})
#define TWAI_TIMING_CONFIG_125KBITS() {8,11,4,2,0}
#define TWAI_TIMING_CONFIG_250KBITS() {8,11,4,2,0}
#define TWAI_TIMING_CONFIG_500KBITS() {8,11,4,2,0}
#define TWAI_TIMING_CONFIG_1MBITS() {8,11,4,2,0}
#define TWAI_FILTER_CONFIG_ACCEPT_ALL() {0}
static bool fake_installed,fake_running,fake_fail_install,fake_fail_tx;
static int fake_mode;
static unsigned fake_tx;
static uint32_t fake_alert;
static twai_message_t fake_last;
static inline esp_err_t twai_driver_install(const twai_general_config_t*g,const twai_timing_config_t*t,const twai_filter_config_t*f){
 (void)t;(void)f;assert(!fake_installed&&g->tx_queue_len==0);
 if(fake_fail_install){fake_fail_install=false;return ESP_FAIL;}
 fake_installed=true;fake_mode=g->mode;return ESP_OK;
}
static inline esp_err_t twai_start(void){assert(fake_installed);fake_running=true;return ESP_OK;}
static inline esp_err_t twai_stop(void){assert(fake_installed);fake_running=false;return ESP_OK;}
static inline esp_err_t twai_driver_uninstall(void){assert(fake_installed&&!fake_running);fake_installed=false;return ESP_OK;}
static inline esp_err_t twai_get_status_info(twai_status_info_t*s){*s=(twai_status_info_t){.state=TWAI_STATE_RUNNING};return ESP_OK;}
static inline esp_err_t twai_read_alerts(uint32_t*a,int ticks){(void)ticks;*a=fake_alert;fake_alert=0;return ESP_OK;}
static inline esp_err_t twai_receive(twai_message_t*m,int ticks){(void)m;(void)ticks;return ESP_FAIL;}
static inline esp_err_t twai_transmit(const twai_message_t*m,int ticks){
 (void)ticks;assert(fake_running&&fake_mode==TWAI_MODE_NO_ACK&&m->ss&&!m->extd&&!m->rtr);
 if(fake_fail_tx)return ESP_FAIL;
 fake_last=*m;fake_tx++;return ESP_OK;
}
