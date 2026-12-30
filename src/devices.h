/* Explicit, local adapters for controls exposed by the vendor kernel. */
static int motor,haptic,jackfd=-1,jack=-1,usbline=-1,voltage=-1;
static int motor_error,light_error;
static char keyname[32]="--",clocktext[8]="--:--",today[96]="",note[3][110];
static int notes;
static void notify_ui(const char *msg){
    if(notes<3)notes++;
    for(int j=notes-1;j>0;j--)strcpy(note[j],note[j-1]);
    snprintf(note[0],sizeof note[0],"%.8s  %s",upt,msg);
    dirty=1;
}
static int write_int(const char *path,int n){
    if(!standalone)return -1;
    int fd=open(path,O_WRONLY|O_CLOEXEC|O_NOFOLLOW);
    if(fd<0)return -1;
    char s[20];int len=snprintf(s,sizeof s,"%d\n",n);
    ssize_t count=write(fd,s,len);close(fd);
    return count==len?0:-1;
}
static void pulse(int ms){
    if(!motor||!standalone)return;
    static int64_t previous;
    struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);
    int64_t now=(int64_t)t.tv_sec*1000+t.tv_nsec/1000000;
    if(now-previous<180)return;
    previous=now;
    ms=clamp(ms,12,70);
    motor_error=motor==1?(write_int(MOTOR "duration",ms)||write_int(MOTOR "activate",1)):write_int(TIMED,ms)!=0;
    if(motor_error){haptic=0;notify_ui("Ошибка вибромотора");}
}
static void read_jack(void){
    unsigned long flags=0,available=0;
    if(jackfd<0||ioctl(jackfd,EVIOCGBIT(EV_SW,sizeof available),&available)<0||
       !(available&((1UL<<SW_HEADPHONE_INSERT)|(1UL<<SW_MICROPHONE_INSERT)))||
       ioctl(jackfd,EVIOCGSW(sizeof flags),&flags)<0)return;
    int next=(flags&(1UL<<SW_MICROPHONE_INSERT))?2:(flags&(1UL<<SW_HEADPHONE_INSERT))?1:0;
    if(next!=jack&&jack>=0)notify_ui(next?"Подключены наушники":"Наушники отключены");
    jack=next;
}
static void read_devices(void){
    int u=number("/sys/class/power_supply/usb/online",-1);
    if(usbline>=0&&u>=0&&usbline!=u)notify_ui(u?"Питание по USB":"USB отключён");
    usbline=u;
    int v=number("/sys/class/power_supply/battery/voltage_now",-1);
    voltage=v>2500000&&v<5500000?v/1000:v>2500&&v<5500?v:-1;
    motor=motor_kind();if(!motor)haptic=0;
    static char last_inputs[168];
    char msg[168];
    snprintf(msg,sizeof msg,"kpd=%d key=%s ACCDET=%d jack=%d motor=%d motor_error=%d light_error=%d",
        kpad,keyname,jackfd>=0,jack,motor,motor_error,light_error);
    if(strcmp(msg,last_inputs)){strcpy(last_inputs,msg);report("/run/inputs",msg);}
    time_t epoch=time(NULL);struct tm tm;
    if(epoch>=1577836800&&epoch<4102444800LL){
        epoch+=10800;
        gmtime_r(&epoch,&tm);
        const char *months[]={"января","февраля","марта","апреля","мая","июня","июля","августа","сентября","октября","ноября","декабря"};
        strftime(clocktext,sizeof clocktext,"%H:%M",&tm);
        snprintf(today,sizeof today,"%d %s   /   UTC+3",tm.tm_mday,months[tm.tm_mon]);
    }else{
        snprintf(clocktext,sizeof clocktext,"%.5s",upt);
        strcpy(today,"Время работы");
    }
}
