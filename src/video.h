/* Re-evaluate the scanout offset on each present. Never change resolution,
 * bit depth or the driver's chosen visible window. */
static struct {
    int fd;
    unsigned char *map;
    struct fb_fix_screeninfo f;
    struct fb_var_screeninfo v;
    unsigned long drawn,submitted;
    int err,enabled;
} video={.fd=-1,.enabled=1};

static int window(panel *p,const struct fb_fix_screeninfo *f,const struct fb_var_screeninfo *v){
    if(f->smem_start!=video.f.smem_start||f->smem_len!=video.f.smem_len||
       f->line_length!=p->stride||v->bits_per_pixel!=p->bytes*8||
       v->xres!=p->width||v->yres!=p->height||
       (uint64_t)v->xoffset+v->xres>v->xres_virtual||
       (uint64_t)v->yoffset+v->yres>v->yres_virtual||
       ((uint64_t)v->xoffset+v->xres)*p->bytes>p->stride||
       ((uint64_t)v->yoffset+v->yres)*p->stride>f->smem_len)return 0;
    p->ptr=video.map+(size_t)v->yoffset*p->stride+(size_t)v->xoffset*p->bytes;
    return 1;
}
static const char *fb_name="?";
static void video_status(const char *phase){
    static long last_t; static int last_err; static char last_phase[24];
    long t=now_s();
    if(!strcmp(phase,"done")&&t==last_t&&video.err==last_err&&!strcmp(last_phase,phase))return;
    last_t=t;last_err=video.err;snprintf(last_phase,sizeof last_phase,"%s",phase);
    char msg[250];
    snprintf(msg,sizeof msg,"page=%d draw=%lu pan=%lu mode=%s fb=%s xy=%u,%u stride=%u err=%d %s t=%ld",
        page,video.drawn,video.submitted,video.enabled?"pan":"copy",fb_name,
        video.v.xoffset,video.v.yoffset,video.f.line_length,video.err,phase,(long)now_s());
    report("/run/video",msg);
}
static void expose_fb(panel *p){
    fb_gpu_fd=video.fd;
    fb_gpu_off=(unsigned)(p->ptr-video.map);
    fb_gpu_stride=p->stride;fb_gpu_w=p->stride/4;fb_gpu_h=p->height;
    fb_gpu_len=video.f.smem_len;
    fb_gpu_alpha=channel(255,p->a)?255u:0u;
    int l0=p->r.length==8&&p->r.offset==0&&p->g.length==8&&p->g.offset==8&&p->b.length==8&&p->b.offset==16;
    int l16=p->r.length==8&&p->r.offset==16&&p->g.length==8&&p->g.offset==8&&p->b.length==8&&p->b.offset==0;
    fb_gpu_swz=l0?1u:0u;
    fb_name=l0?"RGBA":l16?"BGRA":"other";
    fb_gpu_ok=p->bytes==4&&p->width==W&&p->height==H&&p->stride>=W*4&&(p->stride&3)==0&&
        (l0||l16)&&(p->a.length==0||(p->a.length==8&&p->a.offset==24))&&video.map&&
        (unsigned long long)fb_gpu_off+(unsigned long long)p->stride*p->height<=video.f.smem_len;
}
static void redraw(panel *p){
    struct fb_var_screeninfo v={0};
    struct fb_fix_screeninfo f={0};
    if(ioctl(video.fd,FBIOGET_VSCREENINFO,&v)<0||ioctl(video.fd,FBIOGET_FSCREENINFO,&f)<0){
        video.err=errno;video_status("query-failed");return;
    }
    if(!window(p,&f,&v)){video.err=EINVAL;video_status("invalid-window");return;}
    video.v=v;
    expose_fb(p);
    if(gpu_direct_frame&&renderer==2){
        gpu_direct_frame=0; /* renderer already wrote the visible window */
    }else present(p);
    video.drawn++;
    if(video.enabled){
        if(!video.submitted)video_status("request");
        v.activate=FB_ACTIVATE_NOW;
        if(ioctl(video.fd,FBIOPAN_DISPLAY,&v)<0){
            video.err=errno;video.enabled=0;video_status("pan-failed");return;
        }
        video.submitted++;video.err=0;
    }
    video_status("done");
}
