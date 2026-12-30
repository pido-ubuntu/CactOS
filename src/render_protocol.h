#define QUADS 8192
typedef struct {int x,y,w,h,r,face,n;unsigned color;} Quad;
/* Shared one-frame state written by the UI process and read by the
   renderer. The renderer draws into the visible framebuffer window
   (/dev/fb0 on fd 4); if that mapping is unavailable the renderer
   exits and the UI falls back to its CPU compositor. */
typedef struct {
    unsigned count;
    unsigned fb_want;     /* 1: geometry valid, direct write allowed */
    unsigned fb_ready;    /* 1: renderer mapped fd 4 successfully */
    unsigned fb_pbw;      /* framebuffer width in pixels (stride / 4) */
    unsigned fb_h;        /* visible height */
    unsigned fb_stride;   /* framebuffer row stride in bytes */
    unsigned fb_off;      /* byte offset of the visible window inside the map */
    unsigned fb_len;      /* mapped framebuffer bytes */
    unsigned fb_alpha;    /* alpha byte written into every pixel (0 or 255) */
    unsigned fb_swz;      /* shader swizzle for GL_BGRA readback: 1 = r@0, 0 = r@16 */
    Quad q[QUADS];
} Batch;
