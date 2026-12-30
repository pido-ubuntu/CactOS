static struct {long long val,acc,start,elapsed,lap;int op,fresh,err,clicked;} vm;
static long long fogtime(void){return vm.elapsed+(vm.start?millis()-vm.start:0);}
static void fogpress(int k){
    if(page==APPS&&k>=600&&k<600+napp){
        fogapp=apps[k-600];memset(&vm,0,sizeof vm);vm.val=fogapp.init;vm.fresh=1;page=FOGAPP;return;
    }
    if(page!=FOGAPP||k<620||k>=620+fogapp.n)return;
    FogKey b=fogapp.keys[k-620];int op=b.op;long long arg=b.arg;
    if(op==10||op==12){memset(&vm,0,sizeof vm);vm.val=fogapp.init;vm.fresh=1;return;}
    if(vm.err)return;
    vm.clicked=1;
    if(op==11){if(vm.start){vm.elapsed=fogtime();vm.start=0;}else vm.start=millis();return;}
    if(op==13){vm.lap=fogtime();return;}
    if(op>=5&&op<=9){
        if(vm.op&&!vm.fresh){
            if(vm.op==5)vm.val=vm.acc+vm.val;
            if(vm.op==6)vm.val=vm.acc-vm.val;
            if(vm.op==7)vm.val=vm.acc*vm.val;
            if(vm.op==8){if(!vm.val)vm.err=1;else vm.val=vm.acc/vm.val;}
        }
        vm.acc=vm.val;vm.op=op==9?0:op;vm.fresh=1;
    }else{
        if(op==0)vm.val+=arg;
        if(op==1)vm.val=arg;
        if(op==2)vm.val*=arg;
        if(op==3){if(!arg)vm.err=1;else vm.val/=arg;}
        if(op==4)vm.val=(vm.fresh?0:vm.val*10)+arg;
        vm.fresh=0;
    }
    if(vm.val>999999999||vm.val< -999999999)vm.err=1;
}
static void fogview(void){
    static const unsigned palette[]={GREEN,CYAN,GOLD};
    if(page==APPS){
        if(held<0)fogscan();
        txt(34,215,0,MUTED,"FOG  /  Локальные приложения");
        for(int i=0;i<napp;i++){
            int y=245+i*88;
            button(28,y,664,84,600+i,apps[i].title,CARD,txt(0,-1,1,FG,apps[i].title)>540?0:1);
            rect(58,y+32,20,20,10,palette[apps[i].color]);
        }
        button(28,1255,664,84,FILEOPEN,"Файлы",CARD,1);
        txt(34,1375,0,MUTED,"Установка по USB до перезагрузки");return;
    }
    unsigned a=palette[fogapp.color];char buf[104];
    rect(28,200,664,395,32,CARD);
    txt(56,265,txt(0,-1,2,FG,fogapp.title)>590?0:2,a,fogapp.title);
    int liney=332;char linebuf[106]={0};size_t j=0;
    for(const char*s=fogapp.desc;*s;){
        int n=(unsigned char)*s>=128?2:1;
        memcpy(linebuf+j,s,n);linebuf[j+n]=0;
        if(txt(0,-1,0,FG,linebuf)>590){linebuf[j]=0;txt(56,liney,0,MUTED,linebuf);liney+=34;j=0;}
        else{j+=n;s+=n;}
    }
    txt(56,liney,0,MUTED,linebuf);
    if(fogapp.mode==1){
        long long t=fogtime()/1000;
        snprintf(buf,sizeof buf,"%02lld:%02lld:%02lld",t/3600,t/60%60,t%60);
        if(vm.lap){char l[64];snprintf(l,sizeof l,"Круг  %lld.%03lld c",vm.lap/1000,vm.lap%1000);txt(56,566,0,a,l);}
    }else if(vm.err)strcpy(buf,"Ошибка");
    else if(fogapp.mode==2||(fogapp.mode==3&&!vm.clicked))buf[0]=0;
    else snprintf(buf,sizeof buf,"%lld %c",vm.val,vm.op?"+-*/"[vm.op-5]:' ');
    center(360,508,2,FG,buf);
    int w=664/fogapp.cols;
    for(int i=0;i<fogapp.n;i++){
        FogKey *b=fogapp.keys+i;
        const char*label=b->op==11?(vm.start?"Пауза":"Старт"):b->label;
        button(28+i%fogapp.cols*w,635+i/fogapp.cols*150,w,147,620+i,label,(b->op==4||b->op==10||b->op==12||b->op==13)?KEY:a,txt(0,-1,1,FG,label)>w-22?0:1);
    }
    button(28,1290,664,104,APPS,"Все приложения",CARD,1);
}
