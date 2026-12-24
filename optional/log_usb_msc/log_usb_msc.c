// Experimental, isolated bench USB host storage. Default build excludes this
// component entirely, including managed USB MSC dependencies.
#include "log_usb.h"
#include "sdkconfig.h"
#if !defined(CONFIG_ESP_CONSOLE_UART_DEFAULT) || defined(CONFIG_ESP_CONSOLE_SECONDARY_USB_SERIAL_JTAG) || defined(CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG) || defined(CONFIG_ESP_CONSOLE_USB_CDC)
#error "Firebird MSC needs UART0-only console; disable native USB console and secondary USB Serial/JTAG"
#endif
#include "esp_err.h"
#include "esp_intr_alloc.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usb/usb_host.h"
#include "usb/msc_host.h"
#include "usb/msc_host_vfs.h"
#include <stdatomic.h>
#include <stdio.h>
#include <inttypes.h>
#include <fcntl.h>
#include <unistd.h>

// Single directly connected FAT drive. USB daemon handles library events;
// MSC driver owns its client events; logger writer alone mounts/writes/closes.
static _Atomic unsigned address;
static _Atomic bool ready,disconnected,failed,mounted;
static _Atomic unsigned errors;
static msc_host_device_handle_t device;
static msc_host_vfs_handle_t vfs;
static int fd=-1;
static int64_t last_sync;
static void msc_event(const msc_host_event_t *e,void *arg){
    (void)arg;
    if(e->event==MSC_DEVICE_CONNECTED)atomic_store(&address,e->device.address);
    else if(e->event==MSC_DEVICE_DISCONNECTED){
        atomic_store(&disconnected,true);
        atomic_store(&address,0);
    }
}
static void host_task(void *arg){
    (void)arg;
    const usb_host_config_t hc={.intr_flags=ESP_INTR_FLAG_LEVEL1};
    esp_err_t result=usb_host_install(&hc);
    if(result==ESP_OK){
        const msc_host_driver_config_t mc={.create_backround_task=true,.task_priority=5,.stack_size=4096,.callback=msc_event};
        result=msc_host_install(&mc);
        if(result==ESP_OK){
            atomic_store(&ready,true);
            for(;;){
                uint32_t flags=0;
                esp_err_t e=usb_host_lib_handle_events(portMAX_DELAY,&flags);
                if(e!=ESP_OK){atomic_fetch_add(&errors,1);atomic_store(&failed,true);atomic_store(&ready,false);break;}
            }
            // Unexpected host error: require reboot; do not unmount a file from this task.
        }else usb_host_uninstall();
    }
    atomic_store(&failed,true);atomic_fetch_add(&errors,1);vTaskDelete(NULL);
}
void log_usb_init(void){
    if(xTaskCreatePinnedToCore(host_task,"usb_host",4096,NULL,5,NULL,0)!=pdPASS){atomic_store(&failed,true);atomic_fetch_add(&errors,1);}
}
bool log_usb_available(void){return atomic_load(&ready)&&atomic_load(&address)!=0&&!atomic_load(&failed);}
void log_usb_report(void){
    printf("LOG USB MSC ready=%d address=%u mounted=%d removed=%d failed=%d errors=%u\n",
        atomic_load(&ready),atomic_load(&address),atomic_load(&mounted),atomic_load(&disconnected),atomic_load(&failed),atomic_load(&errors));
}
bool log_usb_close(void){
    bool ok=!atomic_load(&disconnected);
    if(fd>=0){
        if(fsync(fd)!=0)ok=false;
        if(close(fd)!=0)ok=false;
        fd=-1;
    }
    if(vfs){
        if(msc_host_vfs_unregister(vfs)!=ESP_OK){ok=false;atomic_store(&failed,true);}
        else vfs=NULL;
    }
    if(device&&!vfs){
        if(msc_host_uninstall_device(device)!=ESP_OK){ok=false;atomic_store(&failed,true);}
        else device=NULL;
    }
    atomic_store(&mounted,vfs!=NULL);
    if(!ok)atomic_fetch_add(&errors,1);
    return ok;
}
bool log_usb_open(uint64_t session,char *path,size_t size){
    if(!log_usb_available()||fd>=0||device||vfs)return false;
    atomic_store(&disconnected,false);
    unsigned a=atomic_load(&address);
    if(!a||msc_host_install_device((uint8_t)a,&device)!=ESP_OK){device=NULL;atomic_fetch_add(&errors,1);return false;}
    const esp_vfs_fat_mount_config_t cfg={.format_if_mount_failed=false,.max_files=1,.allocation_unit_size=0};
    if(msc_host_vfs_register(device,"/usb",&cfg,&vfs)!=ESP_OK){vfs=NULL;log_usb_close();atomic_fetch_add(&errors,1);return false;}
    atomic_store(&mounted,true);
    // 8.3 name so long filename support is not required. Full 64-bit random
    // session is in every block. O_EXCL refuses to open/overwrite existing logs.
    int n=snprintf(path,size,"/usb/B%07" PRIx32 ".VPB",(uint32_t)session&0xfffffff);
    if(n<0||(size_t)n>=size||atomic_load(&disconnected)){
        log_usb_close();atomic_fetch_add(&errors,1);return false;
    }
    fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0666);
    if(fd<0){log_usb_close();atomic_fetch_add(&errors,1);return false;}
    last_sync=esp_timer_get_time();
    return true;
}
bool log_usb_write(const uint8_t *data,size_t n){
    if(fd<0||atomic_load(&disconnected)||atomic_load(&failed))return false;
    if(write(fd,data,n)!=(ssize_t)n){atomic_fetch_add(&errors,1);return false;}
    int64_t now=esp_timer_get_time();
    if(now-last_sync>=1000000){
        if(fsync(fd)!=0){atomic_fetch_add(&errors,1);return false;}
        last_sync=now;
    }
    return !atomic_load(&disconnected);
}
