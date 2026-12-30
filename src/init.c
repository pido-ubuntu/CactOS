/* CactOS early userspace. Runtime services require explicit USB commands. */
#define _GNU_SOURCE
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>
#include <fcntl.h>
#include <errno.h>
#include <ctype.h>
#include <signal.h>
#include <time.h>
#include <sys/reboot.h>
#include <sys/syscall.h>
#include <linux/reboot.h>

static int standalone;
static int line(const char *p,char *buf,size_t sz){
    FILE *f=fopen(p,"r"); if(!f)return 0;
    int ok=fgets(buf,sz,f)!=NULL;fclose(f);
    if(ok) buf[strcspn(buf,"\r\n")]=0;
    return ok;
}
#include "panel.h"
static void showfile(const char *label,const char *path){
    char b[192];printf("%-13s %s\n",label,line(path,b,sizeof b)?b:"unavailable");
}
static void system_info(void){
    struct utsname u;
    if(!uname(&u))printf("Kernel        %s %s (%s)\n",u.sysname,u.release,u.machine);
    printf("CactOS        0.9.19 / %s / %zu-bit userspace\n",standalone?"init":"probe",sizeof(void*)*8);
    showfile("Online CPUs","/sys/devices/system/cpu/online");
    char uptime[64];
    if(line("/proc/uptime",uptime,sizeof uptime)){
        uptime[strcspn(uptime," .")]=0;
        printf("Uptime        %s s\n",uptime);
    }
    FILE *f=fopen("/proc/meminfo","r");
    if(f){
        char b[120];
        while(fgets(b,sizeof b,f))
            if(!strncmp(b,"MemTotal:",9)||!strncmp(b,"MemAvailable:",13))fputs(b,stdout);
        fclose(f);
    }
}
static void node(const char *p){
    struct stat s;
    if(!stat(p,&s)) printf("  visible   %s (%s)\n",p,S_ISCHR(s.st_mode)?"char":S_ISDIR(s.st_mode)?"dir":"node");
    else printf("  %-9s %s\n",errno==ENOENT?"not seen":errno==EACCES?"denied":"unknown",p);
}
static int numbered(const char *name,const char *pref){
    size_t n=strlen(pref);
    if(strncmp(name,pref,n)||!isdigit((unsigned char)name[n]))return 0;
    for(const char *p=name+n;*p;p++)if(!isdigit((unsigned char)*p))return 0;
    return 1;
}
static void bluetooth(void){
    puts("BT / local interfaces only");
    DIR *d=opendir("/sys/class/bluetooth"); struct dirent *e;
    if(!d) puts("  HCI class unavailable or hidden");
    else{
        int count=0;
        while((e=readdir(d))) if(numbered(e->d_name,"hci")){
            printf("  Linux HCI %s\n",e->d_name);count++;
        }
        if(!count)puts("  HCI: no visible adapters");
        closedir(d);
    }
    const char *names[]={"/dev/stpbt","/dev/stpbtfwlog","/dev/stpwmt","/dev/wmtWifi","/dev/btmtk","/dev/ttyMT2",NULL};
    for(int i=0;names[i];i++)node(names[i]);
    d=opendir("/sys/class/rfkill");
    if(d){
        while((e=readdir(d)))if(numbered(e->d_name,"rfkill")){
            char path[360],value[64];
            snprintf(path,sizeof path,"/sys/class/rfkill/%s/type",e->d_name);
            if(!line(path,value,sizeof value)||strcmp(value,"bluetooth")) continue;
            printf("  Bluetooth   %s\n",e->d_name);
            const char *parts[]={"soft","hard",NULL};
            for(int i=0;parts[i];i++){
                snprintf(path,sizeof path,"/sys/class/rfkill/%s/%s",e->d_name,parts[i]);
                showfile(parts[i],path);
            }
        }
        closedir(d);
    }
    puts("Presence is not proof of an active transport.");
}
static void display(void){
    node("/dev/graphics/fb0"); node("/dev/fb0");node("/dev/dri/card0");
    showfile("Framebuffer","/sys/class/graphics/fb0/name");
    showfile("Virtual size","/sys/class/graphics/fb0/virtual_size");
    showfile("Pixel bits","/sys/class/graphics/fb0/bits_per_pixel");
}
static void input(void){
    DIR *d=opendir("/sys/class/input");struct dirent *e;int n=0;
    if(d){
        while((e=readdir(d)))if(numbered(e->d_name,"event")){
            char p[340];snprintf(p,sizeof p,"/sys/class/input/%s/device/name",e->d_name);
            showfile(e->d_name,p);n++;
        }
        closedir(d);
    }
    if(!n)puts("No input devices visible.");
}
#include "health.h"
#include "disk.h"
#include "drivers.h"
#include "pico.h"
#include "netcommon.h"
#if defined(__aarch64__)
#include "mtk.h"
#include "runtime.h"
#include "netservice.h"
#endif
#include "fog.h"
static void kmsg_tail(void){
    int fd=open("/dev/kmsg",O_RDONLY|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
    if(fd<0){perror("/dev/kmsg");return;}
    char b[4096],last[64][160];int n=0;
    for(int i=0;i<16384;i++){
        ssize_t r=read(fd,b,sizeof b-1);
        if(r<=0)break;
        b[r]=0;
        char *m=strchr(b,';');if(m)m++;else m=b;
        char *nl=strchr(m,'\n');if(nl)*nl=0;
        if(n>=64)memmove(last[0],last[1],63*160);
        else n++;
        snprintf(last[n-1],160,"%.155s",m);
    }
    close(fd);
    if(!standalone||!n){puts("kmsg unavailable");return;}
    for(int i=0;i<n;i++)printf("%s\n",last[i]);
}
static void help(void){
    puts("storage storeon storeoff save TEXT load\nandroidtest vendor wifistart drvlog kmsg radio");
    puts("USB: wmtcheck wmtrun wifion wifioff egltest glbench drvlog");
    puts("pvrtest  test DRM + pvr_sync\nhwcheck  verify vendor hashes\nwifiload  USB only, experimental MTK modules");
    puts("drivers  inspect GPU and Wi-Fi, mount vendor read-only\nwifi     wireless status\nscan     scan on wlan0");
    puts("system  boot source\ngpu     GPU nodes\nhw      device interfaces\nhealth  battery and temperature\nsound   create /dev/snd and show ALSA devices\npico    GPIO/UART/I2C/SPI/PWM survey\nls [dir] list a directory\nfind PAT [dir] search names under /sys\ncat FILE show a text file\nbootloader reboot into fastboot\npower   battery/charger sysfs dump\ntorch   on/off/toggle flashlight\nsd      microSD block devices\nstorage internal userdata\ntouch   touch diagnostics\ninfo    kernel, CPUs, RAM and uptime\n"
         "bt      local Bluetooth and MediaTek nodes\n"
         "screen  display nodes and framebuffer mode\n"
         "input   kernel input device names\n"
         "all     run all probes\n"
         "clear   clear the console");
    if(!standalone)puts("exit    return to host");
}
static int command(char *s){
    s+=strspn(s," \t"); size_t n=strlen(s);
    while(n&&isspace((unsigned char)s[n-1]))s[--n]=0;
    if(!*s)return 0;
    if(!strcmp(s,"help")||!strcmp(s,"?"))help();
    else if(!strcmp(s,"info"))system_info();
    else if(!strcmp(s,"bt"))bluetooth();
    else if(!strcmp(s,"input"))input();
    else if(!strcmp(s,"health"))health();
    else if(!strcmp(s,"sound"))sound_info();
    else if(!strcmp(s,"pico"))pico_probe();
    else if(!strcmp(s,"ls"))list_dir("/");
    else if(!strncmp(s,"ls ",3))list_dir(s+3);
    else if(!strncmp(s,"find ",5)){
        char pat[64]="",base[128]="/sys";
        sscanf(s+5,"%63s %127s",pat,base);
        int count=0;find_dir(base,pat,0,&count);
        if(!count)puts("(no matches)");
    }
    else if(!strcmp(s,"power"))power_dump();
    else if(!strncmp(s,"torch",5)){
        const char *tail=s+5;
        while(*tail==' ')tail++;
        int on=!strcmp(tail,"off")?0:!strcmp(tail,"on")?1:!torch_level();
        if(torch_set(on))puts("Torch unavailable");
        else printf("Torch %s\n",on?"on":"off");
    }
    else if(!strcmp(s,"cat")||!strncmp(s,"cat ",4))show_text(s[3]?s+4:"/proc/version");
    else if(!strcmp(s,"bootloader")){
        sync();
        if(syscall(SYS_reboot,LINUX_REBOOT_MAGIC1,LINUX_REBOOT_MAGIC2,LINUX_REBOOT_CMD_RESTART2,"bootloader")<0)
            perror("reboot bootloader");
        return 0;
    }
    else if(!strcmp(s,"sd")||!strcmp(s,"sdcard"))sdcard_info();
    else if(!strcmp(s,"hw"))hardware();
    else if(!strcmp(s,"system"))showfile("Boot source","/run/system");
    else if(!strcmp(s,"kmsg"))kmsg_tail();
    else if(!strcmp(s,"radio")){
        WifiState v={0};
        if(net_read(&v))printf("radio %s attempts=%d scan=%ds chip=0x%x\n",v.msg,v.single?1:8,v.slow?8:4,v.chip);
        FILE *cfg=fopen("/vendor/firmware/WMT_SOC.cfg","r");
        if(cfg){char l[180];while(fgets(l,sizeof l,cfg))if(strchr(l,'='))fputs(l,stdout);fclose(cfg);}
        else puts("WMT_SOC.cfg unavailable");
    }
    else if(!strcmp(s,"gpu")){showfile("Shell","/run/renderer");drm_probe(1);gpu_info();}
#if defined(__aarch64__)
    else if(!strcmp(s,"androidtest"))android_test();
    else if(!strcmp(s,"wifistart")||!strcmp(s,"wifion")||!strcmp(s,"wifioff")||!strcmp(s,"wmtrun")||!strcmp(s,"wifiload"))puts(net_request(!strcmp(s,"wifioff")?W_STOP:W_ENABLE,NULL,NULL)?"No network worker":"Queued. Check Internet in shade.");
    else if(!strcmp(s,"drvlog"))driver_log();
    else if(!strcmp(s,"glbench"))spawn_runtime(3);
    else if(!strcmp(s,"hwcheck"))check_drivers();
    else if(!strcmp(s,"pvrtest"))pvr_test();
#endif
    else if(!strcmp(s,"drivers")){
        if(!vendor_mount()){
            puts("vendor mounted read only");
            node("/vendor/firmware/rgx.fw");node("/vendor/lib/modules/wmt_drv.ko");
        }
        node("/sys/class/drm/card0");node("/sys/class/drm/renderD128");
        node("/sys/module/wmt_drv");node("/sys/module/wlan_drv_gen4m");
        if(access("/sys/class/net/wlan0",F_OK))puts("No wlan0. Try wifistart.");
        else showfile("wlan0","/sys/class/net/wlan0/operstate");
    }
    else if(!strcmp(s,"vendor")){if(!vendor_mount())vendor_files();}
    else if(!strcmp(s,"storage")||!strcmp(s,"storeon")||!strcmp(s,"storeoff")||!strcmp(s,"load")||!strncmp(s,"save ",5))storage_cmd(s);
    else if(!strcmp(s,"wifi")){WifiState summary={0};if(net_read(&summary))printf("Wi-Fi %s %s %s\n",summary.msg,summary.active,summary.ip);for(int i=0;i<summary.n;i++)printf("%d dBm %s\n",summary.ap[i].rssi,summary.ap[i].ssid);wifi_info();}
    else if(!strcmp(s,"scan")){if(!standalone)wscan();else puts(net_request(W_SCAN,NULL,NULL)?"No network worker":"Scan queued. See Internet or wifi.");}
    else if(!strcmp(s,"video"))showfile("Video","/run/video");
    else if(!strcmp(s,"touch"))showfile("Touch","/run/touch");
    else if(!strcmp(s,"screen")||!strcmp(s,"display"))display();
    else if(!strcmp(s,"all")){system_info();bluetooth();display();input();health();}
    else if(!strcmp(s,"clear"))printf("\033[2J\033[H");
    else if(!strcmp(s,"exit")&&!standalone)return 1;
    else puts("Unknown command. Type help.");
    return 0;
}
#if defined(__arm__) || defined(__aarch64__)
#include "usb.h"
#endif
#include "ui.h"
static void mount_virtual(const char *type,const char *dir){
    if(mount(type,dir,type,MS_NOSUID|MS_NOEXEC,NULL)<0&&errno!=EBUSY)
        fprintf(stderr,"%s: %s\n",dir,strerror(errno));
}
static void init_linux(void){
    mount_virtual("proc","/proc");mount_virtual("sysfs","/sys");
    /* A missing firmware file must fail quickly: wlan_drv requests wifi.cfg
       without a userspace uevent helper, otherwise request_firmware blocks
       the WMT worker for 60 s and the Wi-Fi power-on times out. */
    int fwt=open("/sys/class/firmware/timeout",O_WRONLY|O_CLOEXEC);
    if(fwt>=0){if(write(fwt,"1\n",2)<0){}close(fwt);}
    if(!access("/proc/filesystems",R_OK)) {
        FILE *fs=fopen("/proc/filesystems","r");char f[96];
        if(fs){while(fgets(f,sizeof f,fs))if(strstr(f,"devtmpfs")){mount_virtual("devtmpfs","/dev");break;}fclose(fs);}
    }
    int fd=open("/dev/console",O_RDWR);
    if(fd>=0){for(int i=0;i<3;i++)dup2(fd,i);if(fd>2)close(fd);}
    signal(SIGCHLD,SIG_IGN);
}
int main(int argc,char **argv){
    standalone=getpid()==1;
    if(standalone) {
        init_linux();
#if defined(__aarch64__)
        if(fork()==0){run_network();_exit(1);}
#endif
        drm_probe(0);
        /* pstore console may retain this across a warm reboot. */
        if(mknod("/dev/kmsg",S_IFCHR|0600,makedev(1,11))==0||errno==EEXIST){
            int k=open("/dev/kmsg",O_WRONLY|O_CLOEXEC|O_NOFOLLOW);
            if(k>=0){dprintf(k,"<5>CactOS-0919: PID 1 entered initramfs\n");close(k);}
        }
        /* Do not let an unsupported framebuffer kill PID 1. */
        if(fork()==0){
            /* The USB console survives a hung or crashed UI. Only supervise our own child. */
            signal(SIGCHLD,SIG_DFL);
            for(;;){
                pid_t child=fork();
                if(child==0){
                    for(int i=0;i<60;i++){
                        if(draw_panel())_exit(0);
                        usleep(400000);
                    }
                    _exit(1);
                }
                if(child>0){
                    for(;;){
                        pid_t r=waitpid(child,NULL,WNOHANG);
                        if(r==child||(r<0&&errno!=EINTR))break;
                        if(unlink("/run/restart-ui")==0){
                            kill(child,SIGKILL);
                            while(waitpid(child,NULL,0)<0&&errno==EINTR){}
                            break;
                        }
                        usleep(200000);
                    }
                }
                sleep(1);
            }
        }
    }
    setvbuf(stdout,NULL,_IONBF,0);
    puts("\033[1;32m   _|_   CactOS 0.9.19   /   cactus\033[0m");
#if defined(__arm__) || defined(__aarch64__)
    if(standalone && fork()==0)usb_session();
#endif
    if(standalone)puts("PID 1 ready. Use system to see boot source.");
    else puts("Diagnostic mode. No mounts.");
    if(argc>1&&!standalone){
        for(int i=1;i<argc;i++)if(command(argv[i]))break;
        return 0;
    }
    system_info();puts("Type help for commands.");
    char buf[128];
    for(;;){
        printf("cactus> ");
        if(!fgets(buf,sizeof buf,stdin)){
            if(!standalone)return 0;
            clearerr(stdin);sleep(3);continue;
        }
        if(command(buf)&&!standalone)return 0;
    }
}
