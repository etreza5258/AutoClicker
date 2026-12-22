#include <linux/input.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <poll.h>
#include <dirent.h>
#include <time.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <algorithm>
#include <limits.h>
#include <string>

struct Click{int32_t x,y;uint64_t t;};
struct Header{char magic[8];int32_t count,minX,maxX,minY,maxY;};
struct Contact{bool active=false,gotX=false,gotY=false;int x=0,y=0,downX=0,downY=0;timespec down{};};
static uint64_t nowNs(){timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);return(uint64_t)t.tv_sec*1000000000ULL+t.tv_nsec;}
static void waitNs(uint64_t n){timespec t{(time_t)(n/1000000000ULL),(long)(n%1000000000ULL)};while(clock_nanosleep(CLOCK_MONOTONIC,0,&t,&t)==EINTR){}}
static bool bit(const unsigned long*p,int n){return(p[n/(8*sizeof(unsigned long))]>>(n%(8*sizeof(unsigned long))))&1UL;}
static int findTouch(char*path,size_t cap,int&minX,int&maxX,int&minY,int&maxY){
 DIR*d=opendir("/dev/input");if(!d)return-1;dirent*e;int found=-1;bool named=false;
 while((e=readdir(d))){if(strncmp(e->d_name,"event",5))continue;char p[PATH_MAX];snprintf(p,sizeof(p),"/dev/input/%s",e->d_name);int fd=open(p,O_RDONLY|O_NONBLOCK|O_CLOEXEC);if(fd<0)continue;
  unsigned long ev[(EV_MAX+8*sizeof(unsigned long))/(8*sizeof(unsigned long))]={0},ab[(ABS_MAX+8*sizeof(unsigned long))/(8*sizeof(unsigned long))]={0};char name[256]={0};ioctl(fd,EVIOCGNAME(sizeof(name)),name);
  bool ok=ioctl(fd,EVIOCGBIT(0,sizeof(ev)),ev)>=0&&bit(ev,EV_ABS)&&ioctl(fd,EVIOCGBIT(EV_ABS,sizeof(ab)),ab)>=0&&bit(ab,ABS_MT_POSITION_X)&&bit(ab,ABS_MT_POSITION_Y)&&bit(ab,ABS_MT_TRACKING_ID);
  if(ok){input_absinfo x{},y{};ioctl(fd,EVIOCGABS(ABS_MT_POSITION_X),&x);ioctl(fd,EVIOCGABS(ABS_MT_POSITION_Y),&y);bool n=strstr(name,"touch")||strstr(name,"Touch")||strstr(name,"sec_touchscreen");
   if(found<0||(!named&&n)){if(found>=0)close(found);found=fd;named=n;snprintf(path,cap,"%s",p);minX=x.minimum;maxX=x.maximum;minY=y.minimum;maxY=y.maximum;if(maxX<=minX||maxY<=minY){close(fd);found=-1;}}
   else close(fd);
  }else close(fd);
 }closedir(d);return found;
}
static bool saveFile(const char*path,const std::vector<Click>&c,int minX,int maxX,int minY,int maxY){
 int fd=open(path,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);if(fd<0)return false;Header h{};memcpy(h.magic,"TSEQ001",7);h.count=(int32_t)c.size();h.minX=minX;h.maxX=maxX;h.minY=minY;h.maxY=maxY;bool ok=write(fd,&h,sizeof(h))==(ssize_t)sizeof(h);
 for(const auto&v:c)if(ok)ok=write(fd,&v,sizeof(v))==(ssize_t)sizeof(v);fsync(fd);close(fd);return ok;
}
static int recordMode(const char*file,int seconds){
 char dev[PATH_MAX]={0};int minX=0,maxX=0,minY=0,maxY=0;int fd=findTouch(dev,sizeof(dev),minX,maxX,minY,maxY);
 if(fd<0){fprintf(stderr,"ERROR: touchscreen event device not found\n");return 2;}
 printf("TOUCH_DEVICE=%s RANGE=%d,%d,%d,%d\n",dev,minX,maxX,minY,maxY);fflush(stdout);
 std::vector<Click>clicks;Contact contacts[16];int slot=0;uint64_t start=nowNs(),end=start+(uint64_t)seconds*1000000000ULL;
 while(nowNs()<end){pollfd p{fd,POLLIN,0};if(poll(&p,1,100)<=0)continue;input_event evs[32];ssize_t bytes=read(fd,evs,sizeof(evs));if(bytes<(ssize_t)sizeof(input_event))continue;int n=bytes/sizeof(input_event);
  for(int i=0;i<n;i++){input_event&v=evs[i];if(v.type==EV_ABS&&v.code==ABS_MT_SLOT){slot=std::max(0,std::min(15,v.value));continue;}Contact&c=contacts[slot];
   if(v.type==EV_ABS&&v.code==ABS_MT_TRACKING_ID){if(v.value>=0){c=Contact{};c.active=true;clock_gettime(CLOCK_MONOTONIC,&c.down);}else if(c.active){timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);long ms=(t.tv_sec-c.down.tv_sec)*1000+(t.tv_nsec-c.down.tv_nsec)/1000000;int dx=abs(c.x-c.downX),dy=abs(c.y-c.downY);if(ms>=0&&ms<=700&&dx<=28&&dy<=28&&c.gotX&&c.gotY&&c.x>=minX&&c.x<=maxX&&c.y>=minY&&c.y<=maxY)clicks.push_back({c.x,c.y,nowNs()-start});c.active=false;}}
   else if(v.type==EV_ABS&&v.code==ABS_MT_POSITION_X){c.x=v.value;if(c.active&&!c.gotX){c.downX=v.value;c.gotX=true;}}
   else if(v.type==EV_ABS&&v.code==ABS_MT_POSITION_Y){c.y=v.value;if(c.active&&!c.gotY){c.downY=v.value;c.gotY=true;}}
  }
 }
 close(fd);std::sort(clicks.begin(),clicks.end(),[](const Click&a,const Click&b){return a.t<b.t;});
 if(clicks.empty()){fprintf(stderr,"ERROR: no point taps detected\n");return 3;}if(!saveFile(file,clicks,minX,maxX,minY,maxY)){perror("save");return 4;}printf("RECORDED=%zu\n",clicks.size());return 0;
}
static bool sendEv(int fd,uint16_t type,uint16_t code,int32_t value){input_event e{};e.type=type;e.code=code;e.value=value;return write(fd,&e,sizeof(e))==(ssize_t)sizeof(e);}
static void syn(int fd){sendEv(fd,EV_SYN,SYN_REPORT,0);}
static int playMode(const char*file,bool fast,int repeat){
 int f=open(file,O_RDONLY|O_CLOEXEC);if(f<0){perror("sequence");return 2;}Header h{};if(read(f,&h,sizeof(h))!=(ssize_t)sizeof(h)||strncmp(h.magic,"TSEQ001",7)||h.count<=0||h.count>100000||h.maxX<=h.minX||h.maxY<=h.minY){close(f);fprintf(stderr,"ERROR: invalid sequence\n");return 3;}
 std::vector<Click>c(h.count);size_t got=0;while(got<c.size()){ssize_t n=read(f,&c[got],(c.size()-got)*sizeof(Click));if(n<=0)break;got+=n/sizeof(Click);}close(f);if(got!=c.size()){fprintf(stderr,"ERROR: truncated sequence\n");return 3;}
 int u=open("/dev/uinput",O_WRONLY|O_NONBLOCK|O_CLOEXEC);if(u<0){perror("uinput");return 4;}
 ioctl(u,UI_SET_EVBIT,EV_SYN);ioctl(u,UI_SET_EVBIT,EV_KEY);ioctl(u,UI_SET_KEYBIT,BTN_TOUCH);ioctl(u,UI_SET_KEYBIT,BTN_TOOL_FINGER);ioctl(u,UI_SET_EVBIT,EV_ABS);
 int codes[]={ABS_MT_SLOT,ABS_MT_TRACKING_ID,ABS_MT_POSITION_X,ABS_MT_POSITION_Y};for(int code:codes)ioctl(u,UI_SET_ABSBIT,code);ioctl(u,UI_SET_PROPBIT,INPUT_PROP_DIRECT);
 uinput_user_dev d{};snprintf(d.name,UINPUT_MAX_NAME_SIZE,"AutoClicker Sequence Touch");d.id.bustype=BUS_VIRTUAL;d.id.vendor=0x1209;d.id.product=0xac01;d.id.version=1;
 d.absmin[ABS_MT_SLOT]=0;d.absmax[ABS_MT_SLOT]=0;d.absmin[ABS_MT_TRACKING_ID]=0;d.absmax[ABS_MT_TRACKING_ID]=65535;d.absmin[ABS_MT_POSITION_X]=h.minX;d.absmax[ABS_MT_POSITION_X]=h.maxX;d.absmin[ABS_MT_POSITION_Y]=h.minY;d.absmax[ABS_MT_POSITION_Y]=h.maxY;
 if(write(u,&d,sizeof(d))!=(ssize_t)sizeof(d)||ioctl(u,UI_DEV_CREATE)<0){perror("create uinput");close(u);return 5;}usleep(350000);
 for(int r=0;r<repeat;r++){uint64_t prev=0;for(size_t i=0;i<c.size();i++){uint64_t delay=fast?1000000ULL:(i?c[i].t-prev:0);if(delay)waitNs(std::min<uint64_t>(delay,30000000000ULL));prev=c[i].t;
   sendEv(u,EV_ABS,ABS_MT_SLOT,0);sendEv(u,EV_ABS,ABS_MT_TRACKING_ID,(int)(i%60000)+1);sendEv(u,EV_ABS,ABS_MT_POSITION_X,c[i].x);sendEv(u,EV_ABS,ABS_MT_POSITION_Y,c[i].y);sendEv(u,EV_KEY,BTN_TOUCH,1);sendEv(u,EV_KEY,BTN_TOOL_FINGER,1);syn(u);waitNs(1500000ULL);
   sendEv(u,EV_ABS,ABS_MT_TRACKING_ID,-1);sendEv(u,EV_KEY,BTN_TOUCH,0);sendEv(u,EV_KEY,BTN_TOOL_FINGER,0);syn(u);
  }}
 ioctl(u,UI_DEV_DESTROY);close(u);printf("PLAYED=%zu REPEATS=%d MODE=%s\n",c.size(),repeat,fast?"FAST":"TIMED");return 0;
}
int main(int argc,char**argv){if(geteuid()!=0){fprintf(stderr,"ERROR: root required\n");return 10;}if(argc>=4&&!strcmp(argv[1],"--record"))return recordMode(argv[2],atoi(argv[3]));if(argc>=5&&!strcmp(argv[1],"--play"))return playMode(argv[2],!strcmp(argv[3],"fast"),std::max(1,atoi(argv[4])));fprintf(stderr,"Usage: touchseq --record file seconds | --play file fast|timed repeats\n");return 1;}
