// SPDX-License-Identifier: MIT
// Chagall graphics test v1. Linux fbdev + evdev, no external libraries.
// arm-linux-gnueabihf-gcc -std=gnu11 -O3 -static -Wall -o gfx chagall-gfx.c -lm
#define _GNU_SOURCE
#include <linux/fb.h>
#include <linux/input.h>
#include <linux/kd.h>
#include <linux/vt.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <poll.h>
#include <math.h>
#include <assert.h>

typedef uint32_t Pixel;
enum { W=2560,H=1600, TOP=160, N=10, DRAW=0, RGB, MOTION, CLEAR, EXIT_BTN };
#define SZ ((size_t)W*H*sizeof(Pixel))
#define BG 0x090f1d
#define WHITE 0xe7f4ff
#define MINT 0x56ebcb
static Pixel *fb,*screen,*canvas,*frame;
static const Pixel ink[N]={MINT,0xff8167,0x82afff,0xffcf53,0xe68eff,
                            0xa2ed58,0xff629e,0x51d4ff,0xfb9e38,0xc0adff};
static int mode,peak,slot,fd=-1,tty=-1,graphics;
static volatile sig_atomic_t stop;
static double now(void){
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return t.tv_sec+t.tv_nsec*1e-9;
}
static void finish(int sig){ (void)sig; stop=1; }
static void restore(void){
    if(graphics) ioctl(tty,KDSETMODE,KD_TEXT);
}
static void die(const char *msg){ perror(msg); exit(1); }
static void box(int x,int y,int w,int h,Pixel c){
    int r=x+w,b=y+h;
    if(x<0)x=0;
    if(y<0)y=0;
    if(r>W)r=W;
    if(b>H)b=H;
    for(int j=y;j<b;j++)for(int i=x;i<r;i++)fb[j*W+i]=c;
}
// Five column bitmap lettering, least significant bit at the top.
static const unsigned char glyph[][5]={
{62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
{24,20,18,127,16},{39,69,69,69,57},{62,73,73,73,50},{1,113,9,5,3},
{54,73,73,73,54},{38,73,73,73,62},
{126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
{127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
{0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
{62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
{63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
{3,4,120,4,3},{97,81,73,69,67},{0,96,96,0,0},{64,32,16,8,4},{8,8,8,8,8}};
static void label(int x,int y,int s,Pixel c,const char *p){
    const char *chars="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ./-";
    for(;*p;p++,x+=6*s){
        const char *k=strchr(chars,*p);
        if(!k)continue;
        for(int i=0;i<5;i++)for(int j=0;j<7;j++)
            if(glyph[k-chars][i]&(1<<j))box(x+i*s,y+j*s,s,s,c);
    }
}
static void disc(int x,int y,int r,Pixel c){
    for(int j=-r;j<=r;j++){
        if(y+j<TOP)continue;
        int a=(int)sqrt(r*r-j*j);
        box(x-a,y+j,2*a+1,1,c);
    }
}
static void stroke(int x,int y,int u,int v,Pixel c){
    int d=abs(u-x)+abs(v-y), steps=d/5+1;
    for(int i=0;i<=steps;i++)disc(x+(u-x)*i/steps,y+(v-y)*i/steps,12,c);
}
static int button(int x,int y){
    if(y<20||y>=140||x<30||x>=1530||(x-30)%300>=280)return -1;
    return (x-30)/300;
}
static void header(int count){
    const char *names[]={"DRAW","RGB","SPEED","CLEAR","EXIT"};
    box(0,0,W,TOP,0x101c31);
    for(int i=0;i<5;i++){
        int x=30+i*300;
        box(x,20,280,120,i==mode?MINT:0x233653);
        label(x+140-21*(int)strlen(names[i]),56,7,i==mode?BG:i==4?0xff9383:WHITE,names[i]);
    }
    char s[120];
    snprintf(s,sizeof s,"TOUCH %d  MAX %d",count,peak);
    label(1570,32,5,WHITE,s);
    label(1570,92,4,MINT,"CHAGALL / GFX 01");
    for(int i=0;i<N;i++)box(2170+35*i,54,27,50,ink[i]);
}
static void reset_canvas(void){
    Pixel *save=fb;
    fb=canvas;
    box(0,TOP,W,H-TOP,BG);
    for(int y=200;y<H;y+=80)for(int x=40;x<W;x+=80)box(x,y,3,3,0x314765);
    fb=save;
}
static void colors(void){
    Pixel bars[]={0xffffff,0xffff00,0x00ffff,0x00ff00,0xff00ff,0xff0000,0x0000ff,0};
    for(int i=0;i<8;i++)box(i*320,TOP,320,640,bars[i]);
    for(int x=0;x<W;x++){
        Pixel a=x*255/(W-1);
        for(int i=0;i<4;i++)box(x,800+200*i,1,200,a*((Pixel[]){65536,256,1,65793})[i]);
    }
}
static void show(void){
    if(mode==DRAW)memcpy(screen+TOP*W,canvas+TOP*W,SZ-TOP*W*4);
    if(mode==RGB)colors();
}
typedef struct { int down,fresh,paint,x,y,px,py; } Finger;
static Finger f[N];
static int count,last=-1,dirty=1;
static void report(void){
    count=0;
    for(int i=0;i<N;i++)count+=f[i].down;
    if(count>peak)peak=count;
    for(int i=0;i<N;i++){
        Finger *p=f+i;
        if(!p->down)continue;
        if(p->fresh){
            p->fresh=0;
            int b=button(p->x,p->y);
            p->paint=p->y>=TOP && mode==DRAW;
            p->px=p->x;p->py=p->y;
            if(count==1&&b>=0){
                if(b==EXIT_BTN){stop=1;return;}
                if(b==CLEAR){reset_canvas();mode=DRAW;}
                else mode=b;
                dirty=1;show();
            }
        }
        if(p->paint&&mode==DRAW){
            fb=canvas;stroke(p->px,p->py,p->x,p->y,ink[i]);
            fb=screen;stroke(p->px,p->py,p->x,p->y,ink[i]);
            p->px=p->x;p->py=p->y;
        }
    }
    if(last!=count||dirty){header(count);last=count;dirty=0;}
}
static void event(struct input_event e){
    static int lost;
    if(e.type==EV_SYN&&e.code==SYN_DROPPED){
        lost=1;memset(f,0,sizeof f);slot=-1;return;
    }
    if(e.type==EV_SYN&&e.code==SYN_REPORT){
        if(lost){
            struct input_absinfo a;
            lost=0;
            if(ioctl(fd,EVIOCGABS(ABS_MT_SLOT),&a)==0)slot=a.value;
            fprintf(stderr,"Events lost. Lift fingers and retry.\n");
        }
        report();return;
    }
    if(lost||e.type!=EV_ABS)return;
    if(e.code==ABS_MT_SLOT)slot=e.value;
    if(slot<0||slot>=N)return;
    Finger *p=f+slot;
    switch(e.code){
    case ABS_MT_TRACKING_ID:p->fresh=p->down=e.value>=0;p->paint=0;break;
    case ABS_MT_POSITION_X:if((unsigned)e.value<W)p->x=e.value;break;
    case ABS_MT_POSITION_Y:if((unsigned)e.value<H)p->y=e.value;break;
    }
}
static void speed(double t,const char *stats){
    fb=frame;
    for(int i=0;i<16;i++){
        int y=TOP+i*90;
        box(0,y,W,90,0x0b1628+0x010102*i);
        double x=fmod(t*(310+i*70)+i*91,2*(W-120));
        if(x>W-120)x=2*(W-120)-x;
        box((int)x,y+9,120,72,ink[i%N]);
    }
    box(0,TOP,W,90,BG);
    label(40,185,5,WHITE,stats);
    header(count);
    fb=screen;
}
static void inject(int code,int value){
    event((struct input_event){.type=EV_ABS,.code=code,.value=value});
}
static void test(void){
    fb=screen=calloc(1,SZ);
    reset_canvas();show();
    for(int i=0;i<N;i++){
        inject(ABS_MT_SLOT,i);inject(ABS_MT_TRACKING_ID,i);
        inject(ABS_MT_POSITION_X,i*280);inject(ABS_MT_POSITION_Y,1599);
    }
    report();assert(peak==10&&count==10);
    for(int i=0;i<N;i++){
        assert(screen[1599*W+i*280]==ink[i]);
        inject(ABS_MT_SLOT,i);inject(ABS_MT_TRACKING_ID,-1);
    }
    report();assert(!count);
    inject(ABS_MT_SLOT,0); inject(ABS_MT_POSITION_X,400);inject(ABS_MT_POSITION_Y,50);
    inject(ABS_MT_TRACKING_ID,20);report();
    assert(mode==RGB&&screen[W*800+W-1]==0xff0000&&screen[W*H-1]==0xffffff);
    speed(.5,"TEST");
    free(screen); free(canvas);free(frame);puts("Self-test OK");
}
int main(int argc,char **argv){
    canvas=malloc(SZ);frame=malloc(SZ);
    if(!canvas||!frame)die("malloc");
    if(argc>1&&!strcmp(argv[1],"--test")){test();return 0;}
    for(int i=0;i<32;i++){
        char path[64],name[128]={0};
        snprintf(path,sizeof path,"/dev/input/event%d",i);
        fd=open(path,O_RDONLY|O_NONBLOCK);
        if(fd<0)continue;
        if(ioctl(fd,EVIOCGNAME(sizeof name-1),name)>=0&&strstr(name,"s5710")){
            printf("%s %s\n",path,name);break;
        }
        close(fd);fd=-1;
    }
    if(fd<0){fprintf(stderr,"s5710 missing\n");return 1;}
    struct input_absinfo a;
    int codes[]={ABS_MT_POSITION_X,ABS_MT_POSITION_Y,ABS_MT_SLOT};
    int limits[]={W-1,H-1,N-1};
    for(int i=0;i<3;i++)
        if(ioctl(fd,EVIOCGABS(codes[i]),&a)<0||a.minimum||a.maximum!=limits[i]){
            fprintf(stderr,"Unexpected touch geometry\n");return 1;
        }
    slot=a.value;
    int dev=open("/dev/fb0",O_RDWR);
    struct fb_var_screeninfo v;
    struct fb_fix_screeninfo fix;
    if(dev<0||ioctl(dev,FBIOGET_VSCREENINFO,&v)||ioctl(dev,FBIOGET_FSCREENINFO,&fix))die("fb0");
    if(v.xres!=W||v.yres!=H||v.bits_per_pixel!=32||v.xoffset||v.yoffset||
       fix.line_length!=W*4||fix.smem_len<SZ||v.red.offset!=16||v.green.offset!=8||v.blue.offset){
        fprintf(stderr,"Unexpected framebuffer\n");return 1;
    }
    screen=fb=mmap(NULL,SZ,PROT_READ|PROT_WRITE,MAP_SHARED,dev,0);
    if(screen==MAP_FAILED)die("mmap");
    tty=open("/dev/tty1",O_RDWR|O_NOCTTY);
    struct vt_stat vt;
    int kd;
    if(tty<0||ioctl(tty,VT_GETSTATE,&vt)||ioctl(tty,KDGETMODE,&kd))die("tty1");
    if(vt.v_active!=1||kd!=KD_TEXT){fprintf(stderr,"tty1 must be active in text mode\n");return 1;}
    signal(SIGINT,finish);signal(SIGTERM,finish);signal(SIGHUP,finish);
    atexit(restore);
    if(ioctl(tty,KDSETMODE,KD_GRAPHICS))die("KD_GRAPHICS");
    graphics=1;
    reset_canvas();show();report();
    puts("Chagall GFX 01. EXIT or Ctrl+C to return.");fflush(stdout);
    double start=0,copy=0;
    unsigned frames=0;
    char stats[128]="MEASURING";
    int rc=0;
    while(!stop){
        struct pollfd pf={fd,POLLIN,0};
        int r=poll(&pf,1,mode==MOTION?0:250);
        if(r<0&&errno==EINTR)continue;
        if(r<0||pf.revents&(POLLERR|POLLNVAL|POLLHUP)){rc=1;break;}
        if(r>0){
            struct input_event data[256];
            ssize_t n=read(fd,data,sizeof data);
            if(n<0&&(errno==EAGAIN||errno==EINTR))continue;
            if(n<=0){rc=1;break;}
            for(int j=0;j<n/(ssize_t)sizeof *data&&!stop;j++)event(data[j]);
        }
        if(mode!=MOTION){start=0;continue;}
        if(!start){start=now();copy=0;frames=0;strcpy(stats,"MEASURING");}
        speed(now(),stats);
        double t=now();
        memcpy(screen,frame,SZ);
        __sync_synchronize();
        double end=now();
        copy+=end-t;frames++;
        if(end-start>=1){
            int temp=-1;
            for(int i=0;i<4;i++){
                char path[96];int m;
                snprintf(path,sizeof path,"/sys/class/thermal/thermal_zone%d/temp",i);
                FILE *fp=fopen(path,"r");
                if(fp){if(fscanf(fp,"%d",&m)==1&&m>temp)temp=m;fclose(fp);}
            }
            snprintf(stats,sizeof stats,"%.1f FPS   COPY %.0f MB/S   %.1f MS/FRAME   CPU %d C",
              frames/(end-start),frames*(double)SZ/1e6/copy,1000*(end-start)/frames,temp<0?-1:temp/1000);
            puts(stats);fflush(stdout);
            start=end;frames=0;copy=0;
        }
    }
    printf("Peak touches: %d\n",peak);
    return rc;
}
