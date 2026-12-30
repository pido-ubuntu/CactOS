/* Only the extracted cactus build. No force flags, no autoload. */
#include <sys/syscall.h>
#include <sys/file.h>
extern int check_digest(const unsigned char*,size_t,const char*);
static const struct {const char*path;size_t len;const char*hex;} hwfiles[]={
#include "redmi_files.h"
};
static int checked_file(unsigned i){
    const char*path=hwfiles[i].path;
    int fd=open(path,O_NOFOLLOW|O_CLOEXEC|O_RDONLY);
    if(fd<0){printf("Missing %s (%s)\n",path,strerror(errno));return -1;}
    struct stat s;
    if(!fstat(fd,&s)&&S_ISREG(s.st_mode)&&s.st_size==(off_t)hwfiles[i].len){
        void *p=mmap(NULL,hwfiles[i].len,PROT_READ,MAP_PRIVATE,fd,0);
        if(p!=MAP_FAILED){
            int ok=check_digest(p,hwfiles[i].len,hwfiles[i].hex);
            munmap(p,hwfiles[i].len);
            if(ok)return fd;
        }
    }
    printf("Unexpected size or SHA256: %s\n",path);close(fd);return -1;
}
static void check_drivers(void){
    if(vendor_mount())return;
    for(unsigned i=0;i<sizeof hwfiles/sizeof hwfiles[0];i++){
        int fd=checked_file(i);
        if(fd>=0){close(fd);printf("OK %s\n",hwfiles[i].path);}
    }
    const char *libs[]={"libIMGegl.so","libsrv_um.so","libgpu_aux.so","libgpud.so","vendor.mediatek.hardware.gpu@1.0.so","libion_mtk.so",NULL};
    for(int i=0;libs[i];i++){
        char p[128];snprintf(p,sizeof p,"/vendor/lib64/%s",libs[i]);
        printf("%s %s\n",access(p,R_OK)?"not in vendor/lib64":"found",libs[i]);
    }
    drm_probe(1);wifi_info();
}
static int mtk_node(const char*name){
    char p[128],nodepath[64];snprintf(nodepath,sizeof nodepath,"/dev/%s",name);
    for(int retry=0;retry<(!strncmp(name,"wmt",3)||!strcmp(name,"stpwmt")?30:1);retry++){
        DIR*d=opendir("/sys/dev/char");if(!d)return -1;
        struct dirent*e;
        while((e=readdir(d))){
            unsigned a,b;char extra;
            if(sscanf(e->d_name,"%u:%u%c",&a,&b,&extra)!=2||!a||a>4095||b>1048575)continue;
            snprintf(p,sizeof p,"/sys/dev/char/%u:%u/uevent",a,b);
            FILE*f=fopen(p,"r");if(!f)continue;
            char l[256];int match=0;
            while(fgets(l,sizeof l,f)){
                l[strcspn(l,"\r\n")]=0;
                if(!strncmp(l,"DEVNAME=",8)&&!strcmp(l+8,name))match=1;
            }
            fclose(f);if(!match)continue;
            closedir(d);struct stat st;
            if(mknod(nodepath,S_IFCHR|0600,makedev(a,b))&&errno!=EEXIST)return -1;
            return !lstat(nodepath,&st)&&S_ISCHR(st.st_mode)&&st.st_rdev==makedev(a,b)?0:-1;
        }
        closedir(d);usleep(100000);
    }
    printf("No sysfs node %s\n",name);return -1;
}
static int insert_mtk(int fd,int n){
    printf("Loading %s\n",hwfiles[n].path);fflush(stdout);
    if(syscall(SYS_finit_module,fd,"",0)){
        printf("Module error %s (%d)\n",strerror(errno),errno);return -1;
    }
    return 0;
}
static int detected_chip;
static int wmt_soc(void){
    if(mtk_node("wmtdetect"))return -1;
    int fd=open("/dev/wmtdetect",O_RDWR|O_CLOEXEC|O_NOFOLLOW);
    if(fd<0){perror("wmtdetect");return -1;}
    /* Integrated SoC branch only, from this device's wmt_loader. */
    int id=ioctl(fd,_IOR('w',3,int),0UL);
    printf("WMT SoC 0x%x\n",id);
    int ok=0;
    if(id==0x6765||id==0x6761){
        if(ioctl(fd,_IOW('w',1,int),(unsigned long)id)<0)puts("WMT set id failed");
        else if(ioctl(fd,_IOR('w',5,int),(unsigned long)id))puts("WMT detect cleanup failed");
        else if(ioctl(fd,_IOR('w',4,int),(unsigned long)id))puts("WMT init failed");
        else ok=1;
    }else puts("Unrecognised SoC, stopped before init");
    if(ok)detected_chip=id;
    close(fd);return ok?mtk_node("stpwmt"):-1;
}
static void wifi_load(void){
    if(!standalone||vendor_mount())return;
    struct utsname u;
    if(uname(&u)||strcmp(u.machine,"aarch64")||strcmp(u.release,"4.9.190+")){
        puts("Kernel mismatch");return;
    }
    int lock=open("/run/mtk-lock",O_RDWR|O_CREAT|O_NOFOLLOW,0600);
    if(lock<0)return;
    if(flock(lock,LOCK_EX|LOCK_NB)){puts("Busy");close(lock);return;}
    int mods[3]={-1,-1,-1};
    int loaded=!access("/sys/module/wmt_drv",F_OK);
    for(int n=0;n<8;n++){
        int fd=checked_file(n);if(fd<0)goto done;
        if(n<3)mods[n]=fd;else close(fd);
    }
    if(!loaded&&insert_mtk(mods[0],0))goto done;
    if(!detected_chip){
        if(!loaded||access("/dev/stpwmt",F_OK)){if(wmt_soc())goto done;}
        else {puts("Chip not identified in service. Restart device.");goto done;}
    }
    if(access("/sys/module/wmt_chrdev_wifi",F_OK)&&insert_mtk(mods[1],1))goto done;
    if(mtk_node("wmtWifi"))goto done;
    if(access("/sys/module/wlan_drv_gen4m",F_OK)&&insert_mtk(mods[2],2))goto done;
    puts("Modules loaded. WMT launcher not running. Radio power not requested.");
done:
    for(int i=0;i<3;i++)if(mods[i]>=0)close(mods[i]);
    close(lock);wifi_info();
}
/* Only open an existing kernel-registered misc node. No private PVR ioctls. */
static void pvr_test(void){
    if(!standalone)return;
    if(vendor_mount())return;
    unsigned good=0;
    for(unsigned i=8;i<sizeof hwfiles/sizeof hwfiles[0];i++){
        int fd=checked_file(i);
        if(fd>=0){good++;close(fd);}
    }
    printf("GPU files SHA256: %u/%zu\n",good,sizeof hwfiles/sizeof hwfiles[0]-8);
    drm_probe(1);
    if(mtk_node("pvr_sync")){puts("PVR sync unavailable");return;}
    int fd=open("/dev/pvr_sync",O_RDWR|O_CLOEXEC|O_NOFOLLOW);
    if(fd<0)printf("pvr_sync open failed: %s\n",strerror(errno));
    else{puts("pvr_sync open OK");close(fd);}
    showfile("Rendering","/run/renderer");
}
