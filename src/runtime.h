/* A fixed pair of unprivileged services. No user-supplied shell, paths or argv. */
#include <grp.h>
#include <sys/prctl.h>
#include <sys/resource.h>
static pid_t launcher_pid,egl_pid;
static void check_child(pid_t *pid,const char*name){
    if(*pid<=0)return;
    int st=0;pid_t r=waitpid(*pid,&st,WNOHANG);
    if(!r){printf("%s running pid %d\n",name,*pid);return;}
    if(r<0&&errno==EINTR)return;
    if(r<0)printf("%s stopped\n",name);
    else if(WIFSIGNALED(st))printf("%s signal %d\n",name,WTERMSIG(st));
    else printf("%s exit %d\n",name,WEXITSTATUS(st));
    *pid=0;
}
static void driver_log(void){
    check_child(&launcher_pid,"WMT");check_child(&egl_pid,"EGL");
    const char *names[]={"/run/wmt.log","/run/egl.log","/run/wifi.log","/run/render.log"};
    for(int i=0;i<4;i++){
        FILE *f=fopen(names[i],"r");if(!f)continue;
        printf("=== %s ===\n",names[i]);
        if(fseek(f,0,SEEK_END)==0&&ftell(f)>4096)fseek(f,-4096,SEEK_END);
        else rewind(f);
        for(int j=0;j<4096;j++){
            int c=fgetc(f);if(c==EOF)break;
            putchar(c=='\n'||(c>=32&&c<127)?c:' ');
        }
        puts("");fclose(f);
    }
}
static int allow_dev(const char *p){
    struct stat s;
    if(lstat(p,&s)||!S_ISCHR(s.st_mode))return -1;
    return chown(p,0,1000)||chmod(p,0660)?-1:0;
}
static void runtime_devices(void){
    const char*names[]={"/dev/null","/dev/zero","/dev/random","/dev/urandom"};
    const unsigned no[]={3,5,8,9};
    for(int i=0;i<4;i++){
        dev_t v=makedev(1,no[i]);struct stat st;
        if(!mknod(names[i],S_IFCHR|0666,v)||errno==EEXIST){
            if(!lstat(names[i],&st)&&S_ISCHR(st.st_mode)&&st.st_rdev==v)chmod(names[i],0666);
        }
    }
}
static void spawn_runtime(int mode){
    int gfx=mode>=2;
    pid_t*pid=gfx?&egl_pid:&launcher_pid;
    check_child(pid,gfx?"EGL":"WMT");if(*pid)return;
    char source[128];
    if(!line("/run/system",source,sizeof source)||strncmp(source,"SYSTEM ",7)||
       access("/system/bin/linker64",X_OK)){
        puts("System runtime unavailable. Check system.");return;
    }
    const char *bin=mode==1?"/system/bin/wmt_launcher":mode==2?"/system/bin/egltest":"/system/bin/glbench";
    if(access(bin,X_OK)){puts("Missing runtime executable");return;}
    runtime_devices();
    if(mode==1){
        if(!detected_chip){puts("No WMT chip ID");return;}
        if(access("/sys/module/wmt_drv",F_OK)||mtk_node("stpwmt")||allow_dev("/dev/stpwmt")){
            puts("WMT not ready. Run wifiload first.");return;
        }
    }
    if(gfx){
        if(vendor_mount())return;
        drm_probe(0);
        const char*devs[]={"ion","pvr_sync","ged"};
        for(int i=0;i<3;i++){
            char nodepath[96];snprintf(nodepath,sizeof nodepath,"/dev/%s",devs[i]);
            if(!mtk_node(devs[i]))allow_dev(nodepath);
        }
        for(int i=0;i<4;i++){
            char path[80];snprintf(path,sizeof path,"/dev/dri/renderD%d",128+i);allow_dev(path);
            snprintf(path,sizeof path,"/dev/dri/card%d",i);allow_dev(path);
        }
    }
    int log=open(gfx?"/run/egl.log":"/run/wmt.log",O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW,0600);
    if(log<0){perror("log");return;}
    signal(SIGCHLD,SIG_DFL);
    pid_t child=fork();
    if(!child){
        int nullfd=open("/dev/null",O_RDONLY);
        if(nullfd<0||dup2(nullfd,0)<0||dup2(log,1)<0||dup2(log,2)<0)_exit(125);
        struct rlimit rl={262144,262144};setrlimit(RLIMIT_FSIZE,&rl);signal(SIGXFSZ,SIG_IGN);
        long maxfd=1024;
        for(long i=3;i<maxfd;i++)close((int)i);
        if(setgroups(0,NULL)||setgid(1000)||setuid(1000)||prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0)){
            perror("credentials");_exit(126);
        }
        char chip[32];snprintf(chip,sizeof chip,"CACT_CHIP=0x%04x",detected_chip);
        char *env[]={gfx?"LD_LIBRARY_PATH=/system/gpu64:/system/lib64:/vendor/lib64:/vendor/lib64/egl:/system/fallback":"LD_LIBRARY_PATH=/system/lib64","ANDROID_ROOT=/system","PATH=/system/bin","LD_PRELOAD=/system/lib64/libprops_cact.so",mode==1?chip:NULL,NULL};
        char *list[]={"/system/bin/linker64","--list",(char*)bin,NULL};
        char *start[]={(char*)bin,"-p","/vendor/firmware/","-o","1",NULL};
        char *draw[]={(char*)bin,NULL};
        execve(mode?bin:list[0],mode?(gfx?draw:start):list,env);
        perror("exec");_exit(127);
    }
    close(log);
    if(child<0){perror("fork");return;}
    *pid=child;usleep(450000);if(mode!=1)driver_log();
}
static int radio_power(int on,int attempts){
    if(mtk_node("wmtWifi"))return 0;
    for(int i=0;i<attempts;i++){
        int fd=open("/dev/wmtWifi",O_WRONLY|O_NOFOLLOW|O_CLOEXEC);
        if(fd<0){perror("wmtWifi open");return 0;}
        printf("WMT power=%d try=%d\n",on,i+1);
        ssize_t n=write(fd,on?"1":"0",1);
        if(n!=1)perror("wmtWifi write");
        close(fd);
        if(n==1||(!access("/sys/class/net/wlan0",F_OK)&&on))return 1;
        if(i+1<attempts)usleep(400000);
    }
    return 0;
}
static void android_test(void){
    if(!standalone||access("/system/bin/androidtest",X_OK)){puts("No 0.9.18 Android test runtime");return;}
    signal(SIGCHLD,SIG_DFL);
    pid_t pid=fork();
    if(pid==0){
        if(setgroups(0,NULL)||setgid(1000)||setuid(1000)||prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0))_exit(126);
        for(int i=3;i<1024;i++)close(i);
        char *args[]={"/system/bin/androidtest",NULL};
        char *env[]={"LD_LIBRARY_PATH=/system/lib64","ANDROID_ROOT=/system",NULL};
        execve(args[0],args,env);_exit(127);
    }
    if(pid<0){perror("fork");return;}
    int status=0;
    for(int i=0;i<50;i++){
        if(waitpid(pid,&status,WNOHANG)==pid){printf("Android native test status %d\n",WIFEXITED(status)?WEXITSTATUS(status):-1);return;}
        usleep(100000);
    }
    kill(pid,SIGKILL);puts("Android test timeout");
}
