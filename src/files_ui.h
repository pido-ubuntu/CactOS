/* Minimal read-only file browser for the CactOS UI. */
static char fdir[256]="/";
static struct {char name[64];int dir;} fents[16];
static int fnents;
static char ferr[96];

static void fload(void){
    fnents=0;ferr[0]=0;
    DIR *d=opendir(fdir);
    if(!d){snprintf(ferr,sizeof ferr,"Нет доступа: %.60s",fdir);return;}
    struct dirent *e;
    while((e=readdir(d))){
        if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;
        if(fnents>=16)break;
        snprintf(fents[fnents].name,sizeof fents[fnents].name,"%.60s",e->d_name);
        fents[fnents].dir=e->d_type==DT_DIR;
        fnents++;
    }
    closedir(d);
    for(int i=1;i<fnents;i++){
        int j=i-1;char n[64];int dr;
        strcpy(n,fents[i].name);dr=fents[i].dir;
        while(j>=0&&((fents[j].dir<dr)||(fents[j].dir==dr&&strcmp(fents[j].name,n)>0))){
            fents[j+1]=fents[j];j--;
        }
        strcpy(fents[j+1].name,n);fents[j+1].dir=dr;
    }
}
static void fjoin(const char *name){
    size_t n=strlen(fdir);
    if(n>1&&fdir[n-1]!='/'){if(n+1<sizeof fdir){fdir[n]='/';fdir[n+1]=0;n++;}}
    if(n+strlen(name)+1<sizeof fdir)strcpy(fdir+n,name);
    fload();
}
static void fup(void){
    size_t n=strlen(fdir);
    if(n<=1)return;
    if(fdir[n-1]=='/')n--;
    while(n>1&&fdir[n-1]!='/')n--;
    if(n>1&&fdir[n-1]=='/')n--;
    fdir[n]=0;
    if(!fdir[0])strcpy(fdir,"/");
    fload();
}
static void filepress(int k){
    int i=k-640;
    if(i<0||i>=fnents||i>=12)return;
    if(fents[i].dir){fjoin(fents[i].name);}
}
static void file_action(int k){
    if(k==FILEUP)fup();
}
static void fileview(void){
    txt(32,186,0,MUTED,ferr[0]?ferr:fdir);
    if(!ferr[0]){
        for(int i=0;i<fnents&&i<12;i++){
            int y=215+i*84;
            char lab[80];
            snprintf(lab,sizeof lab,"%.60s%s",fents[i].name,fents[i].dir?"/":"");
            button(28,y,664,76,640+i,lab,CARD,txt(0,-1,1,FG,lab)>600?0:1);
        }
        if(!fnents)center(360,600,0,MUTED,"Пусто");
    }
    button(28,1180,322,100,FILEUP,"Вверх",KEY,1);
    button(366,1180,326,100,HOME,"Домой",KEY,1);
    center(360,1330,0,MUTED,"Просмотр файлов, без изменений");
}
