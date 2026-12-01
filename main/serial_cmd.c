#include "serial_cmd.h"
#include "esp_log.h"
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <ctype.h>
static char line[96];
static unsigned used;
static bool overflow,ready;
void serial_cmd_init(void){
 int flags=fcntl(STDIN_FILENO,F_GETFL);
 if(flags<0||fcntl(STDIN_FILENO,F_SETFL,flags|O_NONBLOCK)<0){ESP_LOGE("serial","Cannot configure nonblocking stdin");return;}
 ready=true;ESP_LOGI("serial","Commands ready; type help and Enter");
}
void serial_cmd_poll(void (*handler)(const char *)){
 if(!ready)return;
 for(unsigned i=0;i<64;i++){
  unsigned char c;
  if(read(STDIN_FILENO,&c,1)!=1)break;
  if(c=='\r'||c=='\n'){
   if(overflow)puts("ERR command too long");
   else if(used){while(used&&line[used-1]==' ')used--;line[used]=0;char *p=line;while(*p==' ')p++;if(*p)handler(p);}
   used=0;overflow=false;
  }else if(c==8||c==127){if(used&&!overflow)used--;}
  else if(c>=32&&c<=126){if(used<sizeof(line)-1&&!overflow)line[used++]=(char)tolower(c);else overflow=true;}
 }
}
