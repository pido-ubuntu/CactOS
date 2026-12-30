static int write_int(const char *path,int n);
static int number(const char *path,int bad){
    char b[64],*end;
    if(!line(path,b,sizeof b))return bad;
    long v=strtol(b,&end,10);
    return end!=b && v>=-1000000 && v<=1000000?(int)v:bad;
}
static long long number_ll(const char *path,long long bad){
    char b[64],*end;
    if(!line(path,b,sizeof b))return bad;
    long long v=strtoll(b,&end,10);
    return end!=b?v:bad;
}
#define PS "/sys/class/power_supply/battery/"
static int battery_percent(void){
    int p=number(PS "capacity",-1);
    if(p>=0&&p<=100)return p;
    p=number(PS "Battery_Capacity",-1);
    if(p>=0&&p<=100)return p;
    p=number(PS "batt_capacity",-1);
    if(p>=0&&p<=100)return p;
    long long full=number_ll(PS "charge_full",0);
    if(full>0){
        long long now=number_ll(PS "charge_now",-1);
        if(now<0)now=number_ll(PS "charge_counter",-1);
        if(now>=0){int q=(int)(now*100/full);if(q>=0&&q<=100)return q;}
    }
    long long efull=number_ll(PS "energy_full",0);
    if(efull>0){
        long long enow=number_ll(PS "energy_now",-1);
        if(enow>=0){int q=(int)(enow*100/efull);if(q>=0&&q<=100)return q;}
    }
    return -1;
}
static void battery(char *cap,char *temp,char *state){
    int pct=battery_percent();
    int t=number(PS "temp",-999);
    strcpy(cap,"--");strcpy(temp,"--");
    if(pct>=0&&pct<=100)snprintf(cap,24,"%d%%",pct);
    if(t>=-400&&t<=1000)snprintf(temp,24,"%s%d.%d C",t<0?"-":"",abs(t)/10,abs(t)%10);
    if(!line(PS "status",state,32))strcpy(state,"--");
}
static void power_dump(void){
    const char *dirs[]={PS,"/sys/class/power_supply/charger","/sys/class/power_supply/usb","/sys/class/power_supply/ac",NULL};
    for(int i=0;dirs[i];i++){
        DIR *d=opendir(dirs[i]);if(!d)continue;
        printf("=== %s ===\n",dirs[i]);
        struct dirent *e;
        while((e=readdir(d))){
            if(e->d_name[0]=='.')continue;
            char p[400],b[80];snprintf(p,sizeof p,"%s%s",dirs[i],e->d_name);
            printf("%-24s %s\n",e->d_name,line(p,b,sizeof b)?b:"?");
        }
        closedir(d);
    }
}
static int torch_level(void){
    return number("/sys/class/leds/flashlight/brightness",-1)>0;
}
static int torch_set(int on){
    int mx=number("/sys/class/leds/flashlight/max_brightness",-1);
    if(mx<=0)mx=255;
    return write_int("/sys/class/leds/flashlight/brightness",on?mx:0);
}
static void health(void){
    char cap[24],temp[24],state[32];battery(cap,temp,state);
    printf("Battery       %s / %s\nBattery temp  %s\n",cap,state,temp);
    showfile("Backlight","/run/light");
    showfile("Torch","/sys/class/leds/flashlight/brightness");
}
#define MOTOR "/sys/class/leds/vibrator/"
#define TIMED "/sys/class/timed_output/vibrator/enable"
static int motor_kind(void){
    if(access(MOTOR "duration",W_OK)==0&&access(MOTOR "activate",W_OK)==0)return 1;
    return access(TIMED,W_OK)==0?2:0;
}
static void hardware(void){
    printf("Vibrator     %s\n",motor_kind()==1?"leds duration/activate":motor_kind()==2?"timed_output":"unavailable");
    showfile("Inputs","/run/inputs");
    showfile("Touch","/run/touch");
    showfile("FB","/run/video");
    health();
    showfile("Voltage uV","/sys/class/power_supply/battery/voltage_now");
    showfile("USB online","/sys/class/power_supply/usb/online");
    const char *tables[]={"/proc/devices","/proc/misc","/proc/modules"};
    int matches=0;
    for(int i=0;i<3;i++){
        FILE *f=fopen(tables[i],"r");if(!f)continue;
        char buf[256],name[80];
        while(fgets(buf,sizeof buf,f)&&matches<24){
            if(sscanf(buf,i==2?"%79s":"%*u %79s",name)!=1)continue;
            if(strcasestr(name,"wmt")||strcasestr(name,"stpbt")||strcasestr(name,"btmtk")||
               strcasestr(name,"bluetooth")||strcasestr(name,"connsys")||strcasestr(name,"btif")){
                printf("%-13s %s\n",tables[i],name);matches++;
            }
        }
        fclose(f);
    }
    if(!matches)puts("No visible MTK BT entries in proc");
    const char *paths[]={"backlight","leds","bluetooth","rfkill","wmt","stpbt","iio","sound","sensors","power_supply",NULL};
    for(int i=0;paths[i];i++){
        char dir[96];snprintf(dir,sizeof dir,"/sys/class/%s",paths[i]);
        DIR *d=opendir(dir);
        if(!d)continue;
        printf("%-13s",paths[i]);struct dirent *e;int count=0;
        while((e=readdir(d))&&count<16)if(e->d_name[0]!='.'){printf(" %.40s",e->d_name);count++;}
        puts(count?"":" --");closedir(d);
    }
}
static void show_text(const char *path){
    FILE *f=fopen(path,"r");
    if(!f){printf("%s: unavailable\n",path);return;}
    char b[512];int n=0;
    while(fgets(b,sizeof b,f)&&n<80){
        fputs(b,stdout);
        if(b[0]&&b[strlen(b)-1]!='\n')putchar('\n');
        n++;
    }
    fclose(f);
}
static void mksnd(void){
    mkdir("/dev/snd",0755);
    DIR *d=opendir("/sys/class/sound");
    if(!d)return;
    struct dirent *e;
    while((e=readdir(d))){
        if(e->d_name[0]=='.')continue;
        char p[300],b[64];snprintf(p,sizeof p,"/sys/class/sound/%s/dev",e->d_name);
        unsigned a,c;
        if(!line(p,b,sizeof b)||sscanf(b,"%u:%u",&a,&c)!=2||a<1||a>4095||c>255)continue;
        char node[340];snprintf(node,sizeof node,"/dev/snd/%s",e->d_name);
        if(mknod(node,S_IFCHR|0660,makedev(a,c))&&errno!=EEXIST){}
    }
    closedir(d);
}
static void sound_info(void){
    mksnd();
    const char *files[]={"/proc/asound/cards","/proc/asound/pcm","/proc/asound/devices"};
    for(int i=0;i<3;i++){
        FILE *f=fopen(files[i],"r");
        if(!f){printf("%s unavailable\n",files[i]);continue;}
        printf("=== %s ===\n",files[i]);
        char b[256];int n=0;
        while(fgets(b,sizeof b,f)&&n<40){fputs(b,stdout);n++;}
        fclose(f);
    }
    DIR *d=opendir("/sys/class/sound");
    if(d){
        puts("=== /sys/class/sound ===");
        struct dirent *e;
        while((e=readdir(d))){
            if(e->d_name[0]=='.')continue;
            char p[300],b[64];
            snprintf(p,sizeof p,"/sys/class/sound/%s/dev",e->d_name);
            printf("%-14s %s\n",e->d_name,line(p,b,sizeof b)?b:"?");
        }
        closedir(d);
    }
    node("/dev/snd");
}
static void gpu_info(void){
    showfile("Rendering","/run/renderer");
    const char *names[]={"/sys/module/pvrsrvkm","/sys/class/drm/card0","/sys/class/drm/renderD128","/sys/class/misc/pvrsrvkm","/dev/pvrsrvkm","/dev/dri/renderD128","/sys/kernel/ged","/proc/gpufreq",NULL};
    for(int i=0;names[i];i++)node(names[i]);
    DIR *d=opendir("/sys/class/devfreq");struct dirent *e;
    if(d){
        while((e=readdir(d)))if(strcasestr(e->d_name,"gpu")||strcasestr(e->d_name,"mfg")){
            char p[400];snprintf(p,sizeof p,"/sys/class/devfreq/%s/cur_freq",e->d_name);showfile("GPU Hz",p);
        }
        closedir(d);
    }
}
