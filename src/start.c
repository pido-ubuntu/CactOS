/* PID 1 stage one. No writes to flash. Only mount our own ext4 volume. */
#define _GNU_SOURCE
#include <unistd.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <dirent.h>
#include <string.h>
#include <stdio.h>
#include <fcntl.h>
#include <errno.h>
#include <stdlib.h>
#include <stdint.h>
static void status(const char *msg){
    FILE *f=fopen("/run/system","w");
    if(f){fprintf(f,"%s\n",msg);fclose(f);}
}
static int same(void){
    int a=open("/rescue",O_RDONLY|O_CLOEXEC);
    int b=open("/system/bin/cactos",O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    char x[8192],y[8192];int eq=0;
    while(a>=0&&b>=0){
        ssize_t n=read(a,x,sizeof x);
        if(n<0||read(b,y,sizeof y)!=n||memcmp(x,y,n))break;
        if(!n){eq=1;break;}
    }
    if(a>=0)close(a);
    if(b>=0)close(b);
    return eq;
}
static int partition(char *name){
    DIR *d=opendir("/sys/class/block");if(!d)return -1;
    struct dirent *e;int found=0;unsigned major=0,minor=0;
    while((e=readdir(d))){
        int n;char rem;
        if(sscanf(e->d_name,"mmcblk0p%d%c",&n,&rem)!=1||n<1||n>255)continue;
        char path[350],s[256];unsigned a=0,b=0;int sys=0;
        snprintf(path,sizeof path,"/sys/class/block/%s/uevent",e->d_name);
        FILE *f=fopen(path,"r");if(!f)continue;
        while(fgets(s,sizeof s,f)){
            if(!strcmp(s,"PARTNAME=system\n"))sys=1;
        }
        fclose(f);
        if(!sys)continue;
        snprintf(path,sizeof path,"/sys/class/block/%s/dev",e->d_name);
        f=fopen(path,"r");if(!f)continue;
        int parsed=fscanf(f,"%u:%u",&a,&b);
        fclose(f);
        if(parsed==2&&a>0&&a<4096&&b<1048576){found++;major=a;minor=b;snprintf(name,32,"mmcblk0p%d",n);}
    }
    closedir(d);
    return found==1?mknod("/dev/cact-system",S_IFBLK|0400,makedev(major,minor)):-1;
}
static int ours(int fd){
    unsigned char b[1024];
    const unsigned char id[16]={0x63,0x61,0x63,0x74,0x75,0x73,0x46,0x06,0x88,0x77,0x00,0x10,0x06,0x00,0x00,0x01};
    return pread(fd,b,sizeof b,1024)==1024&&b[56]==0x53&&b[57]==0xef&&
      !memcmp(b+104,id,16)&&!memcmp(b+120,"CACTOS06",9);
}
int main(void){
    if(getpid()!=1)return 1;
    mount("proc","/proc","proc",MS_NOSUID|MS_NOEXEC,NULL);
    mount("sysfs","/sys","sysfs",MS_NOSUID|MS_NOEXEC,NULL);
    char name[32]="",msg[128];
    int ok=0;
    for(int i=0;i<60;i++){
        if(partition(name)==0){ok=1;break;}
        usleep(100000);
    }
    if(!ok)status("RESCUE no physical system found");
    else{
        int fd=open("/dev/cact-system",O_RDONLY|O_CLOEXEC);
        int owned=fd<0?0:ours(fd);
        if(fd>=0)close(fd);
        snprintf(msg,sizeof msg,"RESCUE %s %s",name,fd<0?"read error":"other volume");
        status(msg);
        if(owned){
            if(mount("/dev/cact-system","/system","ext4",MS_RDONLY|MS_NOSUID|MS_NODEV,"noload")==0){
                if(same()){
                    snprintf(msg,sizeof msg,"SYSTEM %s /system/bin/cactos ro",name);status(msg);
                    execl("/system/bin/cactos","/system/bin/cactos",(char*)0);
                    status("RESCUE exec failed");
                }else status("RESCUE binary differs");
                umount("/system");
            }else{
                snprintf(msg,sizeof msg,"RESCUE ext4 mount errno=%d",errno);status(msg);
            }
        }
    }
    execl("/rescue","/rescue",(char*)0);
    for(;;)sleep(60);
}
