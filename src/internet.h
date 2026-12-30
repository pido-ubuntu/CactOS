static WifiState wifi;
static AccessPoint selected;
static char secret[64],netmsg[80];
static int netoffset,netentry,keyset;
enum {I_OPEN=520,I_TOGGLE,I_RESCAN,I_PREV,I_NEXT,I_BACK,I_JOIN,I_DEL,I_SHIFT,I_SYMBOL,I_DROP,I_SPACE,I_GPU,I_RADIO,I_TRIES,I_WAIT,I_AP=540};
static void mask_clear(void){explicit_bzero(secret,sizeof secret);netentry=keyset=0;netmsg[0]=0;}
static void getwifi(void){
    if(!standalone)return;
    WifiState v;if(net_read(&v)&&memcmp(&v,&wifi,sizeof v)){
        wifi=v;if(netoffset>=v.n)netoffset=0;
        netmsg[0]=0;if(page==INTERNET||page==SHADE||page==HOME)dirty=1;
    }
}
static const char *description(void){
    switch(wifi.phase){
        case N_STOP:return "Выключение";
        case N_START:return "Запуск Wi-Fi";
        case N_SCAN:return "Поиск сетей";
        case N_SELECT:return wifi.n?"Выберите сеть":"Сети не найдены";
        case N_JOIN:return "Подключение";
        case N_LEASE:return "Получение IP";
        case N_ON:return wifi.ip;
        case N_FAIL:return wifi.msg;
        default:return "Wi-Fi выключен";
    }
}
static void waves(int x,int y,int db,unsigned color){
    int n=db>=-55?4:db>=-67?3:db>=-80?2:1;
    for(int i=0;i<4;i++)rect(x+13*i,y-10-8*i,9,10+8*i,4,i<n?color:0x39464e);
}
static void net_send(int op){
    if(net_request(op,&selected,secret))strcpy(netmsg,"Нет связи со службой");
    else strcpy(netmsg,"Запрос отправлен");
}
static void net_action_ui(int k){
    if(k==I_OPEN){mask_clear();page=INTERNET;netoffset=0;return;}
    if(k==I_RADIO){mask_clear();netentry=2;return;}
    if(k==I_TRIES){net_send(W_ATTEMPTS);return;}
    if(k==I_WAIT){net_send(W_DELAY);return;}
    if(k==I_TOGGLE){net_send(wifi.phase==N_OFF?W_ENABLE:W_STOP);return;}
    if(k==I_DROP){net_send(W_DISCONNECT);return;}
    if(k==I_RESCAN){net_send(W_SCAN);return;}
    if(k==I_NEXT&&netoffset+6<wifi.n)netoffset+=6;
    if(k==I_PREV&&netoffset>=6)netoffset-=6;
    if(k>=I_AP&&k<I_AP+6&&netoffset+k-I_AP<wifi.n){
        mask_clear();selected=wifi.ap[netoffset+k-I_AP];
        if(selected.security==2){strcpy(netmsg,"Нужна WPA2-PSK");return;}
        netentry=1;return;
    }
    if(!netentry)return;
    size_t n=strlen(secret);
    if(k==I_BACK){mask_clear();return;}
    if(k==I_JOIN){
        if(selected.security&&n<8){strcpy(netmsg,"Минимум 8 знаков");return;}
        net_send(W_JOIN);explicit_bzero(secret,sizeof secret);netentry=0;return;
    }
    if(k==I_DEL&&n)secret[n-1]=0;
    if(k==I_SHIFT)keyset=keyset==1?0:1;
    if(k==I_SYMBOL)keyset=keyset==2?0:2;
    if(k==I_SPACE)k=32;
    if(k>=32&&k<=126&&n<63){secret[n]=(char)k;secret[n+1]=0;}
    netmsg[0]=0;
}
static void internet(void){
    if(netentry==2){
        txt(38,248,2,FG,"Радиомодуль");
        char chip[64]="До первого запуска";
        if(wifi.chip)snprintf(chip,sizeof chip,"MediaTek  0x%04x",wifi.chip);
        txt(40,316,0,CYAN,chip);
        rect(30,380,660,292,30,CARD);
        txt(55,461,0,FG,"Попытки питания");
        button(446,399,216,96,I_TRIES,wifi.single?"1":"8",KEY,1);
        txt(55,599,0,FG,"Ожидание скана");
        button(446,537,216,96,I_WAIT,wifi.slow?"8 с":"4 с",KEY,1);
        txt(38,763,0,MUTED,"Нажми на значение для смены");
        txt(38,823,0,MUTED,"Действует до перезагрузки");
        txt(38,920,0,CYAN,"Профиль из vendor");
        txt(38,985,3,FG,"WMT_SOC.cfg");
        txt(38,1080,0,GOLD,description());
        button(30,1250,660,110,I_BACK,"К сетям",KEY,1);
        return;
    }
    if(netentry){
        char b[96];snprintf(b,sizeof b,"%.32s",selected.ssid);
        txt(38,246,3,CYAN,b);
        txt(38,330,1,FG,selected.security?"Пароль WPA2":"Открытая сеть");
        if(selected.security){
            int n=(int)strlen(secret);char mask[35];memset(mask,'*',sizeof mask);mask[n>30?30:n]=0;
            rect(30,376,660,103,23,CARD);txt(53,440,3,FG,mask);
            snprintf(b,sizeof b,"%d/63",n);txt(575,440,3,MUTED,b);
        }else txt(38,429,0,GOLD,"Соединение без шифрования");
        if(*netmsg)txt(38,547,0,GOLD,netmsg);
        button(25,602,221,108,I_BACK,"Назад",KEY,1);
        button(256,602,437,108,I_JOIN,"Подключить",GREEN,1);
        if(!selected.security)return;
        const char *letters[]={"1234567890","qwertyuiop","asdfghjkl","zxcvbnm.-"};
        const char *sym[]={"!@#$%^&*()","_+-=[]{}|~",";:'\",.<>/?","\\`"};
        for(int i=0;i<4;i++){
            const char *s=keyset==2?sym[i]:letters[i];
            for(int j=0;s[j];j++){
                char label[2]={(char)(keyset==1?toupper(s[j]):s[j]),0};
                button(10+j*70,798+i*113,70,111,label[0],label,KEY,1);
            }
        }
        button(10,1255,142,120,I_SHIFT,"Aa",keyset==1?CYAN:CARD,1);
        button(152,1255,138,120,I_SYMBOL,keyset==2?"abc":"#+=",CARD,0);
        button(290,1255,211,120,I_SPACE,"Пробел",CARD,0);
        button(501,1255,205,120,I_DEL,"Стереть",CARD,0);
        return;
    }
    rect(28,186,664,198,37,CARD);
    int on=wifi.phase!=N_OFF;
    txt(56,257,1,FG,"Wi-Fi");
    button(219,205,202,83,I_RADIO,"Радио",KEY,0);
    button(435,205,230,83,I_TOGGLE,on?"Выключить":"Включить",on?KEY:GREEN,0);
    txt(57,339,0,wifi.phase==N_FAIL?GOLD:CYAN,*netmsg?netmsg:description());
    txt(37,464,1,FG,"Сети рядом");
    if(wifi.active[0])button(288,401,205,89,I_DROP,"Отключить",KEY,0);
    button(497,401,192,89,I_RESCAN,"Обновить",KEY,0);
    if(!wifi.n){
        center(360,833,1,MUTED,wifi.phase==N_OFF?"Включи Wi-Fi":"Пока нет сетей");
        if(wifi.phase==N_FAIL)center(360,901,0,GOLD,"Подробности в drvlog");
    }
    for(int j=0;j<6&&netoffset+j<wifi.n;j++){
        AccessPoint *a=&wifi.ap[netoffset+j];int y=508+j*123;
        int active=wifi.active[0]&&!strcmp(wifi.active,a->ssid);
        rect(30,y,660,111,24,active?0x173e34:CARD);hit(30,y,660,111,I_AP+j);
        waves(54,y+71,a->rssi,active?GREEN:CYAN);
        txt(124,y+46,3,FG,a->ssid);
        char b[96];snprintf(b,sizeof b,"%s   %d dBm",a->security==1?"WPA2":a->security?"---":"OPEN",a->rssi);
        txt(124,y+85,0,active?GREEN:MUTED,b);
    }
    if(netoffset)button(24,1281,220,102,I_PREV,"Назад",KEY,0);
    if(netoffset+6<wifi.n)button(476,1281,220,102,I_NEXT,"Дальше",KEY,0);
    if(wifi.n){char total[32];snprintf(total,sizeof total,"%d / %d",netoffset/6+1,(wifi.n+5)/6);center(360,1345,0,MUTED,total);}
}
