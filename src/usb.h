/* Private laboratory Linux CDC ACM serial gadget for the diagnostic image only.
   No filesystem bridge, host execution, arbitrary commands or radio configuration. */
#include <termios.h>
#include <poll.h>
#include "link.h"
#if defined(__aarch64__)
#endif
#define BASE "/sys/kernel/config/usb_gadget/cactos"
static int attr(const char *name,const char *s){
    int fd=open(name,O_WRONLY|O_CLOEXEC);
    if(fd<0)return 0;
    size_t sz=strlen(s);
    ssize_t n=write(fd,s,sz);close(fd);
    return n==(ssize_t)sz;
}
static int make_dir(const char *s){
    return mkdir(s,0755)==0||errno==EEXIST;
}
static int connect_acm(void){
    if(access("/sys/class/udc",F_OK))return 0;
    if(mount("configfs","/sys/kernel/config","configfs",MS_NOSUID|MS_NOEXEC|MS_NODEV,NULL)<0&&errno!=EBUSY)return 0;
    if(mkdir(BASE,0755)<0)return 0;
    if(!attr(BASE "/idVendor","0x0525")||!attr(BASE "/idProduct","0xa4a7")||
       !attr(BASE "/bDeviceClass","0x02")||!make_dir(BASE "/strings/0x409")||
       !attr(BASE "/strings/0x409/manufacturer","CactOS Lab")||
       !attr(BASE "/strings/0x409/product","CactOS diagnostics")||
       !make_dir(BASE "/configs/c.1")||!attr(BASE "/configs/c.1/MaxPower","100")||
       !make_dir(BASE "/functions/acm.usb0")||
       symlink(BASE "/functions/acm.usb0",BASE "/configs/c.1/acm.usb0")<0)return 0;
    for(int i=0;i<24;i++){
        DIR *dir=opendir("/sys/class/udc");struct dirent *entry;
        if(dir){
            int ok=0;
            while((entry=readdir(dir)))if(entry->d_name[0]!='.'&&attr(BASE "/UDC",entry->d_name)){ok=1;break;}
            closedir(dir);if(ok)return 1;
        }
        usleep(250000);
    }
    return 0;
}
static void usb_command(char *s){
#if defined(__aarch64__)
    if(!strcmp(s,"wmtcheck")){spawn_runtime(0);return;}
    if(!strcmp(s,"egltest")){spawn_runtime(2);return;}
    if(!strcmp(s,"glbench")){spawn_runtime(3);return;}
    if(!strcmp(s,"drvlog")){driver_log();return;}
#endif
    if(!strcmp(s,"renderlog")){showfile("Renderer","/run/renderer");return;}
    if(!strcmp(s,"panoff")||!strcmp(s,"panon")||!strcmp(s,"redraw")){
        if(!strcmp(s,"panoff")){
            int fd=open("/run/no-pan",O_CREAT|O_WRONLY|O_NOFOLLOW,0600);
            if(fd<0){puts("Cannot set copy mode");return;}
            close(fd);
        }
        if(!strcmp(s,"panon"))unlink("/run/no-pan");
        int fd=open("/run/redraw",O_CREAT|O_WRONLY|O_NOFOLLOW,0600);
        if(fd<0)puts("Request failed");
        else{close(fd);puts("Queued. Check video.");}
        return;
    }
    if(!strcmp(s,"home")||!strcmp(s,"uirestart")){
        const char *path=!strcmp(s,"home")?"/run/go-home":"/run/restart-ui";
        int fd=open(path,O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW,0600);
        if(fd<0)puts("Request failed");
        else{close(fd);puts("Queued. Check touch for current UI status.");}
        return;
    }
    if(!strcmp(s,"help"))puts("video       display status\nredraw      request redraw\npanoff      copy only\npanon       submit to display driver\nhome       return to launcher\nuirestart  restart UI and input, clear terminal history");
    command(s);
}
static void usb_session(void){
    for(int i=0;i<32&&access("/sys/class/udc",F_OK);i++)usleep(250000);
    if(!connect_acm())_exit(1);
    signal(SIGHUP,SIG_IGN);signal(SIGPIPE,SIG_IGN);
    for(;;){
        char b[40];unsigned maj,min;
        if(access("/dev/ttyGS0",F_OK)&&line("/sys/class/tty/ttyGS0/dev",b,sizeof b)&&
           sscanf(b,"%u:%u",&maj,&min)==2&&maj&&maj<4096&&min<256)
            mknod("/dev/ttyGS0",S_IFCHR|0600,makedev(maj,min));
        int fd=open("/dev/ttyGS0",O_RDWR|O_NOCTTY);
        if(fd<0){sleep(1);continue;}
        struct termios t;
        if(tcgetattr(fd,&t)==0){
            cfmakeraw(&t);t.c_oflag|=OPOST|ONLCR;t.c_cflag|=CLOCAL|CREAD;
            tcsetattr(fd,TCSANOW,&t);
        }
        if(dup2(fd,1)<0||dup2(fd,2)<0)_exit(2);
        clearerr(stdout);
        printf("\nCactOS 0.9.14 / USB / diagnostics + UI recovery\ncactus> ");
        char buf[64];size_t n=0;int lastcr=0;
        for(;;){
            unsigned char c;
            if(read(fd,&c,1)!=1)break;
            if(c=='\n'&&lastcr){lastcr=0;continue;}
            lastcr=c=='\r';
            if(c=='\r'||c=='\n'){
                buf[n]=0;putchar('\n');if(!strcmp(buf,"web06")||!strcmp(buf,"apk06"))link_input(fd,buf[0]=='w'?1:2);
                else if(!strcmp(buf,"fog08")){Fog a;puts("FOG READY");fflush(stdout);puts(transfer(fd,(unsigned char*)&a,sizeof a)&&fogstore(&a)?"FOG OK":"FOG ERROR");fflush(stdout);}
                else usb_command(buf);
                n=0;printf("cactus> ");
            }else if(c==3){n=0;printf("^C\ncactus> ");}
            else if((c==127||c==8)&&n){n--;printf("\b \b");}
            else if(c>=32&&c<127&&n<sizeof(buf)-1){buf[n++]=(char)c;}
        }
        if(fd>2)close(fd);
        close(1);close(2);sleep(1);
    }
}
#undef BASE
