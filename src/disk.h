#include <sys/statvfs.h>
#include <sys/file.h>
static int disk_node(const char *label,const char *nodepath,int writable){
    if(!standalone)return -1;
    DIR *d=opendir("/sys/class/block");if(!d){puts("No block sysfs");return -1;}
    struct dirent *e;dev_t dev=0;int found=0,p=0;
    while((e=readdir(d))){
        int n;char c,buf[256],path[128];
        if(sscanf(e->d_name,"mmcblk0p%d%c",&n,&c)!=1||n<1||n>255)continue;
        snprintf(path,sizeof path,"/sys/class/block/mmcblk0p%d/uevent",n);
        FILE *f=fopen(path,"r");if(!f)continue;
        int match=0;
        while(fgets(buf,sizeof buf,f)){
            buf[strcspn(buf,"\r\n")]=0;
            if(!strncmp(buf,"PARTNAME=",9)&&!strcmp(buf+9,label))match=1;
        }
        fclose(f);if(!match)continue;
        found++;p=n;unsigned a,b;
        snprintf(path,sizeof path,"/sys/class/block/mmcblk0p%d/dev",n);
        if(line(path,buf,sizeof buf)&&sscanf(buf,"%u:%u%c",&a,&b,&c)==2&&a&&a<4096&&b<1048576)dev=makedev(a,b);
    }
    closedir(d);
    if(found!=1||!dev){printf("%s GPT matches %d, check sysfs/dev\n",label,found);return -1;}
    printf("%s p%d %u:%u\n",label,p,(unsigned)major(dev),(unsigned)minor(dev));
    struct stat st;
    if((mknod(nodepath,S_IFBLK|(writable?0600:0400),dev)&&errno!=EEXIST)||lstat(nodepath,&st)||!S_ISBLK(st.st_mode)||st.st_rdev!=dev){
        printf("Block node error %s\n",nodepath);return -1;
    }
    return 0;
}
static void sdcard_info(void){
    DIR *d=opendir("/sys/class/block");
    if(!d){puts("No block sysfs");return;}
    struct dirent *e;int n=0;
    while((e=readdir(d))){
        const char *nm=e->d_name;
        if(strncmp(nm,"mmcblk",6)||nm[6]=='0')continue;
        char p[256],b[64];
        snprintf(p,sizeof p,"/sys/class/block/%s/size",nm);
        long long sec=line(p,b,sizeof b)?strtoll(b,NULL,10):-1;
        if(sec<0){printf("%-14s ?\n",nm);continue;}
        printf("%-14s %lld MiB\n",nm,sec/2048);
        n++;
    }
    closedir(d);
    if(!n)puts("No microSD block device");
    else showfile("Extract","/sys/class/block/mmcblk1/removable");
}
static void storage_cmd(const char *cmd){
    if(!standalone){puts("Storage requires device");return;}
    const char *path="/dev/cact-data";
    int lock=open("/run/storage.lock",O_CREAT|O_RDWR|O_NOFOLLOW,0600);
    if(lock<0||flock(lock,LOCK_EX|LOCK_NB)){if(lock>=0)close(lock);puts("Storage busy");return;}
    int active=!access("/run/store-on",F_OK);
    if(!strcmp(cmd,"storeoff")){
        if(active&&umount("/store"))printf("Unmount %s\n",strerror(errno));
        else{unlink("/run/store-on");puts("Storage off");}
        goto done;
    }
    if(!active){
        if(disk_node("userdata",path,1))goto done;
        unsigned char sb[1024];int fd=open(path,O_RDONLY|O_NOFOLLOW);
        if(fd<0)goto err;
        unsigned long long bytes=0;
        if(ioctl(fd,0x80081272,&bytes)==0&&bytes)
            printf("userdata %llu MiB\n",bytes/1048576ULL);
        int ok=pread(fd,sb,sizeof sb,1024)==1024&&sb[56]==0x53&&sb[57]==0xef;
        close(fd);
        if(!ok){puts("No plain ext4. Left untouched.");goto done;}
        if(strcmp(cmd,"storeon")){puts("ext4 offline. Use storeon first.");goto done;}
        if((sb[96]&4)||!(sb[58]&1)||(sb[98]&1)){puts("Needs recovery or encryption. Skipped.");goto done;}
        mkdir("/store",0700);
        unsigned flags=MS_NOSUID|MS_NODEV|MS_NOEXEC;
        if(mount(path,"/store","ext4",flags|MS_RDONLY,"noload"))goto err;
        DIR *d=opendir("/store");int clean=d!=NULL;
        if(d){struct dirent *e;while((e=readdir(d))){
            const char *n=e->d_name;
            if(strcmp(n,".")&&strcmp(n,"..")&&strcmp(n,"lost+found")&&strcmp(n,"cactos"))clean=0;
        }closedir(d);}
        if(umount("/store"))goto err;
        if(!clean){puts("Existing data. Skipped. No format.");goto done;}
        if(mount(path,"/store","ext4",flags,NULL))goto err;
        if(mkdir("/store/cactos",0700)&&errno!=EEXIST){umount("/store");goto err;}
        fd=open("/run/store-on",O_CREAT|O_EXCL|O_WRONLY,0600);
        if(fd<0){umount("/store");goto err;}close(fd);
    }
    int dir=open("/store/cactos",O_DIRECTORY|O_NOFOLLOW|O_RDONLY);
    if(dir<0)goto err;
    if(!strncmp(cmd,"save ",5)){
        int fd=openat(dir,"memo.tmp",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
        if(fd<0){close(dir);goto err;}
        int ok=dprintf(fd,"%s\n",cmd+5)>0&&!fsync(fd);close(fd);
        if(ok&&!renameat(dir,"memo.tmp",dir,"memo")&&!fsync(dir))puts("Memo saved");
        else{unlinkat(dir,"memo.tmp",0);puts("Save failed");}
    }else if(!strcmp(cmd,"load")){
        char b[130];int fd=openat(dir,"memo",O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
        ssize_t n=fd<0?-1:read(fd,b,sizeof b-1);if(fd>=0)close(fd);
        if(n>0){b[n]=0;puts(b);}else puts("No memo");
    }else{
        struct statvfs v;
        if(!fstatvfs(dir,&v)){
            unsigned long long tot=(unsigned long long)v.f_blocks*v.f_frsize/1048576;
            unsigned long long free=(unsigned long long)v.f_bavail*v.f_frsize/1048576;
            printf("Total %llu MiB / free %llu MiB / used %llu MiB\n",tot,free,tot>=free?tot-free:0);
            printf("save TEXT / load\n");
        }
    }
    close(dir);goto done;
err:printf("Storage error %s\n",strerror(errno));
done:close(lock);
}
