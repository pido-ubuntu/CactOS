/* Read-only peripheral survey for the planned Pico-style mode. */
static void pico_probe(void){
    puts("Pico / peripherals (read-only survey)");
    static const struct { const char *label,*path; } dirs[]={
        {"gpio","/sys/class/gpio"},
        {"pwm","/sys/class/pwm"},
        {"leds","/sys/class/leds"},
        {"i2c","/sys/bus/i2c/devices"},
        {"spi","/sys/bus/spi/devices"},
        {"iio","/sys/bus/iio/devices"},
        {"tty","/sys/class/tty"},
    };
    for(unsigned k=0;k<sizeof dirs/sizeof dirs[0];k++){
        DIR *d=opendir(dirs[k].path);
        if(!d){printf("%-6s unavailable\n",dirs[k].label);continue;}
        printf("%-6s",dirs[k].label);
        struct dirent *e;int n=0;
        while((e=readdir(d))){
            const char *nm=e->d_name;
            if(nm[0]=='.')continue;
            if(!strcmp(dirs[k].label,"tty")&&strncmp(nm,"ttyMT",5)&&strncmp(nm,"ttyHS",5)&&
               strncmp(nm,"ttyS",4)&&strncmp(nm,"ttyGS",5)&&strncmp(nm,"ttyACM",6)&&strncmp(nm,"ttyUSB",6))continue;
            printf(" %.28s",nm);
            if(++n>=16)break;
        }
        puts(n?"":" --");closedir(d);
    }
    DIR *d=opendir("/sys/bus/iio/devices");
    if(d){
        struct dirent *e;
        while((e=readdir(d))){
            if(strncmp(e->d_name,"iio:device",10))continue;
            char p[256],b[80];
            snprintf(p,sizeof p,"/sys/bus/iio/devices/%s/name",e->d_name);
            printf("iio    %-14s %s\n",e->d_name,line(p,b,sizeof b)?b:"?");
        }
        closedir(d);
    }
    d=opendir("/dev");
    if(d){
        struct dirent *e;int n=0;
        printf("dev   ");
        while((e=readdir(d))){
            const char *nm=e->d_name;
            if(strncmp(nm,"i2c-",4)&&strncmp(nm,"spidev",6)&&strncmp(nm,"ttyMT",5)&&
               strncmp(nm,"ttyHS",5)&&strncmp(nm,"ttyS",4)&&strncmp(nm,"ttyGS",5))continue;
            printf(" %.28s",nm);
            if(++n>=16)break;
        }
        puts(n?"":" --");closedir(d);
    }
    showfile("gpio sysfs","/sys/class/gpio/export");
    showfile("pwm sysfs","/sys/class/pwm/pwmchip0/export");
}
static void list_dir(const char *path){
    DIR *d=opendir(path);
    if(!d){printf("%s: unavailable\n",path);return;}
    struct dirent *e;int n=0;
    while((e=readdir(d))){
        if(e->d_name[0]=='.')continue;
        printf("%s%s\n",e->d_name,(e->d_type==DT_DIR)?"/":"");
        if(++n>=60)break;
    }
    closedir(d);
    if(!n)puts("(empty)");
}
static void find_dir(const char *path,const char *pat,int depth,int *count){
    if(depth>6||*count>=40)return;
    DIR *d=opendir(path);
    if(!d)return;
    struct dirent *e;
    while((e=readdir(d))&&*count<40){
        const char *n=e->d_name;
        if(!strcmp(n,".")||!strcmp(n,".."))continue;
        char p[512];
        if(strlen(path)+strlen(n)+2>=sizeof p)continue;
        snprintf(p,sizeof p,"%s%s%s",path,strcmp(path,"/")?"/":"",n);
        struct stat st;
        if(lstat(p,&st))continue;
        if(S_ISDIR(st.st_mode)){
            if(strstr(n,pat)){printf("%s/\n",p);(*count)++;}
            find_dir(p,pat,depth+1,count);
        }else if(strstr(n,pat)){printf("%s\n",p);(*count)++;}
    }
    closedir(d);
}
