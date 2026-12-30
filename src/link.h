/* One bounded RGB frame at a time. No shell, file paths or system keys over USB. */
#define LX 320
#define LY 528
#define PIXELS (LX*LY*3)
static int transfer(int fd,unsigned char *p,int n){
    while(n){
        struct pollfd pf={fd,POLLIN,0};
        if(poll(&pf,1,12000)<=0)return 0;
        ssize_t got=read(fd,p,n);
        if(got<1)return 0;
        p+=got;n-=got;
    }
    return 1;
}
static void link_input(int fd,int kind){
    static unsigned char msg[PIXELS+1];
    msg[0]=kind;
    unlink("/run/outgoing");
    for(;;){
        char b[80]="idle";
        if(line("/run/outgoing",b,sizeof b))unlink("/run/outgoing");
        printf("C06 %s\n",b);
        unsigned char token;
        if(!transfer(fd,&token,1)||token!='F'||!transfer(fd,msg+1,PIXELS))break;
        FILE *f=fopen("/run/incoming","wb");
        if(!f)break;
        int ok=fwrite(msg,1,sizeof msg,f)==sizeof msg;
        if(fclose(f)||!ok||rename("/run/incoming","/run/picture"))break;
    }
    unlink("/run/picture");unlink("/run/incoming");unlink("/run/outgoing");
}
