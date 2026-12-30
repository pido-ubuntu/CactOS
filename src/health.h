static int number(const char *path,int bad){
    char b[64],*end;
    if(!line(path,b,sizeof b))return bad;
    long v=strtol(b,&end,10);
    return end!=b && v>=-1000000 && v<=1000000?(int)v:bad;
}
static void battery(char *cap,char *temp,char *state){
    int pct=number("/sys/class/power_supply/battery/capacity",-1);
    int t=number("/sys/class/power_supply/battery/temp",-999);
    strcpy(cap,"--");strcpy(temp,"--");
    if(pct>=0&&pct<=100)snprintf(cap,24,"%d%%",pct);
    if(t>=-400&&t<=1000)snprintf(temp,24,"%s%d.%d C",t<0?"-":"",abs(t)/10,abs(t)%10);
    if(!line("/sys/class/power_supply/battery/status",state,32))strcpy(state,"--");
}
static void health(void){
    char cap[24],temp[24],state[32];battery(cap,temp,state);
    printf("Battery       %s / %s\nBattery temp  %s\n",cap,state,temp);
    showfile("Backlight","/run/light");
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
