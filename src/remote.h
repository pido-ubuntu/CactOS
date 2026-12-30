static unsigned char imagebuf[320*528*3+1];
static int64_t last_pic;
static int64_t millis(void){
    struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);
    return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
static void take_frame(void){
    if(!standalone)return;
    FILE *f=fopen("/run/picture","rb");
    if(f){
        unlink("/run/picture");
        if(fread(imagebuf,1,sizeof imagebuf,f)==sizeof imagebuf){
            last_pic=millis();dirty=1;
        }
        fclose(f);
    }
    if(last_pic&&millis()-last_pic>5000){last_pic=0;dirty=1;}
}
static int online(void){return last_pic&&imagebuf[0]==(page==WEB?1:2);}
static void remote_view(void){
    if(online()){
        for(int y=0;y<1056;y++)for(int x=0;x<640;x++){
            unsigned char *p=imagebuf+1+3*((y/2)*320+x/2);
            frame[180+y][40+x]=(p[0]<<16)|(p[1]<<8)|p[2];
        }
        hit(40,180,640,1056,LINK_TAP);
        button(34,1265,212,105,LINK_BACK,"Назад",KEY,0);
        button(248,1265,224,105,LINK_UP,"Выше",KEY,0);
        button(474,1265,212,105,LINK_DOWN,"Ниже",KEY,0);
    }else{
        rect(32,220,656,585,32,CARD);
        center(360,332,1,GREEN,"Подключение по USB");
        center(360,445,0,FG,page==WEB?"Chromium работает на ПК":"Android работает в эмуляторе ПК");
        center(360,536,0,MUTED,"Закрой консоль и запусти на ПК");
        center(360,614,3,CYAN,"python3 CactOS-0.9.13.zip");
        center(360,666,3,CYAN,page==WEB?"web https://example.org":"apk app.apk NameOfAVD");
    }
}
static void send_gesture(int k,int a,int b,int x,int y){
    if(!standalone||!online()||!access("/run/outgoing",F_OK))return;
    FILE *f=fopen("/run/event.tmp","w");if(!f)return;
    if(k==LINK_TAP)fprintf(f,"tap %d %d %d %d\n",(a-40)/2,(b-180)/2,(x-40)/2,(y-180)/2);
    else fprintf(f,"%s\n",k==LINK_BACK?"back":k==LINK_UP?"up":"down");
    fclose(f);rename("/run/event.tmp","/run/outgoing");
}
