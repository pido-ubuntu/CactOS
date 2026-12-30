#include "render_protocol.h"
static Batch *shared;
static pid_t render_pid;
static int control=-1,recording,renderer,auto_tried;
static unsigned gpu_frames;
static long startup;
/* Framebuffer geometry discovered by the UI process (video.h redraw). */
static int fb_gpu_fd=-1;
static unsigned fb_gpu_off,fb_gpu_stride,fb_gpu_w,fb_gpu_h,fb_gpu_len,fb_gpu_alpha,fb_gpu_swz;
static int fb_gpu_ok;
static int gpu_direct_frame;
static void fb_fill_shared(void){
    if(!shared)return;
    shared->fb_want=(fb_gpu_ok&&fb_gpu_len)?1u:0u;
    shared->fb_pbw=fb_gpu_stride/4;
    shared->fb_h=fb_gpu_h;
    shared->fb_stride=fb_gpu_stride;
    shared->fb_off=fb_gpu_off;
    shared->fb_len=fb_gpu_len;
    shared->fb_alpha=fb_gpu_alpha;
    shared->fb_swz=fb_gpu_swz;
}
static void gpu_status(const char *state){
    if(standalone){
        FILE *f=fopen("/run/renderer","w");
        if(f){fprintf(f,"%s frames=%u\n",state,gpu_frames);fclose(f);}
    }
}
static void gpu_close(int error){
    if(control>=0)close(control);
    if(shared)munmap(shared,sizeof *shared);
    if(render_pid>0){
        if(!waitpid(render_pid,NULL,WNOHANG))kill(render_pid,SIGKILL);
        waitpid(render_pid,NULL,WNOHANG);
    }
    control=-1;shared=NULL;render_pid=0;recording=0;renderer=error?-1:0;gpu_direct_frame=0;
    gpu_status(error?"CPU fallback":"CPU");
}
static int gpu_open(void){
    if(control>=0)return 1;
    int fd=open(standalone?"/run/render.buf":"render.buf",O_CREAT|O_RDWR|O_TRUNC|O_NOFOLLOW,0600);
    if(fd<0)return 0;
    unlink(standalone?"/run/render.buf":"render.buf");
    if(ftruncate(fd,sizeof(Batch))){close(fd);return 0;}
    shared=mmap(NULL,sizeof *shared,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    if(shared==MAP_FAILED){shared=NULL;close(fd);return 0;}
    shared->fb_ready=0;
    fb_fill_shared();
    int s[2];if(socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,s)){close(fd);gpu_close(1);return 0;}
    control=s[0];
    signal(SIGCHLD,SIG_DFL);
    render_pid=fork();
    if(!render_pid){
        close(control);
        /* Copy every source descriptor to a fresh high number first: video.fd
           (/dev/fb0) is usually fd 3, so dup2(fd,3) would overwrite the
           framebuffer descriptor and the renderer would map render.buf
           instead of the screen. */
        int s0=fcntl(s[1],F_DUPFD_CLOEXEC,10);
        int m0=fcntl(fd,F_DUPFD_CLOEXEC,10);
        int f0=fb_gpu_fd>=0?fcntl(fb_gpu_fd,F_DUPFD_CLOEXEC,10):-1;
        if(s0<0||m0<0||(fb_gpu_fd>=0&&f0<0))_exit(1);
        if(dup2(s0,0)<0||dup2(m0,3)<0)_exit(1);
        if(f0>=0){if(dup2(f0,4)<0)_exit(1);}else close(4);
        for(int i=5;i<1024;i++)close(i);
#ifdef __aarch64__
        int log=open("/run/render.log",O_CREAT|O_TRUNC|O_WRONLY|O_NOFOLLOW,0600);
        if(log<0||dup2(log,1)<0||dup2(log,2)<0)_exit(125);
        close(log);setvbuf(stdout,NULL,_IONBF,0);
        if(vendor_mount())_exit(3);
        runtime_devices();drm_probe(0);
        const char*devs[]={"ion","pvr_sync","ged","pvrsrvkm","mtk_disp"};
        for(int i=0;i<5;i++){
            char nodepath[96];snprintf(nodepath,sizeof nodepath,"/dev/%s",devs[i]);
            if(!mtk_node(devs[i]))allow_dev(nodepath);
        }
        for(int i=0;i<4;i++){
            char path[80];snprintf(path,sizeof path,"/dev/dri/renderD%d",128+i);allow_dev(path);
            snprintf(path,sizeof path,"/dev/dri/card%d",i);allow_dev(path);
        }
        struct rlimit rl={524288,524288};setrlimit(RLIMIT_FSIZE,&rl);signal(SIGXFSZ,SIG_IGN);
        if(setgroups(0,NULL)||setgid(1000)||setuid(1000)||prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0))_exit(126);
        char *args[]={"/system/bin/renderer",NULL};
        char *env[]={"LD_LIBRARY_PATH=/system/gpu64:/system/lib64:/vendor/lib64:/vendor/lib64/egl:/system/fallback","LD_PRELOAD=/system/lib64/libprops_cact.so","ANDROID_ROOT=/system","PATH=/system/bin",NULL};
        execve(args[0],args,env);perror("renderer");
#elif defined(TEST_RENDER)
        execl("./glhost","glhost",(char*)0);
#endif
        _exit(127);
    }
    close(s[1]);close(fd);
    if(render_pid<0){gpu_close(1);return 0;}
    struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);startup=ts.tv_sec;
    renderer=1;gpu_status("Starting");return 1;
}
static void gpu_tick(long now){
    if(control<0)return;
    struct pollfd f={control,POLLIN,0};int r=poll(&f,1,0);
    if(r>0){
        char ch;
        if(renderer!=1||recv(control,&ch,1,MSG_DONTWAIT)!=1||ch!='R'){gpu_close(1);return;}
        renderer=2;gpu_status("GLES2 ready");
    }else if(renderer==1&&now-startup>30)gpu_close(1);
}
static void emit(int x,int y,int w,int h,int r,int face,int n,unsigned color){
    if(!w||!h)return;
    if(shared->count>=QUADS){recording=-1;return;}
    shared->q[shared->count++]=(Quad){x,y,w,h,r,face,n,color};
}
static int gpu_submit(void){
    char ch;
    struct pollfd f={control,POLLIN,0};
    fb_fill_shared();
    if(recording!=1||send(control,"D",1,MSG_NOSIGNAL)!=1||poll(&f,1,gpu_frames?240:950)<=0||
       recv(control,&ch,1,MSG_DONTWAIT)!=1||ch!='F')return 0;
    if(!(shared->fb_want&&shared->fb_ready))return 0;
    gpu_direct_frame=1;
    gpu_frames++;
    if(!(gpu_frames%300))gpu_status("GLES2");
    return 1;
}
