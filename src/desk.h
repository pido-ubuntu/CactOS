static int night;
static unsigned mixcolor(unsigned a,unsigned b,int p){
    unsigned c=0;
    for(int k=0;k<24;k+=8)c|=((((a>>k)&255)*(256-p)+((b>>k)&255)*p)>>8)<<k;
    return c;
}
static void disk(int x,int y,int r,unsigned color){rect(x-r,y-r,2*r,2*r,r,color);}
static void cactus(int x,int y,int u,unsigned dark,unsigned lit){
    rect(x-2*u,y-25*u,4*u,27*u,2*u,dark);
    rect(x-2*u,y-24*u,u,21*u,u/2,lit);
    rect(x-8*u,y-18*u,3*u,9*u,u,dark);
    rect(x-8*u,y-12*u,7*u,3*u,u,dark);
    rect(x-8*u,y-17*u,u,6*u,u/2,lit);
    rect(x+5*u,y-21*u,3*u,8*u,u,dark);
    rect(x+u,y-15*u,7*u,3*u,u,dark);
    rect(x+5*u,y-20*u,u,5*u,u/2,lit);
}
static void wallpaper(void){
    const unsigned sky[]={0x111932,0x254872,0x826592,0xf09269,0xffd48c};
    const unsigned dusk[]={0x07192b,0x0d334b,0x12526a,0x358990,0x98d8ac};
    const unsigned *pal=night?dusk:sky;
    for(int y=0;y<800;y++)rect(0,y,W,1,0,mixcolor(pal[y/200],pal[y/200+1],y%200*256/200));
    for(int i=1;i<75;i++){
        int x=(i*383+i*i*61)%720,y=87+(i*i*389+i*37)%418;
        if(y<316&&x>143&&x<577)continue;
        int s=i%11?2:4;rect(x,y,s,s,0,0xffedcc);
        if(s==4){rect(x-4,y+1,12,2,0,FG);rect(x+1,y-4,2,12,0,FG);}
    }
    disk(223,586,117,night?0xcfffe1:0xffe6aa);
    if(night)disk(263,548,102,0x186077);
    const int ridge[4][13]={
        {577,625,649,667,665,624,571,590,572,505,530,561,518},
        {544,591,659,685,713,710,685,650,614,617,639,656,620},
        {676,673,688,747,762,773,747,708,713,706,695,670,664},
        {794,785,798,803,827,818,810,788,772,769,755,772,785}};
    const unsigned rock[]={0xb26870,0x724967,0x3d3551,0x151e31};
    const unsigned teal[]={0x336c79,0x225065,0x103044,0x081d2a};
    for(int i=0;i<4;i++){
        if(i==2){cactus(81,710,4,0x503850,0xdc9975);cactus(651,721,3,0x332d4b,0x8c7272);}
        if(i==3)cactus(526,800,13,night?0x081d2a:0x151e31,night?0x216168:0x69475b);
        for(int x=0;x<W;x+=4){
            int p=x/60;
            int y=(ridge[i][p]*(60-x%60)+ridge[i][p+1]*(x%60))/60;
            y+=((x*43+x/9*11)%8)-4;
            rect(x,y,4,880-y,0,night?teal[i]:rock[i]);
        }
    }
    unsigned base=night?teal[3]:rock[3];
    for(int y=850;y<H;y++)rect(0,y,W,1,0,mixcolor(base,0x08131c,(y-850)*256/(H-850)));
}
static void statusbar(void){
    rect(37,34,14,14,7,connected?GREEN:GOLD);txt(64,51,0,FG,"CactOS  0.9.18");
    rect(306,36,108,8,4,MUTED);hit(220,0,280,69,SHADE);
    if(wifi.phase==N_ON)waves(432,50,-55,GREEN);
    txt(583-txt(0,-1,0,FG,cap),51,0,FG,cap);
    rect(600,27,65,30,7,FG);rect(604,31,57,22,4,BG);rect(667,36,5,12,2,FG);
    rect(607,34,clamp(atoi(cap),0,100)*51/100,16,3,usbline==1?GREEN:FG);
}
static void app(int x,int k,const char *label,unsigned color){
    int y=980;
    hit(x-84,y-86,168,204,k);
    rect(x-63,y-63,126,126,36,k==held?FG:color);
    if(k==STATS){
        for(int j=0;j<4;j++)rect(x-35+j*19,y-j*13+13,13,18+j*13,5,BG);
    }else if(k==TEST){
        for(int i=4;i;i--)disk(x,y,i*10,i%2?color:BG);
        disk(x,y,10,BG);
    }else if(k==DEVICES){
        for(int j=-1;j<2;j++){
            rect(x-4+j*22,y-45,8,90,3,BG);rect(x-45,y-4+j*22,90,8,3,BG);
        }
        rect(x-34,y-34,68,68,9,BG);rect(x-19,y-19,38,38,5,color);
    }else{
        disk(x,y+5,35,BG);disk(x,y+5,25,color);
        rect(x-14,y-36,28,29,0,color);rect(x-5,y-42,10,42,5,BG);
    }
    center(x,1095,0,FG,label);
}
static void desktop(void){
    wallpaper();statusbar();
    center(360,236,4,FG,clocktext);center(360,297,0,FG,today);
    button(22,762,210,108,WEB,"Браузер",KEY,0);button(236,762,248,108,APPS,"Приложения",GREEN,0);button(488,762,210,108,APK,"APK USB",KEY,0);
    app(101,STATS,"Система",CYAN);app(274,TEST,"Сенсор",0xbcb2ff);
    app(447,DEVICES,"Модули",GREEN);app(620,POWER,"Питание",GOLD);
    rect(32,1172,656,179,52,0x233440);
    rect(57,1197,128,128,38,held==TERM?FG:GREEN);center(121,1273,1,BG,">_");
    txt(212,1251,1,FG,"Терминал");txt(212,1295,0,MUTED,mem);
    hit(32,1172,457,179,TERM);
    rect(506,1205,2,111,0,0x49606b);
    hit(513,1172,175,179,SHADE);
    for(int j=0;j<3;j++){
        rect(558,1234+j*26,76,6,3,FG);
        disk(j==1?611:576,1237+j*26,9,GREEN);
    }
    rect(267,1400,186,8,4,MUTED);
}
static void quick(void){
    rect(0,0,W,H,0,BG);statusbar();
    txt(40,151,2,FG,clocktext);txt(237,144,0,MUTED,today);
    button(28,206,326,128,HAPTIC,!motor?"Нет вибро":haptic?"Вибро вкл":"Вибро выкл",haptic?GREEN:KEY,1);
    button(365,206,326,128,THEME,night?"Обои: ночь":"Обои: закат",night?CYAN:KEY,1);
    rect(32,361,656,176,32,CARD);
    txt(62,419,0,FG,"Подсветка");
    char b[48];
    if(level<0)strcpy(b,"нет доступа");
    else if(light_error)strcpy(b,"ошибка");
    else snprintf(b,sizeof b,"%d%%",level);
    txt(656-txt(0,-1,0,FG,b),419,0,MUTED,b);
    rect(65,466,590,22,11,KEY);
    if(level>=0){
        rect(65,466,level*590/100,22,11,GREEN);disk(65+level*590/100,477,22,FG);
        hit(36,428,648,109,BRIGHT);
    }
    rect(32,560,318,114,28,wifi.phase==N_ON?0x1b4035:CARD);
    hit(32,560,318,114,I_OPEN);txt(54,606,1,FG,"Интернет");
    if(wifi.phase==N_ON)waves(268,609,-50,GREEN);
    char sub[48];snprintf(sub,sizeof sub,"%.16s",wifi.phase==N_ON?wifi.active:"");
    txt(54,650,0,CYAN,wifi.phase==N_ON?sub:wifi.phase==N_FAIL?"Ошибка Wi-Fi":description());
    rect(366,560,322,114,28,renderer==2?0x173e34:CARD);hit(366,560,322,114,I_GPU);
    txt(389,606,1,FG,"Графика");
    txt(389,650,0,renderer<0?GOLD:CYAN,renderer==2?"GLES 2.0":renderer==1?"Запуск GPU":renderer<0?"CPU / повтор":"CPU / вкл. GPU");
    button(28,1255,317,114,POWER,"Питание",KEY,1);
    txt(39,758,1,FG,"Уведомления");
    if(notes)button(491,695,195,86,ERASE_NOTES,"Очистить",CARD,0);
    else txt(43,854,0,MUTED,"Пока ничего нет");
    for(int i=0;i<notes;i++){
        rect(32,807+127*i,656,111,24,CARD);
        rect(58,846+127*i,7,32,3,i==0?GREEN:MUTED);
        txt(85,872+127*i,0,FG,note[i]);
    }
    button(352,1255,338,114,CLOSE_SHADE,"Свернуть",KEY,1);
    rect(267,1400,186,8,4,MUTED);
}
static void device_panel(void){
    rect(32,193,656,536,32,CARD);
    row(268,"Экран","mtkfb");
    row(346,"Касания",connected?"mtk-tpd":"--");
    row(424,"Кнопки",kpad?"mtk-kpd":"--");
    row(502,"Последняя кнопка",keyname);
    row(580,"Разъём 3.5 мм",jack==2?"Гарнитура":jack==1?"Наушники":jack==0?"Пусто":"--");
    row(658,"Вибромотор",motor_error?"Ошибка":motor==1?"LED class":motor==2?"Timed output":"--");
    rect(32,765,656,291,32,CARD);
    row(841,"USB питание",usbline==1?"Есть":usbline==0?"Нет":"--");
    char b[48];if(voltage>0)snprintf(b,sizeof b,"%d мВ",voltage);else strcpy(b,"--");
    row(917,"Напряжение АКБ",b);row(992,"Температура АКБ",temp);
    if(motor)button(30,1112,660,123,VIBTEST,"Проверить вибрацию",GREEN,1);
    else center(360,1184,0,MUTED,"Вибромотор недоступен");
    button(29,1262,662,114,SHADE,"Быстрые настройки",KEY,1);
}
