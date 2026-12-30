#include <linux/input.h>
#include <sys/reboot.h>
#include <sys/syscall.h>
#include <linux/reboot.h>
#include <poll.h>
#include "face.h"
#define W 720
#define H 1440
#define BG 0x091716
#define FG 0xf0f6eb
#define GREEN 0xb7f88e
#define CYAN 0x86e5ce
#define MUTED 0xa2b9af
#define CARD 0x152a27
#define KEY 0x223b36
#define GOLD 0xffc387
static unsigned frame[H][W];
#include "render_client.h"
static int clamp(int a,int l,int h){return a<l?l:a>h?h:a;}
static void rect(int x,int y,int w,int h,int r,unsigned color){
    if(recording){emit(x,y,w,h,r,-1,0,color);return;}
    for(int j=0;j<h;j++){
        int dx=0,dy=j<r?r-j-1:j>=h-r?j-h+r:0;
        while(dx<r&&(r-dx)*(r-dx)+dy*dy>r*r)dx++;
        if(y+j<0||y+j>=H)continue;
        int end=clamp(x+w-dx,0,W);
        for(int i=clamp(x+dx,0,W);i<end;i++)frame[y+j][i]=color;
    }
}
static int txt(int x,int y,int face,unsigned color,const char *s){
    const int (*dims[])[6]={dims0,dims1,dims2,dims3,dims4};
    const unsigned char *pix[]={pixels0,pixels1,pixels2,pixels3,pixels4};
    while(*s){
        int c=(unsigned char)*s++;
        if((c==208||c==209)&&*s)c=((c&31)<<6)|(*s++&63);
        int n=c>=32&&c<=126?c-32:c>=1040&&c<=1103?c-1040+95:c==1025?159:c==1105?160:31;
        if(face==4&&n>26)n=13;
        const int *m=dims[face][n];
        if(y>=0&&recording)emit(x+m[1],y+m[2],m[3],m[4],0,face,n,color);
        else if(y>=0)for(int j=0;j<m[4];j++)for(int i=0;i<m[3];i++){
            int u=x+i+m[1],v=y+j+m[2],a=pix[face][m[0]+j*m[3]+i];
            if(!a||u<0||v<0||u>=W||v>=H)continue;
            unsigned old=frame[v][u],out=0;
            for(int k=0;k<24;k+=8)out|=((((color>>k)&255)*a+((old>>k)&255)*(255-a))/255)<<k;
            frame[v][u]=out;
        }
        x+=m[5];
    }
    return x;
}
static void center(int x,int y,int f,unsigned color,const char *s){
    txt(x-txt(0,-1,f,color,s)/2,y,f,color,s);
}
enum {HOME=0,TERM,STATS,TEST,POWER,CONFIRM,DEVICES,SHADE,WEB,APK,LAB,APPS,FOGAPP,INTERNET,FILES};
static int under;
enum {GO=256,DEL,CANCEL,SPACE,UP,DOWN,BRIGHT,RESTART,OFF,YES,RECALL,THEME,HAPTIC,VIBTEST,ERASE_NOTES,CLOSE_SHADE,LINK_TAP,LINK_UP,LINK_DOWN,LINK_BACK,RECOVERY,FILEOPEN,FILEUP};
typedef struct {int x,y,w,h,key;} Hit;
static Hit hits[80];
static int nh,page,pending,dirty=1,tx=-1,ty=-1,taps,connected,kpad,held=-1;
static int level=-1,maximum,seconds_left=15;
static time_t expires;
static unsigned long frames;
static time_t now_s(void){
    struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec;
}
static char light[400],cap[24],temp[24],state[32],upt[40],mem[48],axisinfo[160]="waiting",result[128]="";
static char hist[96][46],edit[41],last[41];
static int lines,scroll,cursor;
static void hit(int x,int y,int w,int h,int key){
    if(nh<80)hits[nh++]=(Hit){x,y,w,h,key};
}
static int at(int x,int y){
    for(int i=nh-1;i>=0;i--){
        Hit b=hits[i];
        if(x>=b.x&&x<b.x+b.w&&y>=b.y&&y<b.y+b.h)return b.key;
    }
    return -1;
}
static void button(int x,int y,int w,int h,int k,const char *label,unsigned bg,int f){
    hit(x,y,w,h,k);
    if(k==held)bg=CYAN;
    rect(x+3,y+3,w-6,h-6,17,bg);
    center(x+w/2,y+h/2+(f==0?8:11),f,bg==GREEN||bg==CYAN||bg==GOLD?BG:FG,label);
}
static void addline(const char *s){
    do{
        if(lines>=96){memmove(hist,hist+1,95*sizeof *hist);lines--;}
        snprintf(hist[lines++],46,"%.45s",s);
        s+=strlen(hist[lines-1]);
    }while(*s);
    scroll=0;
}
#include "jobs.h"
static void execute(void){
    if(!edit[0])return;
    char b[256];snprintf(b,sizeof b,"> %s",edit);addline(b);
    strcpy(last,edit);
    if(!strcmp(edit,"clear"))lines=0;
    else if(!strcmp(edit,"home")||!strcmp(edit,"exit"))page=HOME;
    else if(!strcmp(edit,"power"))page=POWER;
    else if(standalone)launch_job();
    else{
        int fd=open(standalone?"/run/reply":"test-reply.tmp",O_RDWR|O_CREAT|O_TRUNC|O_NOFOLLOW,0600);
        int save=dup(1);
        if(fd>=0&&save>=0&&dup2(fd,1)>=0){
            command(edit);fflush(stdout);dup2(save,1);
            lseek(fd,0,SEEK_SET);
            FILE *f=fdopen(fd,"r");
            if(f){
                while(fgets(b,sizeof b,f)){b[strcspn(b,"\r\n")]=0;addline(b);}
                fclose(f);fd=-1;
            }
        }else addline("Output unavailable");
        if(save>=0)close(save);
        if(fd>=0)close(fd);
    }
    edit[0]=0;cursor=0;
}
static void showterm(void){
    rect(18,160,684,639,24,0x071010);
    for(int i=0;i<18;i++){
        int j=(lines>18?lines-18:0)-scroll+i;
        if(j>=0&&j<lines)txt(24,198+i*33,3,hist[j][0]=='>'?GREEN:FG,hist[j]);
    }
    rect(20,811,680,86,20,CARD);txt(38,863,3,GREEN,">");
    txt(65,863,3,FG,edit);rect(65+cursor*15,834,3,36,0,GREEN);
    hit(20,811,680,86,500);
    button(14,913,172,80,CANCEL,"Ctrl+C",KEY,0);
    button(186,913,174,80,RECALL,"Повтор",KEY,0);
    button(360,913,173,80,UP,"Выше",KEY,0);
    button(533,913,173,80,DOWN,"Ниже",KEY,0);
    const char *rows[]={"qwertyuiop","asdfghjkl","zxcvbnm"};
    for(int i=0;i<3;i++)for(int j=0;rows[i][j];j++){
        char key[2]={rows[i][j],0};
        button(10+(i?35:0)+70*j,1002+i*100,70,100,key[0],key,KEY,1);
    }
    button(535,1202,161,100,DEL,"Стереть",CARD,0);
    button(12,1308,170,102,HOME,"Домой",CARD,0);
    button(182,1308,297,102,SPACE,"Пробел",KEY,0);
    button(479,1308,229,102,GO,"Ввод",GREEN,1);
}
static void row(int y,const char *a,const char *b){
    txt(60,y,0,MUTED,a);txt(657-txt(0,-1,0,FG,b),y,0,FG,b);
}
static void storage_line(char *b,size_t n){
    if(!standalone){snprintf(b,n,"--");return;}
    if(access("/run/store-on",F_OK)){snprintf(b,n,"выкл");return;}
    struct statvfs v;
    if(!statvfs("/store",&v))
        snprintf(b,n,"%llu МБ своб.",(unsigned long long)v.f_bavail*v.f_frsize/1048576);
    else snprintf(b,n,"включено");
}
static void sd_line(char *b,size_t n){
    if(!standalone){snprintf(b,n,"--");return;}
    char p[128],t[64];
    snprintf(p,sizeof p,"/sys/class/block/mmcblk1/size");
    if(!line(p,t,sizeof t)){snprintf(b,n,"нет");return;}
    long long sec=strtoll(t,NULL,10);
    if(sec>0)snprintf(b,n,"%lld МБ",sec/2048);
    else snprintf(b,n,"нет");
}
static void report(const char *,const char *);
#include "devices.h"
#include "internet.h"
#include "desk.h"
#include "remote.h"
#include "fog_ui.h"
#include "files_ui.h"
static void compose(void){
    nh=0;
    if(page==HOME){desktop();return;}
    if(page==SHADE){quick();return;}
    rect(0,0,W,H,0,BG);statusbar();
    {
        const char *title[]={"","Терминал","Система","Сенсор","Питание","Подтвердить","Модули","","Браузер USB","APK USB","Диагностика","Приложения","КактОС","Интернет","Файлы"};
        txt(32,133,2,FG,title[page]);button(537,75,158,76,HOME,"Домой",KEY,0);
        if(page==INTERNET){internet();return;}
        if(page==FILES){fileview();return;}
        if(page==APPS||page==FOGAPP){fogview();return;}
        if(page==WEB||page==APK){remote_view();return;}
        if(page==TERM){showterm();return;}
        if(page==DEVICES){device_panel();return;}
        if(page==LAB){
            rect(32,190,656,209,36,CARD);
            txt(62,256,1,FG,"КактОС  0.9.18");
            txt(62,315,0,CYAN,access("/system/bin/cactos",X_OK)?"Redmi 6A   /   Rescue":"Redmi 6A   /   System");
            txt(62,365,0,MUTED,access("/sys/class/net/wlan0",F_OK)?"wlan0   /   нет интерфейса":"wlan0   /   доступен");
            const char *names[]={"Драйверы","PowerVR","Запуск Wi-Fi","Поиск сетей","Хранилище","Android API","Журнал","Разделы"};
            for(int i=0;i<8;i++)button(28+334*(i%2),443+144*(i/2),330,130,510+i,names[i],KEY,1);
            center(360,1095,0,MUTED,"Результат откроется в терминале");
            button(28,1190,664,143,RECOVERY,"Перейти в TWRP",GREEN,1);
        }else if(page==STATS){
            struct utsname u;uname(&u);
            char st[64],sd[64];
            storage_line(st,sizeof st);sd_line(sd,sizeof sd);
            rect(32,200,656,493,30,CARD);
            row(255,"Ядро",u.release);row(319,"Архитектура",u.machine);
            row(383,"Доступно ОЗУ",mem);row(447,"Время работы",upt);
            row(511,"Режим",access("/system/bin/cactos",X_OK)?"Rescue":"System");
            row(575,"Хранилище",st);row(639,"microSD",sd);
            rect(32,723,656,310,30,CARD);
            row(804,"Аккумулятор",cap);row(889,"Зарядка",state);row(974,"Температура АКБ",temp);
            txt(48,1135,0,MUTED,connected?"mtk-tpd  /  подключён":"Ожидание mtk-tpd");
            button(30,1259,660,114,LAB,"Диагностика",GREEN,1);
            txt(48,1198,0,MUTED,kpad?"mtk-kpd  /  подключён":"Ожидание mtk-kpd");
        }else if(page==TEST){
            char s[96];snprintf(s,sizeof s,"X %d     Y %d     /     %d",tx,ty,taps);
            txt(35,222,1,CYAN,s);
            for(int i=0;i<9;i++)rect(40+80*i,274,2,915,0,KEY);
            for(int j=0;j<12;j++)rect(40,275+j*83,640,2,0,KEY);
            if(tx>=0){
                rect(tx-36,ty-36,72,72,36,GREEN);rect(tx-25,ty-25,50,50,25,BG);
                rect(tx-6,ty-6,12,12,6,GREEN);
            }
            snprintf(s,sizeof s,"Домой  /  %d с",seconds_left);
            button(24,1230,672,176,HOME,s,GREEN,1);
        }else if(page==POWER){
            button(32,270,656,144,RESTART,"Перезагрузка",KEY,1);
            button(32,451,656,144,OFF,"Выключение",KEY,1);
            center(360,725,0,MUTED,"После запуска снова откроется КактОС.");
        }else{
            center(360,350,1,FG,pending==RECOVERY?"Перейти в TWRP?":pending==OFF?"Выключить телефон?":"Перезагрузить телефон?");
            center(360,427,0,MUTED,"История терминала очистится.");
            button(32,590,656,133,HOME,"Отмена",KEY,1);
            button(32,852,656,133,YES,pending==RECOVERY?"Войти в Recovery":pending==OFF?"Выключить":"Перезагрузить",GOLD,1);
            center(360,1090,0,GOLD,result);
        }
    }
}
static void report(const char *file,const char *s){
    if(!standalone)return;
    FILE *f=fopen(file,"w");
    if(f){fprintf(f,"%s\n",s);fclose(f);}
}
static void findlight(void){
    const char *base[]={"/sys/class/backlight","/sys/class/leds"};
    for(int i=0;i<2;i++){
        DIR *d=opendir(base[i]);if(!d)continue;
        struct dirent *e;
        while((e=readdir(d))){
            const char *n=e->d_name;
            if(n[0]=='.'||(i&&strcmp(n,"lcd-backlight")&&strcmp(n,"lcd_backlight")))continue;
            char p[400];snprintf(p,sizeof p,"%s/%s/max_brightness",base[i],n);
            maximum=number(p,-1);if(maximum<1||maximum>65535)continue;
            snprintf(p,sizeof p,"%s/%s/brightness",base[i],n);
            int b=number(p,-1);
            if(b<0||b>maximum||access(p,W_OK))continue;
            strcpy(light,p);level=b*100/maximum;report("/run/light",light);closedir(d);return;
        }
        closedir(d);
    }
}
static void render(void){
    if(renderer==2&&page!=WEB&&page!=APK){
        shared->count=0;recording=1;compose();
        int ok=gpu_submit();recording=0;
        if(ok)return;
        gpu_close(1);
    }
    gpu_direct_frame=0;
    compose();
}
static void setlight(int pct){
    if(!standalone||!light[0])return;
    pct=clamp(pct,10,100);
    light_error=write_int(light,(maximum*pct+99)/100)!=0;
    if(!light_error)level=pct;
}
static void refresh(void){
    battery(cap,temp,state);
    long t=0;FILE *f=fopen("/proc/uptime","r");
    if(f){if(fscanf(f,"%ld",&t)!=1)t=0;fclose(f);}
    snprintf(upt,sizeof upt,"%02ld:%02ld:%02ld",t/3600,t/60%60,t%60);
    strcpy(mem,"--");f=fopen("/proc/meminfo","r");
    if(f){char b[128];long kb;
        while(fgets(b,sizeof b,f))if(sscanf(b,"MemAvailable: %ld",&kb)==1){
            snprintf(mem,sizeof mem,"%ld МБ",kb/1024);break;
        }
        fclose(f);
    }
}
static void action(int k,int x){
    if(k>=600){if(page==FILES)filepress(k);else fogpress(k);dirty=1;return;}
    dirty=1;
    if(k<0)return;
    if(k==FILEOPEN){strcpy(fdir,"/");fload();page=FILES;return;}
    if(page==FILES&&k!=HOME&&k!=SHADE){file_action(k);return;}
    if(k==I_GPU){
        auto_tried=1;
        if(renderer>0)gpu_close(0);else if(!gpu_open())gpu_close(1);
        return;
    }
    if(k==I_OPEN||(page==INTERNET&&k!=HOME&&k!=SHADE)){net_action_ui(k);return;}
    if(page==INTERNET)mask_clear();
    if(page==LAB&&k>=510&&k<518){
        const char *cmds[]={"drivers","pvrtest","wifistart","scan","storage","androidtest","drvlog","system"};
        page=TERM;strcpy(edit,cmds[k-510]);execute();return;
    }
    if(k==SHADE){
        if(page==SHADE)page=under;
        else{under=(page==TEST||page==CONFIRM)?HOME:page;page=SHADE;}
        return;
    }
    if(k==CLOSE_SHADE){page=under;return;}
    if(k==THEME){night=!night;return;}
    if(k==HAPTIC){if(motor){haptic=!haptic;if(haptic)pulse(40);}return;}
    if(k==VIBTEST){pulse(70);return;}
    if(k==ERASE_NOTES){notes=0;return;}
    if(haptic&&k!=BRIGHT&&k!=YES)pulse(18);
    if(k<=POWER||k==DEVICES||k==WEB||k==APK||k==LAB||k==APPS){page=k;result[0]=0;if(k==TEST){expires=now_s()+16;seconds_left=15;}return;}
    if(k==BRIGHT)setlight((x-65)*100/590);
    else if(k==RESTART||k==OFF||k==RECOVERY){pending=k;page=CONFIRM;}
    else if(k==YES&&page==CONFIRM&&standalone){
        if(!access("/run/store-on",F_OK)){
            storage_cmd("storeoff");
            if(!access("/run/store-on",F_OK)){strcpy(result,"Сначала storeoff");return;}
        }
        if(pending==RECOVERY){
            if(syscall(SYS_reboot,LINUX_REBOOT_MAGIC1,LINUX_REBOOT_MAGIC2,LINUX_REBOOT_CMD_RESTART2,"recovery")<0)
                strcpy(result,"Войди в TWRP кнопками");
        }else if(reboot(pending==OFF?RB_POWER_OFF:RB_AUTOBOOT)<0)strcpy(result,"Ошибка питания");
    }else if(page==TERM){
        int n=strlen(edit);
        if(k==500)cursor=clamp((x-65+7)/15,0,n);
        else if(k==UP)scroll=clamp(scroll+9,0,lines>18?lines-18:0);
        else if(k==DOWN)scroll=clamp(scroll-9,0,96);
        else if(k==RECALL){strcpy(edit,last);cursor=strlen(edit);}
        else if(k==CANCEL){cancel_job();edit[0]=0;cursor=0;addline("^C");}
        else if(k==DEL&&cursor){memmove(edit+cursor-1,edit+cursor,n-cursor+1);cursor--;}
        else if(k==GO)execute();
        else if((k==SPACE||(k>='a'&&k<='z'))&&n<40){
            memmove(edit+cursor+1,edit+cursor,n-cursor+1);
            edit[cursor++]=k==SPACE?' ':(char)k;
        }
    }
}
typedef struct {
    int fd,mt,slots,slot,x,y,down,press,got,empty,ignore,sx,sy,drop;
    struct input_absinfo ax,ay;
} Touch;
static Touch touch={.fd=-1};
static int keys=-1;
static int axis(int v,struct input_absinfo a,int extent){
    if(a.maximum<=a.minimum)return clamp(v,0,extent-1);
    return clamp((int)(((int64_t)v-a.minimum)*(extent-1)/((int64_t)a.maximum-a.minimum)),0,extent-1);
}
static void scan(void){
    DIR *d=opendir("/sys/class/input");if(!d)return;
    mkdir("/dev/input",0755);struct dirent *e;
    while((e=readdir(d))){
        char path[384],name[80],nodepath[320],dev[40];unsigned maj,min;
        if(!numbered(e->d_name,"event"))continue;
        snprintf(path,sizeof path,"/sys/class/input/%s/device/name",e->d_name);
        if(!line(path,name,sizeof name))continue;
        int pad=!strcmp(name,"mtk-kpd");
        int acc=!strcmp(name,"ACCDET");
        if(acc?jackfd>=0:pad?keys>=0:(touch.fd>=0||strcmp(name,"mtk-tpd")))continue;
        snprintf(path,sizeof path,"/sys/class/input/%s/dev",e->d_name);
        if(!line(path,dev,sizeof dev)||sscanf(dev,"%u:%u",&maj,&min)!=2||maj!=13||min>4095)continue;
        snprintf(nodepath,sizeof nodepath,"/dev/input/%s",e->d_name);
        if(mknod(nodepath,S_IFCHR|0600,makedev(maj,min))<0&&errno!=EEXIST)continue;
        int fd=open(nodepath,O_RDONLY|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
        if(fd<0)continue;
        if(acc){jackfd=fd;read_jack();continue;}
        if(pad){keys=fd;kpad=1;continue;}
        Touch t={.fd=fd};struct input_absinfo slot;
        t.mt=ioctl(fd,EVIOCGABS(ABS_MT_POSITION_X),&t.ax)==0&&ioctl(fd,EVIOCGABS(ABS_MT_POSITION_Y),&t.ay)==0&&t.ax.maximum>t.ax.minimum&&t.ay.maximum>t.ay.minimum;
        if(!t.mt){ioctl(fd,EVIOCGABS(ABS_X),&t.ax);ioctl(fd,EVIOCGABS(ABS_Y),&t.ay);}
        t.slots=t.mt&&ioctl(fd,EVIOCGABS(ABS_MT_SLOT),&slot)==0&&slot.maximum>0;
        snprintf(axisinfo,sizeof axisinfo,"%.24s %s X=%d..%d Y=%d..%d",e->d_name,t.slots?"MT-B":t.mt?"MT-A":"single",t.ax.minimum,t.ax.maximum,t.ay.minimum,t.ay.maximum);
        report("/run/touch",axisinfo);touch=t;connected=1;dirty=1;
    }
    closedir(d);
}
static void contact(Touch *t,struct input_event e){
    int v=e.value;
    if(e.type==EV_SYN&&e.code==SYN_DROPPED){t->drop=1;t->press=t->down=0;held=-1;dirty=1;return;}
    if(t->drop){if(e.type==EV_SYN&&e.code==SYN_REPORT)t->drop=0;return;}
    if(e.type==EV_KEY&&e.code==BTN_TOUCH)t->down=v!=0;
    if(e.type==EV_ABS){
        if(e.code==ABS_MT_SLOT)t->slot=v;
        if(t->slots&&t->slot!=0)return;
        if(t->ignore)return;
        if(e.code==ABS_MT_TRACKING_ID)t->down=v>=0;
        if(e.code==(t->mt?ABS_MT_POSITION_X:ABS_X)){t->x=axis(v,t->ax,W);t->got=1;}
        if(e.code==(t->mt?ABS_MT_POSITION_Y:ABS_Y)){t->y=axis(v,t->ay,H);t->got=1;}
        if(t->mt&&!t->slots&&t->got)t->down=1;
    }
    if(e.type!=EV_SYN)return;
    if(e.code==SYN_MT_REPORT&&!t->slots){
        if(!t->got)t->empty=1;
        t->ignore=1;
    }
    if(e.code!=SYN_REPORT)return;
    if(t->empty&&!t->got)t->down=0;
    t->ignore=t->empty=t->got=0;
    if(t->down){
        tx=t->x;ty=t->y;
        if(!t->press){
            t->sx=tx;t->sy=ty;held=at(tx,ty);taps++;t->press=1;dirty=1;
        }
        if(page==TEST)dirty=1;
        if(held==BRIGHT&&page==SHADE&&abs(ty-t->sy)<110){
            int pct=clamp((tx-65)*100/590,10,100);
            if(abs(pct-level)>=3){setlight(pct);dirty=1;}
        }
    }else if(t->press){
        int k=held;t->press=0;held=-1;dirty=1;
        if(t->sy<74&&ty-t->sy>130&&page!=SHADE)action(SHADE,0);
        else if(page==SHADE&&t->sy-ty>130)action(CLOSE_SHADE,0);
        else if(k==BRIGHT&&page==SHADE)action(k,tx);
        else if(k>=LINK_TAP&&k<=LINK_BACK&&k==at(tx,ty))send_gesture(k,t->sx,t->sy,tx,ty);
        else if(k>=0&&k==at(tx,ty))action(k,t->sx);
        else if(page==TERM&&t->sy<800&&abs(ty-t->sy)>55)action(ty>t->sy?UP:DOWN,0);

    }
}
static void home_ui(void){
    mask_clear();page=HOME;held=-1;dirty=1;pending=0;
    touch.press=touch.down=touch.got=touch.empty=touch.ignore=0;
    touch.slot=0;
}
static void auto_home(time_t t){
    if(page!=TEST)return;
    if(t>=expires)home_ui();
    else{seconds_left=clamp((int)(expires-t),1,15);dirty=1;}
}
static void keypad(struct input_event e){
    static int power,vol;
    if(e.type!=EV_KEY||e.value==2)return;
    if(e.value==1){
        snprintf(keyname,sizeof keyname,"KEY %u",e.code);
        if(e.code==KEY_VOLUMEUP)strcpy(keyname,"Vol +");
        if(e.code==KEY_VOLUMEDOWN)strcpy(keyname,"Vol -");
        if(e.code==KEY_POWER)strcpy(keyname,"Power");
        dirty=1;
    }
    if(page==SHADE&&level>=0&&(e.code==KEY_VOLUMEUP||e.code==KEY_VOLUMEDOWN)){
        if(e.value==1)setlight(level+(e.code==KEY_VOLUMEUP?10:-10));
        vol=0;return;
    }
    if(e.code==KEY_VOLUMEUP&&e.value==1){home_ui();return;}
    if(e.code==KEY_POWER)power=e.value;
    if(e.code==KEY_VOLUMEDOWN)vol=e.value;
    if(power&&vol){page=TERM;held=-1;dirty=1;}
}
static void present(panel *p){
    unsigned lut[3][256],alpha=channel(255,p->a);
    for(int i=0;i<256;i++){
        lut[0][i]=channel(i,p->r);lut[1][i]=channel(i,p->g);lut[2][i]=channel(i,p->b);
    }
    int fast16=p->width==W&&p->bytes==4&&lut[0][255]==0xff0000&&lut[1][255]==0xff00&&lut[2][255]==255;
    int fast0=p->width==W&&p->bytes==4&&lut[0][255]==255&&lut[1][255]==0xff00&&lut[2][255]==0xff0000;
    for(unsigned y=0;y<p->height;y++){
        unsigned char *dst=p->ptr+y*p->stride;
        unsigned *row=frame[y*H/p->height];
        if(fast16){
            unsigned *d=(unsigned*)dst;
            if(alpha==0xff000000u)for(int i=0;i<W;i++)d[i]=row[i]|0xff000000u;
            else if(alpha==0)for(int i=0;i<W;i++)d[i]=row[i]&0xffffffu;
            else for(int i=0;i<W;i++)d[i]=(row[i]&0xffffffu)|alpha;
            continue;
        }
        if(fast0){
            unsigned *d=(unsigned*)dst;
            for(int i=0;i<W;i++){
                unsigned c=row[i];
                d[i]=((c>>16)&255)|(c&0xff00)|((c&255)<<16)|alpha;
            }
            continue;
        }
        for(unsigned x=0;x<p->width;x++){
            unsigned c=row[x*W/p->width];
            unsigned v=alpha|lut[0][c>>16]|lut[1][(c>>8)&255]|lut[2][c&255];
            if(p->bytes==4)memcpy(dst+x*4,&v,4);
            else memcpy(dst+x*p->bytes,&v,p->bytes);
        }
    }
}
#include "video.h"
static unsigned ui_sig_mix(unsigned h,const char *s){
    while(s&&*s)h=(h^(unsigned char)*s++)*16777619u;
    return (h^0xffu)*16777619u;
}
static unsigned ui_signature(void){
    unsigned h=2166136261u;
    h=ui_sig_mix(h,cap);h=ui_sig_mix(h,temp);h=ui_sig_mix(h,state);h=ui_sig_mix(h,upt);
    h=ui_sig_mix(h,mem);h=ui_sig_mix(h,clocktext);h=ui_sig_mix(h,today);h=ui_sig_mix(h,keyname);
    int vals[]={jack,motor,usbline,voltage,connected,kpad,level,light_error,renderer};
    for(unsigned i=0;i<sizeof vals/sizeof vals[0];i++)h=(h^(unsigned)vals[i])*16777619u;
    return h;
}
static void ui(panel *p,int fd,unsigned char *map,struct fb_fix_screeninfo f,struct fb_var_screeninfo v){
    video.fd=fd;video.map=map;video.f=f;video.v=v;
    video.enabled=access("/run/no-pan",F_OK)!=0;
    addline("CactOS 0.9.18 / ARM64");addline("help  info  health  screen  input  bt");
    addline("touch  hw  gpu  system  clear  home");
    report("/run/touch","Waiting for mtk-tpd");
    time_t tick=-1;
    for(;;){
        struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);
        collect_job(ts.tv_sec);
        getwifi();
        int prior=renderer;
        if(!auto_tried&&standalone&&video.drawn>0&&!access("/system/bin/renderer",X_OK)){
            auto_tried=1;
            if(!gpu_open())gpu_close(1);
        }
        gpu_tick(ts.tv_sec);
        if(prior!=renderer)dirty=1;
        if(unlink("/run/go-home")==0)home_ui();
        if(unlink("/run/redraw")==0){video.enabled=access("/run/no-pan",F_OK)!=0;dirty=1;}
        if(tick!=ts.tv_sec){
            auto_home(ts.tv_sec);
            tick=ts.tv_sec;
            if(!connected||!kpad||(jackfd<0&&tick%5==0))scan();
            if(level<0)findlight();
            char msg[300];
            snprintf(msg,sizeof msg,"%s open=%d frames=%lu taps=%d down=%d last=%d,%d page=%d uptime=%ld",axisinfo,connected,frames,taps,touch.press,tx,ty,page,(long)tick);
            report("/run/touch",msg);
            refresh();read_devices();
            static int first=1;
            static unsigned last_sig;
            unsigned sig=ui_signature();
            if(first){first=0;notify_ui("КактОС готова к работе");last_sig=sig;dirty=1;}
            else if(sig!=last_sig){last_sig=sig;dirty=1;}
        }
        if(page==WEB||page==APK)take_frame();
        if(dirty){
            render();redraw(p);dirty=0;
        }
        struct pollfd fds[]={{touch.fd,POLLIN,0},{keys,POLLIN,0},{jackfd,POLLIN,0}};
        if(poll(fds,3,(page==WEB||page==APK)?60:250)<=0)continue;
        for(int i=0;i<3;i++){
            if(!fds[i].revents)continue;
            struct input_event ev[64];
            ssize_t n=read(fds[i].fd,ev,sizeof ev);
            if(n<0&&(errno==EAGAIN||errno==EINTR))continue;
            if(n<=0){
                close(fds[i].fd);
                if(i==2){jackfd=-1;jack=-1;}else if(i){keys=-1;kpad=0;}else{touch.fd=-1;connected=0;held=-1;}
                continue;
            }
            if(i==2){read_jack();dirty=1;continue;}
            for(size_t j=0;j<(size_t)n/sizeof *ev;j++){
                int previous=page;
                if(i)keypad(ev[j]);
                else{
                    if(ev[j].type==EV_SYN&&ev[j].code==SYN_REPORT)frames++;
                    contact(&touch,ev[j]);
                }
                if(previous!=page)dirty=1;
            }
        }
    }
}
