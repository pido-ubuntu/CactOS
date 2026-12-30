/* Validated visible fbdev mapping, inherited from CactOS 0.3. */
#include <stdint.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/sysmacros.h>
#include <linux/fb.h>
typedef struct {
    unsigned char *ptr;
    unsigned width,height,stride,bytes;
    struct fb_bitfield r,g,b,a;
} panel;
static unsigned channel(unsigned c,struct fb_bitfield f) {
    return f.length ? ((c*((1u<<f.length)-1u)+127)/255)<<f.offset:0;
}
static void ui(panel *,int,unsigned char *,struct fb_fix_screeninfo,struct fb_var_screeninfo);
static int field_ok(struct fb_bitfield f,unsigned bits){
    return !f.length||(!f.msb_right&&f.length<=8&&f.offset<=bits-f.length);
}
static int draw_panel(void){
    int fd=open("/dev/fb0",O_RDWR|O_CLOEXEC);
    if(fd<0)fd=open("/dev/graphics/fb0",O_RDWR|O_CLOEXEC);
    if(fd<0&&standalone){
        /* Android kernels without devtmpfs: use only the framebuffer's public major/minor. */
        char d[32]; unsigned a,b;
        if(line("/sys/class/graphics/fb0/dev",d,sizeof d)&&sscanf(d,"%u:%u",&a,&b)==2&&a==29&&b==0){
            if(mknod("/dev/fb0",S_IFCHR|0600,makedev(a,b))==0)
                fd=open("/dev/fb0",O_RDWR|O_CLOEXEC);
        }
    }
    if(fd<0)return 0;
    struct fb_fix_screeninfo f={0};struct fb_var_screeninfo v={0};
    int ok=0;
    if(ioctl(fd,FBIOGET_FSCREENINFO,&f)<0||ioctl(fd,FBIOGET_VSCREENINFO,&v)<0)goto done;
    unsigned bits=v.bits_per_pixel;
    if(f.type!=FB_TYPE_PACKED_PIXELS||f.visual!=FB_VISUAL_TRUECOLOR||
       (bits!=16&&bits!=24&&bits!=32)||v.nonstd||v.grayscale||
       v.xres<120||v.yres<160||v.xres>4096||v.yres>4096||
       !v.red.length||!v.green.length||!v.blue.length||
       !field_ok(v.red,bits)||!field_ok(v.green,bits)||!field_ok(v.blue,bits)||
       !field_ok(v.transp,bits)||!f.smem_len||f.smem_len>128u*1024*1024||
       ((uint64_t)v.xoffset+v.xres)*(bits/8)>f.line_length||
       ((uint64_t)v.yoffset+v.yres)*f.line_length>f.smem_len)goto done;
    unsigned char *m=mmap(NULL,f.smem_len,PROT_WRITE|PROT_READ,MAP_SHARED,fd,0);
    if(m==MAP_FAILED)goto done;
    panel p={m+v.yoffset*f.line_length+v.xoffset*(bits/8),v.xres,v.yres,f.line_length,bits/8,
        v.red,v.green,v.blue,v.transp};
    ui(&p,fd,m,f,v);munmap(m,f.smem_len);ok=1;
done:
    close(fd);return ok;
}
