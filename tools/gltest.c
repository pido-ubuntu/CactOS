#define main beforemain
#define TEST_RENDER
#include "../src/init.c"
#undef main
#include <assert.h>
static unsigned ref[H][W];
int main(void){
    size_t sz=736u*1440u*4u;
    char name[]="/tmp/cactos-gltest-XXXXXX";
    int fd=mkstemp(name);
    assert(fd>=0);unlink(name);
    assert(!ftruncate(fd,(off_t)sz));
    unsigned char *map=mmap(NULL,sz,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    assert(map!=MAP_FAILED);
    panel p={map,720,1440,736*4,4,{0,8,0},{8,8,0},{16,8,0},{24,8,0}};
    video.fd=fd;video.map=map;video.f.smem_len=sz;video.f.line_length=736*4;
    struct fb_var_screeninfo v={.xres=720,.yres=1440,.xres_virtual=736,.yres_virtual=1440,.bits_per_pixel=32};
    assert(window(&p,&video.f,&v));
    expose_fb(&p);
    page=HOME;render();
    assert(gpu_open());
    for(int i=0;i<300&&renderer==1;i++){usleep(10000);gpu_tick(now_s());}
    assert(renderer==2);
    int pages[]={HOME,SHADE,INTERNET,TERM};
    for(int j=0;j<4;j++){
        page=pages[j];compose();memcpy(ref,frame,sizeof frame);render();assert(renderer==2);
        unsigned *words=(unsigned*)map;
        int d=0;
        for(int y=0;y<H;y++)for(int x=0;x<W;x++){
            unsigned w=words[y*736+x];
            unsigned got=((w&255)<<16)|((w>>8&255)<<8)|(w>>16&255);
            if(abs((int)((ref[y][x]>>16)&255)-(int)((got>>16)&255))>6||
               abs((int)((ref[y][x]>>8)&255)-(int)((got>>8)&255))>6||
               abs((int)(ref[y][x]&255)-(int)(got&255))>6){d++;}
        }
        printf("view %d different %d\n",page,d);fflush(stdout);assert(d<W*H/50);
    }
    page=SHADE;render();action(I_OPEN,0);assert(page==INTERNET);
    kill(render_pid,SIGKILL);usleep(30000);render();assert(renderer==-1);
    close(fd);munmap(map,sz);
    puts("PASS renderer fallback");
}
