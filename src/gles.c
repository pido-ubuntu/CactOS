/* Offscreen GLES2 renderer. Can read pixels straight into the Linux
   framebuffer mapping (fd 4) or into the shared Batch buffer. */
#include "render_protocol.h"
#include "face.h"
typedef void *P;
typedef unsigned U;
extern int dprintf(int,const char*,...);
extern P dlopen(const char*,int),dlsym(P,const char*);
extern char *dlerror(void);
extern long read(int,void*,unsigned long),write(int,const void*,unsigned long);
extern P mmap(P,unsigned long,int,int,int,long);
extern void __libc_init(P,P,int (*)(int,char**,char**),P) __attribute__((noreturn));
typedef struct { long sec,nsec; } cts;
extern int clock_gettime(int,cts*);
static unsigned long long now_us(void){
    cts t={0,0};clock_gettime(1,&t);
    return (unsigned long long)t.sec*1000000ULL+(unsigned long long)t.nsec/1000ULL;
}
#define INFO(...) dprintf(2,__VA_ARGS__)
#define FN(lib,ret,name,args) ret (*name)args=dlsym(lib,#name);if(!name){INFO("Missing %s\n",#name);return 3;}
#define EGL(ret,name,args) FN(egl,ret,name,args)
#define GL(ret,name,args) FN(gl,ret,name,args)
#define CHECK(x) if(!(x)){INFO("%s failed, EGL error 0x%x\n",#x,eglGetError());return 4;}
typedef struct {float xyuv[4],edges[4],rgb[4];} Vertex;
static Vertex verts[6*QUADS];
static unsigned char atlas[1024*1024];
static int ax[5][161],ay[5][161];
static int fonts(void){
    const int (*dims[])[6]={dims0,dims1,dims2,dims3,dims4};
    const unsigned char *pix[]={pixels0,pixels1,pixels2,pixels3,pixels4};
    int x=0,y=0,row=0;
    for(int f=0;f<5;f++)for(int n=0;n<(f==4?27:161);n++){
        const int *m=dims[f][n];
        if(x+m[3]>1024){x=0;y+=row+1;row=0;}
        if(y+m[4]>1024)return 0;
        ax[f][n]=x;ay[f][n]=y;
        for(int j=0;j<m[4];j++)for(int i=0;i<m[3];i++)atlas[(y+j)*1024+x+i]=pix[f][m[0]+j*m[3]+i];
        x+=m[3]+1;if(m[4]>row)row=m[4];
    }
    return 1;
}
static void build_vertices(Batch *b,int swz){
    for(U i=0;i<b->count;i++){
        Quad a=b->q[i];
        int font=a.face>=0&&a.face<5&&a.n>=0&&a.n<(a.face==4?27:161);
        int u=font?ax[a.face][a.n]:0,v=font?ay[a.face][a.n]:0;
        float cr=((a.color>>16)&255)/255.f,cg=((a.color>>8)&255)/255.f,cb=(a.color&255)/255.f;
        for(int j=0;j<6;j++){
            int x=(j==1||j==4||j==5)?a.w:0,y=(j==2||j==3||j==5)?a.h:0;
            verts[i*6+j]=(Vertex){{a.x+x,a.y+y,(x+u)/1024.f,(y+v)/1024.f},
              {x-a.w*.5f,y-a.h*.5f,a.w*.5f-a.r,a.h*.5f-a.r},
              {swz?cb:cr,cg,swz?cr:cb,font?-1:a.r}};
        }
    }
}
static int draw(Batch *b,unsigned char *fbmap){
#ifdef HOST_GL
    P egl=dlopen("libEGL.so.1",2),gl=dlopen("libGLESv2.so.2",2);
#else
    P egl=dlopen("/vendor/lib64/egl/libEGL_mtk.so",2);
    if(!egl){INFO("EGL loader: %s\n",dlerror());return 2;}
    P gl=dlopen("/vendor/lib64/egl/libGLESv2_mtk.so",2);
#endif
    if(!egl||!gl){INFO("GLES loader: %s\n",dlerror());return 2;}
    EGL(int,eglGetError,(void))
    EGL(P,eglGetDisplay,(P))
    EGL(U,eglInitialize,(P,int*,int*))
    EGL(U,eglChooseConfig,(P,const int*,P*,int,int*))
    EGL(U,eglGetConfigAttrib,(P,P,int,int*))
    EGL(P,eglCreatePbufferSurface,(P,P,const int*))
    EGL(P,eglCreateContext,(P,P,P,const int*))
    EGL(U,eglMakeCurrent,(P,P,P,P))
    GL(const char*,glGetString,(U))
    GL(void,glReadPixels,(int,int,int,int,U,U,P))
    GL(U,glGetError,(void))
    GL(void,glViewport,(int,int,int,int))
    GL(U,glCreateProgram,(void))
    GL(U,glCreateShader,(U))
    GL(void,glShaderSource,(U,int,const char**,const int*))
    GL(void,glCompileShader,(U))
    GL(void,glGetShaderiv,(U,U,int*))
    GL(void,glGetShaderInfoLog,(U,int,int*,char*))
    GL(void,glAttachShader,(U,U))
    GL(void,glBindAttribLocation,(U,U,const char*))
    GL(void,glLinkProgram,(U))
    GL(void,glGetProgramiv,(U,U,int*))
    GL(void,glUseProgram,(U))
    GL(void,glGenTextures,(int,U*))
    GL(void,glBindTexture,(U,U))
    GL(void,glTexParameteri,(U,U,int))
    GL(void,glTexImage2D,(U,int,int,int,int,int,U,U,const void*))
    GL(void,glEnableVertexAttribArray,(U))
    GL(void,glVertexAttribPointer,(U,int,U,unsigned char,int,const void*))
    GL(void,glDrawArrays,(U,int,int))
    GL(void,glBlendFunc,(U,U))
    GL(void,glEnable,(U))
    GL(void,glDisable,(U))
    GL(void,glColorMask,(unsigned char,unsigned char,unsigned char,unsigned char))
    GL(void,glUniform1f,(int,float))
    GL(int,glGetUniformLocation,(U,const char*))
    int a=0,c=0,n=0;
    P disp=eglGetDisplay(0);CHECK(disp)
    CHECK(eglInitialize(disp,&a,&c))
    int pw=720;
    if(b->fb_want&&fbmap&&b->fb_pbw>=720&&b->fb_pbw<=2048)pw=(int)b->fb_pbw;
    int cfg[]={0x3033,1,0x3040,4,0x3024,8,0x3023,8,0x3022,8,0x3021,8,
               0x3025,0,0x3026,0,0x3031,0,0x3032,0,0x3038};
    int shape[]={0x3057,pw,0x3056,1440,0x3038},ver[]={0x3098,2,0x3038};
    P config=0;CHECK(eglChooseConfig(disp,cfg,&config,1,&n)&&n==1)
    {
        int cr=0,cg=0,cb=0,ca=0,cs=0,cid=0;
        eglGetConfigAttrib(disp,config,0x3024,&cr);eglGetConfigAttrib(disp,config,0x3023,&cg);
        eglGetConfigAttrib(disp,config,0x3022,&cb);eglGetConfigAttrib(disp,config,0x3021,&ca);
        eglGetConfigAttrib(disp,config,0x3032,&cs);eglGetConfigAttrib(disp,config,0x3028,&cid);
        INFO("EGL config id=%d r=%d g=%d b=%d a=%d samples=%d\n",cid,cr,cg,cb,ca,cs);
    }
    P buf=eglCreatePbufferSurface(disp,config,shape);CHECK(buf)
    P ctx=eglCreateContext(disp,config,0,ver);CHECK(ctx)
    CHECK(eglMakeCurrent(disp,buf,buf,ctx))
    {
        const char *vend=glGetString(0x1f00),*rend=glGetString(0x1f01),*vers=glGetString(0x1f02);
        INFO("EGL %d.%d GL_VENDOR %s | GL_RENDERER %s | GL_VERSION %s\n",a,c,
             vend?vend:"?",rend?rend:"?",vers?vers:"?");
    }
    const char *shader[]={
        "attribute vec4 xyuv,edge,tint; varying mediump vec4 e,t; varying mediump vec2 uv;void main(){gl_Position=vec4(xyuv.xy/vec2(360.,720.)-1.,0.,1.);uv=xyuv.zw;e=edge;t=tint;}",
        "precision mediump float; varying vec4 e,t; varying vec2 uv; uniform sampler2D font;void main(){float a=1.;if(t.w<0.)a=texture2D(font,uv).a;else if(t.w>0.){vec2 d=max(abs(e.xy)-e.zw,vec2(0.));a=clamp(t.w+0.5-length(d),0.,1.);}gl_FragColor=vec4(t.xyz,a);}"};
    U prog=glCreateProgram();int status=0;
    for(int i=0;i<2;i++){
        U sh=glCreateShader(i?0x8B30:0x8B31);
        glShaderSource(sh,1,shader+i,0);glCompileShader(sh);glGetShaderiv(sh,0x8B81,&status);
        if(!status){char msg[512]={0};glGetShaderInfoLog(sh,511,0,msg);INFO("%s\n",msg);return 6;}
        glAttachShader(prog,sh);
    }
    glBindAttribLocation(prog,0,"xyuv");glBindAttribLocation(prog,1,"edge");glBindAttribLocation(prog,2,"tint");
    glLinkProgram(prog);glGetProgramiv(prog,0x8B82,&status);CHECK(status)
    /* Solid pass used only to normalise the framebuffer alpha byte. */
    const char *solid[]={
        "attribute vec4 xyuv;void main(){gl_Position=vec4(xyuv.xy,0.,1.);}",
        "precision mediump float;uniform float fill;void main(){gl_FragColor=vec4(0.,0.,0.,fill);}"};
    U sprog=glCreateProgram();int sfill=-1;
    for(int i=0;i<2;i++){
        U sh=glCreateShader(i?0x8B30:0x8B31);
        glShaderSource(sh,1,solid+i,0);glCompileShader(sh);glGetShaderiv(sh,0x8B81,&status);
        if(!status){char msg[512]={0};glGetShaderInfoLog(sh,511,0,msg);INFO("%s\n",msg);return 6;}
        glAttachShader(sprog,sh);
    }
    glBindAttribLocation(sprog,0,"xyuv");
    glLinkProgram(sprog);glGetProgramiv(sprog,0x8B82,&status);CHECK(status)
    sfill=glGetUniformLocation(sprog,"fill");
    glUseProgram(prog);glViewport(0,0,720,1440);
    U tex;glGenTextures(1,&tex);glBindTexture(0xDE1,tex);
    glTexParameteri(0xDE1,0x2800,0x2600);glTexParameteri(0xDE1,0x2801,0x2600);
    CHECK(fonts())
    glTexImage2D(0xDE1,0,0x1906,1024,1024,0,0x1906,0x1401,atlas);
    glDisable(0xBD0);glEnable(0x0BE2);glBlendFunc(0x302,0x303);
    for(U i=0;i<3;i++){glEnableVertexAttribArray(i);glVertexAttribPointer(i,4,0x1406,0,sizeof(Vertex),(char*)verts+i*16);}
    CHECK(!glGetError())
    if(!(b->fb_want&&fbmap&&
         (unsigned long long)b->fb_off+(unsigned long long)b->fb_stride*b->fb_h<=b->fb_len)){
        INFO("No usable framebuffer mapping\n");return 8;
    }
    int use_bgra=1; /* PowerVR: GL_BGRA readback is many times faster than GL_RGBA */
    unsigned px[2]={0};
    b->count=1;b->q[0]=(Quad){0,0,720,1440,0,-1,0,0x3377cc};
    build_vertices(b,0);glDrawArrays(4,0,6);
    glReadPixels(0,0,1,1,0x80E1,0x1401,px);
    if(glGetError()||(px[0]&0xffffff)!=0x3377cc){
        use_bgra=0;
        while(glGetError()){}
        build_vertices(b,1);glDrawArrays(4,0,6);
        glReadPixels(0,0,1,1,0x1908,0x1401,px);
        if(glGetError()||(px[0]&0xffffff)!=0x3377cc){INFO("GLES UI readback FAIL\n");return 5;}
    }
    INFO("GLES ready: %s readback\n",use_bgra?"BGRA":"RGBA");
    int swz=use_bgra?(b->fb_swz?1:0):(b->fb_swz?0:1);
    unsigned fmt=use_bgra?0x80E1:0x1908;
    char ch='R';
    while(write(0,&ch,1)==1&&read(0,&ch,1)==1&&ch=='D'){
        if(!b->count||b->count>QUADS)return 7;
        build_vertices(b,swz);
        glDrawArrays(4,0,6*b->count);
        /* Overwrite only the alpha byte of every visible pixel. */
        for(int j=0;j<6;j++){
            verts[j].xyuv[0]=(j==1||j==4||j==5)?1.f:-1.f;
            verts[j].xyuv[1]=(j==2||j==3||j==5)?1.f:-1.f;
            verts[j].xyuv[2]=verts[j].xyuv[3]=0;
        }
        glUseProgram(sprog);
        if(sfill>=0)glUniform1f(sfill,b->fb_alpha?1.f:0.f);
        glDisable(0x0BE2);glColorMask(0,0,0,1);
        glDrawArrays(4,0,6);
        glColorMask(1,1,1,1);glEnable(0x0BE2);glUseProgram(prog);
        glReadPixels(0,0,(int)b->fb_pbw,(int)b->fb_h,fmt,0x1401,fbmap+b->fb_off);
        CHECK(!glGetError())
        ch='F';
    }
    return 0;
}
static int test(int argc,char **argv,char **env){
    (void)argc;(void)argv;(void)env;
    Batch *b=mmap(0,sizeof(Batch),3,1,3,0);
    if(b==(void*)-1)return 10;
    unsigned char *fbmap=0;
    if(b->fb_want&&b->fb_len&&b->fb_len<=64u*1024*1024){
        P m=mmap(0,b->fb_len,3,1,4,0);
        if(m==(void*)-1)b->fb_ready=0;
        else{b->fb_ready=1;fbmap=m;}
    }else b->fb_ready=0;
    return draw(b,fbmap);
}
#ifdef HOST_GL
int main(void){return test(0,0,0);}
#else
__attribute__((used,noreturn)) void start_c(P stack){
    static P ctors[8]={0};__libc_init(stack,0,test,ctors);
}
__asm__(".text\n.global _start\n_start:\nmov x0,sp\nb start_c\n");
#endif
