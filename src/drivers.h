/* Explicit read-only vendor mount. */
#include <sys/socket.h>
#include <linux/if.h>
#include <linux/genetlink.h>
#include <linux/nl80211.h>
static int vendor_mount(void){
    if(!standalone)return -1;
    if(!access("/run/vendor-ro",F_OK))return 0;
    const char *path="/dev/cact-vendor";
    if(disk_node("vendor",path,0))return -1;
    mkdir("/vendor",0755);
    if(mount(path,"/vendor","ext4",MS_RDONLY|MS_NOSUID|MS_NODEV,"noload")){
        printf("vendor ext4 ro %s\n",strerror(errno));return -1;
    }
    mkdir("/lib",0755);chmod("/lib",0755);
    if(!access("/vendor/firmware",X_OK))symlink("/vendor/firmware","/lib/firmware");
    int mark=open("/run/vendor-ro",O_WRONLY|O_CREAT|O_NOFOLLOW,0600);if(mark>=0)close(mark);
    puts("vendor mounted ro,noload,nosuid,nodev");return 0;
}
static void vendor_files(void){
    const char*paths[]={"/vendor/lib/modules","/vendor/lib64/egl","/vendor/lib/egl","/vendor/lib64","/vendor/firmware","/vendor/etc/firmware","/vendor/bin",NULL};
    for(int i=0;paths[i];i++){
        DIR*d=opendir(paths[i]);if(!d)continue;
        printf("%s\n",paths[i]);struct dirent*e;int n=0;
        while((e=readdir(d))&&n<32){
            char*s=e->d_name;if(*s=='.')continue;
            if(!i||strcasestr(s,"rgx")||strcasestr(s,"pvr")||strcasestr(s,"wifi")||strcasestr(s,"wmt")||strcasestr(s,"wlan")||strcasestr(s,"conn")||strcasestr(s,"img_")||strcasestr(s,"egl")||strcasestr(s,"gles")){
                if(strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_")==strlen(s))printf("  %.80s\n",s);
                n++;
            }
        }
        closedir(d);
    }
}
struct cact_drm_version{int major,minor,patch;size_t name_len;char*name;size_t date_len;char*date;size_t desc_len;char*desc;};
static void drm_probe(int query){
    if(!standalone)return;
    mkdir("/dev/dri",0755);
    for(int i=0;i<8;i++){
        char sys[128],path[72],buf[48];unsigned a,b;
        const char *part=i<4?"renderD":"card";int num=i<4?128+i:i-4;
        snprintf(sys,sizeof sys,"/sys/class/drm/%s%d/dev",part,num);
        if(!line(sys,buf,sizeof buf)||sscanf(buf,"%u:%u",&a,&b)!=2||a!=226||b!=(unsigned)num)continue;
        snprintf(path,sizeof path,"/dev/dri/%s%d",part,num);
        if(mknod(path,S_IFCHR|0600,makedev(a,b))&&errno!=EEXIST)continue;
        if(!query)continue;
        struct stat st;
        if(lstat(path,&st)||!S_ISCHR(st.st_mode)||st.st_rdev!=makedev(a,b))continue;
        int fd=open(path,O_RDWR|O_CLOEXEC|O_NOFOLLOW);
        if(fd<0){perror(path);continue;}
        char name[64]={0},desc[96]={0};
        struct cact_drm_version v={.name_len=63,.name=name,.desc_len=95,.desc=desc};
        if(!ioctl(fd,_IOWR('d',0,struct cact_drm_version),&v))
            printf("%s DRM %s %d.%d.%d %s\n",path,name,v.major,v.minor,v.patch,desc);
        else perror("DRM_VERSION");
        close(fd);
    }
}
static void wifi_info(void){
    const char*paths[]={"/sys/class/ieee80211","/sys/class/net","/sys/module"};
    for(int i=0;i<3;i++){
        DIR*d=opendir(paths[i]);if(!d)continue;struct dirent*e;
        while((e=readdir(d))){
            char*s=e->d_name;if(*s=='.')continue;
            if(i==2&&!strcasestr(s,"wlan")&&!strcasestr(s,"wifi")&&!strcasestr(s,"wmt")&&!strcasestr(s,"conn")&&!strcasestr(s,"80211"))continue;
            printf("%s/%s\n",paths[i],s);
        }
        closedir(d);
    }
    showfile("wlan0","/sys/class/net/wlan0/operstate");
}
#include "radio.h"
