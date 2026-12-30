/* Small isolated ARM64/Bionic EGL probe. Never draws to the live fbdev. */
typedef void *P;
typedef unsigned U;
extern int dprintf(int,const char*,...);
extern P dlopen(const char*,int),dlsym(P,const char*);
extern char *dlerror(void);
extern void __libc_init(P,P,int (*)(int,char**,char**),P) __attribute__((noreturn));
#define INFO(...) dprintf(1,__VA_ARGS__)
#define FN(lib,ret,name,args) ret (*name)args=dlsym(lib,#name);if(!name){INFO("Missing %s\n",#name);return 3;}
#define EGL(ret,name,args) FN(egl,ret,name,args)
#define GL(ret,name,args) FN(gl,ret,name,args)
#define CHECK(x) if(!(x)){INFO("%s failed, EGL error 0x%x\n",#x,eglGetError());return 4;}
static int test(int argc,char **argv,char **env){
    (void)argc;(void)argv;(void)env;
    INFO("Bionic ARM64 OK\n");
    P egl=dlopen("/vendor/lib64/egl/libEGL_mtk.so",2);
    if(!egl){INFO("EGL loader: %s\n",dlerror());return 2;}
    EGL(int,eglGetError,(void))
    EGL(P,eglGetDisplay,(P))
    EGL(U,eglInitialize,(P,int*,int*))
    EGL(U,eglChooseConfig,(P,const int*,P*,int,int*))
    EGL(P,eglCreatePbufferSurface,(P,P,const int*))
    EGL(P,eglCreateContext,(P,P,P,const int*))
    EGL(U,eglMakeCurrent,(P,P,P,P))
    EGL(U,eglDestroyContext,(P,P))
    EGL(U,eglDestroySurface,(P,P))
    EGL(U,eglTerminate,(P))
    P gl=dlopen("/vendor/lib64/egl/libGLESv2_mtk.so",2);
    if(!gl){INFO("GLES loader: %s\n",dlerror());return 2;}
    GL(const char*,glGetString,(U))
    GL(void,glClearColor,(float,float,float,float))
    GL(void,glClear,(U))
    GL(void,glReadPixels,(int,int,int,int,U,U,P))
    GL(U,glGetError,(void))
    int a=0,b=0,n=0;
    P disp=eglGetDisplay(0);CHECK(disp)
    CHECK(eglInitialize(disp,&a,&b))
    INFO("EGL %d.%d\n",a,b);
    int cfg[]={0x3033,1,0x3040,4,0x3024,8,0x3023,8,0x3022,8,0x3038};
    int shape[]={0x3057,16,0x3056,16,0x3038},ver[]={0x3098,2,0x3038};
    P config=0;CHECK(eglChooseConfig(disp,cfg,&config,1,&n)&&n==1)
    P buf=eglCreatePbufferSurface(disp,config,shape);CHECK(buf)
    P ctx=eglCreateContext(disp,config,0,ver);CHECK(ctx)
    CHECK(eglMakeCurrent(disp,buf,buf,ctx))
    INFO("Renderer: %s\n",glGetString(0x1f01));
    unsigned char px[4]={0};
    glClearColor(0,1,0,1);glClear(0x4000);
    glReadPixels(8,8,1,1,0x1908,0x1401,px);
    U err=glGetError();
    int ok=!err&&px[0]<3&&px[1]>252&&px[2]<3;
    INFO("GLES readback %u %u %u, error %u: %s\n",px[0],px[1],px[2],err,ok?"PASS":"FAIL");
    eglMakeCurrent(disp,0,0,0);eglDestroyContext(disp,ctx);eglDestroySurface(disp,buf);eglTerminate(disp);
    return ok?0:5;
}
#ifndef CACT_MOCK
__attribute__((used,noreturn)) void start_c(P stack){
    static P ctors[8]={0};
    __libc_init(stack,0,test,ctors);
}
__asm__(".text\n.global _start\n_start:\nmov x0,sp\nb start_c\n");
#endif
