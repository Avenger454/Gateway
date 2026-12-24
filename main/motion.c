#include "motion.h"
#include "sdkconfig.h"
#include <stdio.h>
#include <string.h>
#ifdef CONFIG_FIREBIRD_IMU_SPI
#include "imu_format.h"
#include "logging.h"
#include "driver/spi_master.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <inttypes.h>
#include <stdatomic.h>

#define IMU_HOST SPI3_HOST
#define IMU_CLK_HZ 2000000
#define MAX_PACKETS 3
// Bank 0 registers, DS-000347 rev 1.7.
enum { DEVICE_CONFIG=0x11, FIFO_CONFIG=0x16, INT_STATUS=0x2d, FIFO_COUNT=0x2e,
       FIFO_DATA=0x30, SIGNAL_PATH_RESET=0x4b, INTF_CONFIG0=0x4c,
       PWR_MGMT0=0x4e, GYRO_CONFIG0=0x4f, ACCEL_CONFIG0=0x50,
       TMST_CONFIG=0x54, FIFO_CONFIG1=0x5f, FIFO_LOST_PKT=0x6c,
       WHO_AM_I=0x75 };
typedef struct {
    uint32_t samples,invalid,spi_errors,full_events,lost,flushes,max_service_us;
    uint64_t first_us,last_us;
    imu_sample_t last;
    uint8_t who;
    bool running,requested,starting,failed;
} motion_status_t;
static portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
static motion_status_t status;
static _Atomic bool run_requested;
static spi_device_handle_t dev;
static bool bus_initialized;
static uint16_t lost_prev;
static _Alignas(4) uint8_t tx[4+MAX_PACKETS*IMU_PACKET_SIZE],rx[sizeof(tx)];

static bool valid_pins(void){
    const int pins[]={CONFIG_FIREBIRD_IMU_SCK,CONFIG_FIREBIRD_IMU_MOSI,CONFIG_FIREBIRD_IMU_MISO,CONFIG_FIREBIRD_IMU_CS};
    // Only the proposed, otherwise unused GPIOs; no strapping, native USB, UART,
    // onboard flash/PSRAM, I2C or existing CAN pins. Explicit menuconfig opt-in.
    for(unsigned i=0;i<4;i++){
        if(pins[i]!=6&&pins[i]!=7&&pins[i]!=21&&pins[i]!=39)return false;
        for(unsigned j=0;j<i;j++)if(pins[i]==pins[j])return false;
    }
    return true;
}
static esp_err_t transfer(uint8_t reg,uint8_t *dst,const uint8_t *src,unsigned n){
    if(!n||n>MAX_PACKETS*IMU_PACKET_SIZE)return ESP_ERR_INVALID_ARG;
    memset(tx,0,n+1);tx[0]=reg|(dst?0x80:0);
    if(src)memcpy(tx+1,src,n);
    spi_transaction_t t={.length=(n+1)*8,.tx_buffer=tx,.rx_buffer=rx};
    esp_err_t e=spi_device_polling_transmit(dev,&t);
    if(e==ESP_OK&&dst)memcpy(dst,rx+1,n);
    return e;
}
static esp_err_t read_reg(uint8_t r,uint8_t *p,unsigned n){return transfer(r,p,NULL,n);}
static esp_err_t write_reg(uint8_t r,uint8_t v){return transfer(r,NULL,&v,1);}
static bool verify(uint8_t r,uint8_t value,uint8_t mask){
    uint8_t got=0;
    return write_reg(r,value)==ESP_OK&&read_reg(r,&got,1)==ESP_OK&&(got&mask)==(value&mask);
}
static void wait_ms(unsigned n){vTaskDelay(pdMS_TO_TICKS(n)+1);}
static void event(uint8_t code,uint32_t value,uint64_t now){
    uint8_t p[8]={code};vp_put32(p+4,value);logging_submit(now,VP_IMU_EVENT,1,0,p,sizeof(p));
}
static esp_err_t setup(void){
    if(!valid_pins())return ESP_ERR_INVALID_ARG;
    spi_bus_config_t bus={.mosi_io_num=CONFIG_FIREBIRD_IMU_MOSI,.miso_io_num=CONFIG_FIREBIRD_IMU_MISO,
        .sclk_io_num=CONFIG_FIREBIRD_IMU_SCK,.quadwp_io_num=-1,.quadhd_io_num=-1,.max_transfer_sz=sizeof(tx)};
    // <=49-byte transactions fit the SPI peripheral FIFO, avoiding DMA bounce allocation.
    esp_err_t e=spi_bus_initialize(IMU_HOST,&bus,SPI_DMA_DISABLED);
    if(e!=ESP_OK)return e;
    bus_initialized=true;
    spi_device_interface_config_t cfg={.clock_speed_hz=IMU_CLK_HZ,.mode=0,
        .spics_io_num=CONFIG_FIREBIRD_IMU_CS,.queue_size=1};
    if((e=spi_bus_add_device(IMU_HOST,&cfg,&dev))!=ESP_OK)return e;
    uint8_t who=0;
    if((e=read_reg(WHO_AM_I,&who,1))!=ESP_OK)return e;
    portENTER_CRITICAL(&lock);status.who=who;portEXIT_CRITICAL(&lock);
    if(who!=0x47)return ESP_ERR_NOT_SUPPORTED; // no writes to another chip
    if((e=write_reg(DEVICE_CONFIG,1))!=ESP_OK)return e;
    wait_ms(10);
    if(read_reg(WHO_AM_I,&who,1)!=ESP_OK||who!=0x47)return ESP_ERR_INVALID_RESPONSE;
    // FIFO byte count and sensor data big endian. Disable I2C after SPI identification.
    if(!verify(FIFO_CONFIG,0,0xc0)||!verify(INTF_CONFIG0,0x33,0x73)||
       !verify(GYRO_CONFIG0,0x46,0xef)||!verify(ACCEL_CONFIG0,0x46,0xef)||
       !verify(TMST_CONFIG,0x25,0x1f)||!verify(FIFO_CONFIG1,0x47,0x7f))return ESP_ERR_INVALID_RESPONSE;
    // Gyroscope +/-500 dps, accelerometer +/-4g, both 1 kHz low-noise.
    if((e=write_reg(PWR_MGMT0,0x0f))!=ESP_OK)return e;
    // Gyro startup ≥45 ms, then flush startup samples and enable streaming.
    wait_ms(60);
    if((e=write_reg(SIGNAL_PATH_RESET,0x02))!=ESP_OK)return e;
    wait_ms(2);
    if(!verify(FIFO_CONFIG,0x40,0xc0))return ESP_ERR_INVALID_RESPONSE;
    lost_prev=0;
    uint8_t lost[2];
    if(read_reg(FIFO_LOST_PKT,lost,2)==ESP_OK)lost_prev=(uint16_t)(lost[0]|((uint16_t)lost[1]<<8));
    return ESP_OK;
}
static void cleanup(void){
    if(dev){spi_bus_remove_device(dev);dev=NULL;}
    if(bus_initialized){spi_bus_free(IMU_HOST);bus_initialized=false;}
}
static void spi_error(uint64_t now){
    portENTER_CRITICAL(&lock);status.spi_errors++;portEXIT_CRITICAL(&lock);
    event(1,0,now);
}
static bool flush(uint64_t now){
    portENTER_CRITICAL(&lock);status.flushes++;portEXIT_CRITICAL(&lock);
    event(3,0,now);
    return write_reg(SIGNAL_PATH_RESET,0x02)==ESP_OK;
}
static void lost_count(uint64_t now){
    uint8_t lost[2];
    if(read_reg(FIFO_LOST_PKT,lost,2)!=ESP_OK){spi_error(now);return;}
    uint16_t next=(uint16_t)(lost[0]|((uint16_t)lost[1]<<8));
    uint16_t delta=(uint16_t)(next-lost_prev);lost_prev=next;
    if(delta){portENTER_CRITICAL(&lock);status.lost+=delta;portEXIT_CRITICAL(&lock);event(2,delta,now);}
}
static bool service(uint64_t *previous){
    uint8_t flags,raw_count[2];uint64_t now=esp_timer_get_time();
    if(*previous){
        uint64_t delay=now-*previous;portENTER_CRITICAL(&lock);
        if(delay>status.max_service_us)status.max_service_us=(uint32_t)delay;
        portEXIT_CRITICAL(&lock);
    }
    *previous=now;
    if(read_reg(INT_STATUS,&flags,1)!=ESP_OK||read_reg(FIFO_COUNT,raw_count,2)!=ESP_OK){spi_error(now);return false;}
    uint64_t anchor=esp_timer_get_time();
    unsigned count=((unsigned)raw_count[0]<<8)|raw_count[1];
    if((flags&2)||count>=2048){
        portENTER_CRITICAL(&lock);status.full_events++;portEXIT_CRITICAL(&lock);
        lost_count(now);
        return flush(now); // discontinuity explicit; don't present retained old packets as current
    }
    // Any residual partial packet stays in FIFO until complete.
    unsigned packets=count/IMU_PACKET_SIZE;
    uint8_t fifo[MAX_PACKETS*IMU_PACKET_SIZE];
    unsigned budget=packets>24?24:packets;
    for(unsigned i=0;i<budget;){
        unsigned n=budget-i;if(n>MAX_PACKETS)n=MAX_PACKETS;
        if(read_reg(FIFO_DATA,fifo,n*IMU_PACKET_SIZE)!=ESP_OK){spi_error(now);return flush(now);}
        for(unsigned j=0;j<n;j++){
            imu_sample_t s;
            if(!imu_decode(fifo+j*IMU_PACKET_SIZE,&s)){
                portENTER_CRITICAL(&lock);status.invalid++;portEXIT_CRITICAL(&lock);
                event(4,fifo[j*IMU_PACKET_SIZE],anchor);
                // A malformed header can imply lost packet alignment. Reset FIFO.
                return flush(now);
            }
            uint64_t t=imu_estimated_us(anchor,packets,i+j);
            uint8_t payload[16];imu_payload(&s,payload);
            logging_submit(t,VP_IMU_RAW,1,VP_FLAG_VALID|VP_FLAG_ESTIMATED,payload,sizeof(payload));
            portENTER_CRITICAL(&lock);
            if(!status.samples)status.first_us=t;
            status.samples++;status.last=s;status.last_us=t;
            portEXIT_CRITICAL(&lock);
        }
        i+=n;
    }
    return true;
}
static void motion_task(void *arg){
    (void)arg;
    esp_err_t e=setup();
    portENTER_CRITICAL(&lock);status.starting=false;status.running=e==ESP_OK;status.failed=e!=ESP_OK;portEXIT_CRITICAL(&lock);
    if(e==ESP_OK){
        event(5,0,esp_timer_get_time());
        uint64_t previous=0,last_lost=0;unsigned consecutive=0;
        while(atomic_load(&run_requested)){
            if(service(&previous))consecutive=0;
            else if(++consecutive>=3){spi_error(esp_timer_get_time());e=ESP_FAIL;break;}
            uint64_t now=esp_timer_get_time();
            if(now-last_lost>=1000000){lost_count(now);last_lost=now;}
            wait_ms(4);
        }
        write_reg(FIFO_CONFIG,0);write_reg(PWR_MGMT0,0);
    }
    cleanup();
    event(e==ESP_OK?6:7,(uint32_t)e,esp_timer_get_time());
    atomic_store(&run_requested,false);
    portENTER_CRITICAL(&lock);status.running=false;status.starting=false;status.requested=false;status.failed=e!=ESP_OK;portEXIT_CRITICAL(&lock);
    vTaskDelete(NULL);
}
void motion_report(void){
    motion_status_t s;
    portENTER_CRITICAL(&lock);s=status;portEXIT_CRITICAL(&lock);
    double hz=s.samples>1&&s.last_us>s.first_us?(s.samples-1)*1e6/(s.last_us-s.first_us):0;
    printf("IMU ICM-42688-P requested=%d starting=%d running=%d failed=%d who=0x%02x samples=%" PRIu32
        " avg_hz=%.1f invalid=%" PRIu32 " SPI_errors=%" PRIu32 " FIFO_full=%" PRIu32 " lost=%" PRIu32 " flush=%" PRIu32 " max_service_us=%" PRIu32 "\n",
        s.requested,s.starting,s.running,s.failed,s.who,s.samples,hz,s.invalid,s.spi_errors,s.full_events,s.lost,s.flushes,s.max_service_us);
    if(s.samples)printf("IMU uncalibrated sensor axes g=%.4f,%.4f,%.4f dps=%.3f,%.3f,%.3f last_delta_us=%u age_ms=%" PRIu64 "\n",
        s.last.accel[0]/8192.,s.last.accel[1]/8192.,s.last.accel[2]/8192.,
        s.last.gyro[0]/65.536,s.last.gyro[1]/65.536,s.last.gyro[2]/65.536,s.last.delta_us,
        ((uint64_t)esp_timer_get_time()-s.last_us)/1000);
}
bool motion_command(const char *cmd){
    if(strncmp(cmd,"imu ",4))return false;
    if(!strcmp(cmd,"imu status"))motion_report();
    else if(!strcmp(cmd,"imu start confirm")){
        portENTER_CRITICAL(&lock);
        bool ok=!status.requested;
        if(ok){memset(&status,0,sizeof(status));status.starting=status.requested=true;atomic_store(&run_requested,true);}
        portEXIT_CRITICAL(&lock);
        if(!ok){puts("ERR IMU already starting/running");return true;}
        if(xTaskCreatePinnedToCore(motion_task,"imu_fifo",4096,NULL,6,NULL,0)!=pdPASS){
            atomic_store(&run_requested,false);portENTER_CRITICAL(&lock);
            status.requested=status.starting=false;status.failed=true;portEXIT_CRITICAL(&lock);puts("ERR IMU task allocation");
        }else puts("OK IMU start requested; check imu status");
    }else if(!strcmp(cmd,"imu stop")){atomic_store(&run_requested,false);puts("OK IMU stop requested");}
    else puts("ERR imu status | imu start confirm | imu stop");
    return true;
}
#else
void motion_report(void){puts("IMU disabled; verify breakout and enable Firebird motion SPI in menuconfig");}
bool motion_command(const char *cmd){
    if(strncmp(cmd,"imu ",4))return false;
    motion_report();return true;
}
#endif
