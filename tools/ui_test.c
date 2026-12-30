#ifndef FOG_DIR
#define FOG_DIR "apps/"
#endif
#define main boot_main
#include "../src/init.c"
#undef main
#include <assert.h>
static void event(int kind,int code,int value){
    contact(&touch,(struct input_event){.type=kind,.code=code,.value=value});
}
static void tap(int x,int y){
    event(EV_ABS,ABS_MT_TRACKING_ID,1);
    event(EV_ABS,ABS_MT_POSITION_X,x);
    event(EV_ABS,ABS_MT_POSITION_Y,y);
    if(!touch.slots)event(EV_SYN,SYN_MT_REPORT,0);
    event(EV_SYN,SYN_REPORT,0);
    if(touch.slots)event(EV_ABS,ABS_MT_TRACKING_ID,-1);
    else event(EV_SYN,SYN_MT_REPORT,0);
    event(EV_SYN,SYN_REPORT,0);
    render();
}
static void drag(int start,int end){
    event(EV_ABS,ABS_MT_TRACKING_ID,1);
    event(EV_ABS,ABS_MT_POSITION_X,354);
    event(EV_ABS,ABS_MT_POSITION_Y,start);event(EV_SYN,SYN_REPORT,0);
    event(EV_ABS,ABS_MT_POSITION_Y,end);event(EV_SYN,SYN_REPORT,0);
    event(EV_ABS,ABS_MT_TRACKING_ID,-1);event(EV_SYN,SYN_REPORT,0);render();
}
static void save(const char *file){
    FILE *f=fopen(file,"wb");assert(f);fprintf(f,"P6\n720 1440\n255\n");
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        unsigned a=frame[y][x];fputc(a>>16,f);fputc(a>>8,f);fputc(a,f);
    }
    fclose(f);
}
int main(void){
    strcpy(cap,"87%");strcpy(temp,"32.7 C");strcpy(state,"Charging");
    strcpy(mem,"1721 МБ");strcpy(upt,"00:01:53");level=58;connected=1;
    touch.mt=touch.slots=1;touch.ax.maximum=719;touch.ay.maximum=1439;
    strcpy(clocktext,"20:54");strcpy(today,"29 декабря   /   UTC+3");
    strcpy(keyname,"Vol -");kpad=1;motor=1;usbline=1;voltage=4062;jack=1;
    notify_ui("КактОС готова к работе");notify_ui("Подключены наушники");
    render();save("home.ppm");tap(360,810);assert(page==APPS&&napp==3);save("apps.ppm");tap(334,280);assert(page==FOGAPP);tap(105,690);tap(612,1150);tap(268,690);tap(445,1150);assert(vm.val==15);save("calc.ppm");tap(350,1330);tap(334,375);tap(521,702);assert(vm.val==1);tap(605,118);
    Fog demo;FILE *df=fopen("examples/Demo.fog","rb");assert(df&&fread(&demo,1,sizeof demo,df)==sizeof demo);fclose(df);
    assert(fogvalid(&demo));demo.crc++;assert(!fogstore(&demo));demo.crc--;assert(fogstore(&demo));tap(362,815);assert(napp==4);tap(336,286);assert(fogapp.mode==3);tap(354,710);tap(354,710);assert(vm.val==2);save("demo.ppm");tap(605,118);
    drag(20,501);assert(page==SHADE);tap(170,271);assert(haptic);
    save("shade.ppm");tap(548,266);assert(night);drag(1170,501);assert(page==HOME);
    save("night.ppm");
    tap(100,970);assert(page==STATS);
    tap(320,1302);assert(page==LAB);save("lab.ppm");
    tap(340,1250);assert(page==CONFIRM&&pending==RECOVERY);
    tap(340,650);assert(page==HOME);
    tap(145,820);assert(page==WEB);save("web.ppm");tap(611,112);tap(510,800);assert(page==APK);tap(611,112);
    tap(450,980);assert(page==DEVICES);save("devices.ppm");
    tap(320,1326);assert(page==SHADE);tap(500,1310);assert(page==DEVICES);
    tap(623,102);assert(page==HOME);tap(144,1251);assert(page==TERM);
    drag(23,300);assert(page==SHADE);drag(760,345);assert(page==TERM);
    addline("CactOS 0.9.3 / ARM64");addline("help  info  health  screen  input  bt");
    addline("touch  all  clear  home  power");
    tap(532,1040);tap(427,1250);tap(288,1140);tap(603,1040);
    assert(!strcmp(edit,"info"));save("term.ppm");
    setvbuf(stdout,NULL,_IONBF,0);
    tap(625,1354);assert(!edit[0]&&lines>4&&strstr(hist[4],"Kernel"));
    tap(220,950);assert(!strcmp(edit,"info"));unlink("test-reply.tmp");
    tap(80,855);assert(cursor==1);tap(592,1250);assert(!strcmp(edit,"nfo"));
    tap(75,965);assert(!edit[0]);tap(85,1360);assert(page==HOME);
    touch.slots=0;tap(274,981);assert(page==TEST);tap(315,649);assert(tx==315&&ty==649);
    tap(612,97);assert(page==HOME);
    tap(274,981);tap(320,1300);assert(page==HOME);
    tap(274,981);touch.press=1;held=POWER;auto_home(expires);
    assert(page==HOME&&!touch.press&&held<0);render();
    tap(274,981);keypad((struct input_event){.type=EV_KEY,.code=KEY_VOLUMEUP,.value=1});
    assert(page==HOME);render();tap(620,976);assert(page==POWER);
    tap(314,317);assert(page==CONFIRM);tap(258,663);assert(page==HOME);
    keypad((struct input_event){.type=EV_KEY,.code=KEY_VOLUMEDOWN,.value=1});
    keypad((struct input_event){.type=EV_KEY,.code=KEY_POWER,.value=1});
    assert(page==TERM);
    static unsigned buf[1440][736];
    panel p={(unsigned char*)buf,720,1440,736*4,4,{16,8,0},{8,8,0},{0,8,0},{24,8,0}};
    present(&p);assert(buf[0][0]==(0xff000000|frame[0][0])&&!buf[0][720]);
    static unsigned pages[4320][736];
    video.map=(unsigned char *)pages;
    video.f.line_length=736*4;video.f.smem_len=sizeof pages;
    struct fb_var_screeninfo v={.xres=720,.yres=1440,.xres_virtual=736,.yres_virtual=4320,.bits_per_pixel=32};
    for(int k=0;k<3;k++){
        v.yoffset=k*1440;
        assert(window(&p,&video.f,&v));
        present(&p);assert(pages[k*1440][0]==(0xff000000|frame[0][0])&&!pages[k*1440][720]);
    }
    unsigned char *before=p.ptr;
    v.yoffset=2881;assert(!window(&p,&video.f,&v)&&before==p.ptr);
    v.yoffset=0;v.xoffset=17;assert(!window(&p,&video.f,&v)&&before==p.ptr);
    puts("PASS: three windows, invalid Y and X offsets");
    for(int j=0;j<11;j++){page=j;render();assert(nh<80);}
    strcpy(fdir,"/");fload();page=FILES;render();assert(nh<80);
    char cwd[256];assert(getcwd(cwd,sizeof cwd));
    snprintf(fdir,sizeof fdir,"%s/apps",cwd);fload();assert(fnents>=3);render();
    tap(360,215+40);assert(strstr(fdir,"/apps")!=NULL);
    fup();assert(!strcmp(fdir,cwd));render();
    puts("PASS: file browser page");
    puts("PASS: MT-A, MT-B, edit, cancel, power, chord, stride, eleven views + shade gestures + device controls");
}
