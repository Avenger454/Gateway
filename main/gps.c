#include "gps.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
static bool number(const char *s,double *v){
 char *end; if(!s||!*s)return false;
 *v=strtod(s,&end);return *end==0&&isfinite(*v);
}
static int hex(char c){if(c>='0'&&c<='9')return c-'0';if(c>='A'&&c<='F')return c-'A'+10;if(c>='a'&&c<='f')return c-'a'+10;return -1;}
static bool coord(const char *s,const char *hem,bool lat,double *out){
 double x;if(!number(s,&x)||x<0||strlen(hem)!=1)return false;
 double d=floor(x/100),m=x-d*100;
 if(m>=60||d+m/60>(lat?90:180))return false;
 if(lat?(*hem!='N'&&*hem!='S'):(*hem!='E'&&*hem!='W'))return false;
 *out=(d+m/60)*((*hem=='S'||*hem=='W')?-1:1);return true;
}

// RMC ddmmyy and hhmmss[.fraction]. Use 2000..2099; reject impossible
// dates/leap seconds and invalid fields rather than manufacturing wall time.
static bool digits(const char *s,size_t n){
 for(size_t i=0;i<n;i++)if(s[i]<'0'||s[i]>'9')return false;
 return true;
}
static unsigned pair(const char *s){return (unsigned)(s[0]-'0')*10+(unsigned)(s[1]-'0');}
static bool utc_value(const char *time,const char *date,uint64_t *out){
 if(strlen(date)!=6||!digits(date,6)||strlen(time)<6||!digits(time,6))return false;
 unsigned hh=pair(time),mm=pair(time+2),ss=pair(time+4);
 unsigned d=pair(date),m=pair(date+2),y=2000+pair(date+4);
 const unsigned days_month[]={31,28,31,30,31,30,31,31,30,31,30,31};
 if(hh>23||mm>59||ss>59||m<1||m>12||d<1||d>days_month[m-1]+(m==2&&y%4==0))return false;
 uint32_t fraction=0,scale=100000;
 if(time[6]){
  if(time[6]!='.'||!time[7])return false;
  for(const char *p=time+7;*p;p++){
   if(*p<'0'||*p>'9')return false;
   if(scale){fraction+=(unsigned)(*p-'0')*scale;scale/=10;}
  }
 }
 uint64_t days=10957; // 1970-01-01 to 2000-01-01
 for(unsigned year=2000;year<y;year++)days+=365+(year%4==0);
 for(unsigned month=1;month<m;month++)days+=days_month[month-1]+(month==2&&y%4==0);
 days+=d-1;
 *out=((days*24+hh)*60*60+(uint64_t)mm*60+ss)*1000000+fraction;return true;
}

static void parse(gps_t *g,int64_t now){
 char *s=g->line,*star=strchr(s,'*');
 if(!star||strlen(star)!=3){g->bad++;return;}
 int a=hex(star[1]),b=hex(star[2]);unsigned sum=0;
 for(char *p=s+1;p<star;p++)sum^=(unsigned char)*p;
 if(a<0||b<0||sum!=(unsigned)(a*16+b)){g->bad++;return;}
 g->good++;*star=0;
 char *f[24];size_t n=0;f[n++]=s+1;
 for(char *p=s+1;*p&&n<24;p++)if(*p==','){*p=0;f[n++]=p+1;}
 if(strlen(f[0])!=5)return;
 if(!strcmp(f[0]+2,"RMC")&&n>=8){
  double speed;g->rmc_us=now;
  g->rmc_valid=!strcmp(f[2],"A")&&number(f[7],&speed)&&speed>=0;
  if(g->rmc_valid)g->mph=speed*1.150779448;
  g->utc_valid=n>=10&&!strcmp(f[2],"A")&&utc_value(f[1],f[9],&g->utc_unix_us);
 }else if(!strcmp(f[0]+2,"GGA")&&n>=9){
  double quality,sats,hdop,lat,lon;g->gga_us=now;
  g->satellites=number(f[7],&sats)&&sats>=0&&sats<=255?(unsigned)sats:0;
  g->hdop=number(f[8],&hdop)&&hdop>=0?hdop:NAN;
  g->gga_valid=number(f[6],&quality)&&quality>0&&coord(f[2],f[3],true,&lat)&&coord(f[4],f[5],false,&lon);
  if(g->gga_valid){g->latitude=lat;g->longitude=lon;}
 }
}
void gps_feed(gps_t *g,const uint8_t *data,size_t n,int64_t now){
 g->bytes+=n;
 for(size_t i=0;i<n;i++){
  char c=(char)data[i];
  if(c=='$'){g->len=0;g->collecting=true;}
  if(!g->collecting)continue;
  if(c=='\r'||c=='\n'){g->line[g->len]=0;parse(g,now);g->collecting=false;}
  else if(g->len<sizeof(g->line)-1)g->line[g->len++]=c;
  else{g->bad++;g->collecting=false;}
 }
}
static bool fresh(int64_t t,int64_t now){return t>0&&now>=t&&now-t<=3000000;}
bool gps_speed_valid(const gps_t *g,int64_t now){return g->rmc_valid&&fresh(g->rmc_us,now);}
bool gps_position_valid(const gps_t *g,int64_t now){return g->gga_valid&&fresh(g->gga_us,now);}

