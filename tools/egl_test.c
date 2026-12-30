/* Compile with cc tools/egl_test.c -o mock. Exercise the readback verdict without hardware. */
#include <assert.h>
#include <string.h>
#define dlopen test_open
#define dlsym test_symbol
#define dlerror test_error
#define CACT_MOCK
#include "../src/egltest.c"
static int fail;
P test_open(const char *s,int f){(void)s;(void)f;return fail==2?0:(P)1;}
char *test_error(void){return "simulated";}
static U pass(void){return 1;}
static U zero(void){return 0;}
static P getd(P a){(void)a;return (P)1;}
static U ini(P a,int*b,int*c){(void)a;*b=1;*c=4;return 1;}
static U choose(P a,const int*b,P*c,int d,int*e){(void)a;(void)b;(void)d;*e=1;*c=(P)2;return 1;}
static P pb(P a,P b,const int*c){(void)a;(void)b;(void)c;return (P)3;}
static P ctx(P a,P b,P c,const int*d){(void)a;(void)b;(void)c;(void)d;return (P)4;}
static U current(P a,P b,P c,P d){(void)a;(void)b;(void)c;(void)d;return 1;}
static U destroy(P a,P b){(void)a;(void)b;return 1;}
static U end(P a){(void)a;return 1;}
static const char* renderer(U x){(void)x;return "mock";}
static void color(float a,float b,float c,float d){assert(a==0&&b==1&&c==0&&d==1);}
static void clear(U a){assert(a==0x4000);}
static void readpix(int a,int b,int c,int d,U e,U f,P p){
    assert(a==8&&b==8&&c==1&&d==1&&e==0x1908&&f==0x1401);
    ((unsigned char*)p)[1]=fail?0:255;
}
P test_symbol(P h,const char*s){
    (void)h;
#define MOCK(x,y) if(!strcmp(s,#x))return (P)y
    MOCK(eglGetError,zero);MOCK(eglGetDisplay,getd);MOCK(eglInitialize,ini);
    MOCK(eglChooseConfig,choose);MOCK(eglCreatePbufferSurface,pb);MOCK(eglCreateContext,ctx);
    MOCK(eglMakeCurrent,current);MOCK(eglDestroyContext,destroy);MOCK(eglDestroySurface,destroy);
    MOCK(eglTerminate,end);MOCK(glGetString,renderer);MOCK(glClearColor,color);MOCK(glClear,clear);
    MOCK(glReadPixels,readpix);MOCK(glGetError,zero);return 0;
}
int main(void){
    assert(!test(0,0,0));fail=1;assert(test(0,0,0)==5);fail=2;assert(test(0,0,0)==2);
}
