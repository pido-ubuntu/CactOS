#include <stdint.h>
#ifndef FOG_DIR
#define FOG_DIR "/run/"
#endif
#ifndef FOG_SYS_DIR
#define FOG_SYS_DIR "/system/apps"
#endif
#ifndef FOG_APK_DIR
#define FOG_APK_DIR "/system/apk"
#endif
typedef struct {char label[24];uint32_t op;int32_t arg;} FogKey;
typedef struct {char magic[4];uint32_t crc;char id[24],title[48],desc[104];uint8_t mode,cols,color,n;int32_t init;FogKey keys[16];} Fog;
_Static_assert(sizeof(Fog)==704,"FOG1 ABI");
static int fogstr(const char *s,int n){
    if(!*s)return 0;
    for(int i=0;i<n;i++){
        unsigned char c=s[i];
        if(!c)return 1;
        if(c>=32&&c<=126)continue;
        if((c!=208&&c!=209)||++i>=n)return 0;
        int u=(unsigned char)s[i];
        if(c==208?!(u==129||(u>=144&&u<=191)):!(u==145||(u>=128&&u<=143)))return 0;
    }
    return 0;
}
static uint32_t fogcrc(const Fog *a){
    uint32_t v=~0u;
    for(size_t i=8;i<sizeof *a;i++){
        v^=((const unsigned char*)a)[i];
        for(int j=0;j<8;j++)v=(v>>1)^((v&1)?0xedb88320u:0);
    }
    return ~v;
}
static int fogvalid(const Fog *a){
    if(memcmp(a->magic,"FOG1",4)||fogcrc(a)!=a->crc||!fogstr(a->title,48)||!fogstr(a->desc,104)||a->id[23]||
       a->id[0]<'a'||a->id[0]>'z'||strspn(a->id,"abcdefghijklmnopqrstuvwxyz0123456789_")!=strlen(a->id)||
       a->mode>3||!a->cols||a->cols>4||a->color>2||a->n>4*a->cols)return 0;
    for(int i=0;i<a->n;i++){
        const FogKey *k=a->keys+i;
        if(!fogstr(k->label,24)||k->op>13||(k->op>=11)!=(a->mode==1)||a->mode==2)return 0;
    }
    return 1;
}
static const char *fogops[]={"add","set","mul","div","digit","plus","minus","times","split","equals","clear","toggle","reset","lap"};
static char *fogtrim(char *s){
    while(*s==' '||*s=='\t')s++;
    size_t n=strlen(s);
    while(n&&(s[n-1]==' '||s[n-1]=='\t'||s[n-1]=='\r'))s[--n]=0;
    return s;
}
static int fogcopy(char *dst,size_t n,const char *src){
    size_t l=strlen(src);
    if(l>=n)return 0;
    memcpy(dst,src,l+1);
    return 1;
}
/* Текстовый .fog: строки "ключ: значение" (можно писать в блокноте). */
static int fogparse(const char *buf,size_t len,Fog *a){
    if(len>=4096)return 0;
    char tmp[4096];
    memcpy(tmp,buf,len);tmp[len]=0;
    memset(a,0,sizeof *a);
    memcpy(a->magic,"FOG1",4);
    a->cols=2;
    char *p=tmp;
    while(*p){
        char *e=strchr(p,'\n');
        if(e)*e=0;
        char *line=fogtrim(p);
        if(*line&&*line!='#'){
            char *c=strchr(line,':');
            if(c){
                *c=0;
                char *key=fogtrim(line);
                char *val=fogtrim(c+1);
                if(!strcmp(key,"id")){if(!fogcopy(a->id,sizeof a->id,val))return 0;}
                else if(!strcmp(key,"title")){if(!fogcopy(a->title,sizeof a->title,val))return 0;}
                else if(!strcmp(key,"description")||!strcmp(key,"desc")){if(!fogcopy(a->desc,sizeof a->desc,val))return 0;}
                else if(!strcmp(key,"mode")){
                    if(!strcmp(val,"number"))a->mode=0;
                    else if(!strcmp(val,"timer"))a->mode=1;
                    else if(!strcmp(val,"text"))a->mode=2;
                    else if(!strcmp(val,"apk"))a->mode=3;
                    else return 0;
                }
                else if(!strcmp(key,"columns")||!strcmp(key,"cols")) a->cols=(uint8_t)atoi(val);
                else if(!strcmp(key,"color")) a->color=(uint8_t)atoi(val);
                else if(!strcmp(key,"initial")) a->init=(int32_t)strtol(val,NULL,10);
                else if(!strcmp(key,"button")||!strcmp(key,"key")){
                    if(a->n>=16)return 0;
                    FogKey *k=&a->keys[a->n];
                    char *s1=strchr(val,'|');
                    if(!s1){
                        if(!fogcopy(k->label,sizeof k->label,val))return 0;
                        k->op=0;k->arg=0;
                    }else{
                        *s1=0;
                        if(!fogcopy(k->label,sizeof k->label,fogtrim(val)))return 0;
                        char *s2=strchr(s1+1,'|');
                        if(s2)*s2=0;
                        char *op=fogtrim(s1+1);
                        int idx=-1;
                        for(int i=0;i<14;i++)if(!strcmp(op,fogops[i])){idx=i;break;}
                        if(idx<0)return 0;
                        k->op=(uint32_t)idx;
                        k->arg=s2?(int32_t)strtol(fogtrim(s2+1),NULL,10):0;
                    }
                    a->n++;
                }
            }
        }
        if(!e)break;
        p=e+1;
    }
    a->crc=fogcrc(a);
    return fogvalid(a);
}
static Fog apps[12],fogapp;
static int napp;
static int foginsert(const Fog *a){
    if(!fogvalid(a))return 0;
    int found=-1;
    for(int i=0;i<napp;i++)if(!strcmp(apps[i].id,a->id)){found=i;break;}
    if(found>=0){apps[found]=*a;return 1;}
    if(napp>=12)return 0;
    int j=napp++;
    while(j&&strcmp(apps[j-1].id,a->id)>0){apps[j]=apps[j-1];j--;}
    apps[j]=*a;
    return 1;
}
static int fogload(const char *path,Fog *a){
    int fd=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0)return 0;
    char b[4096];
    ssize_t n=read(fd,b,sizeof b);close(fd);
    if(n<4)return 0;
    if(n==(ssize_t)sizeof(Fog)&&!memcmp(b,"FOG1",4)){
        memcpy(a,b,sizeof(Fog));
        return fogvalid(a);
    }
    return fogparse(b,(size_t)n,a);
}
static void fogscan_dir(const char *dir,int containers){
    DIR *d=opendir(dir);if(!d)return;
    struct dirent *e;
    while((e=readdir(d))){
        if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;
        char path[400];Fog a;
        if(containers){
            if(e->d_type!=DT_DIR&&e->d_type!=DT_UNKNOWN)continue;
            snprintf(path,sizeof path,"%.300s/%.80s/app.fog",dir,e->d_name);
            if(fogload(path,&a))foginsert(&a);
        }else{
            size_t n=strlen(e->d_name);
            if(n<5||n>27||strcmp(e->d_name+n-4,".fog"))continue;
            snprintf(path,sizeof path,"%.300s/%.80s",dir,e->d_name);
            if(!fogload(path,&a))continue;
            if(strlen(a.id)!=n-4||memcmp(e->d_name,a.id,n-4))continue;
            foginsert(&a);
        }
    }
    closedir(d);
}
static void fogscan(void){
    napp=0;
    fogscan_dir(FOG_SYS_DIR,0);
    fogscan_dir(FOG_APK_DIR,1);
    fogscan_dir(FOG_DIR,0);
}
static inline int fogstore(Fog*a){
    if(!fogvalid(a))return 0;
    fogscan();char name[128];snprintf(name,sizeof name,FOG_DIR "%s.fog",a->id);
    if(napp==12&&access(name,F_OK))return 0;
    const char *tmp=FOG_DIR ".fog.tmp";
    int fd=open(tmp,O_CREAT|O_TRUNC|O_WRONLY|O_NOFOLLOW,0600);if(fd<0)return 0;
    int ok=write(fd,a,sizeof *a)==sizeof *a;
    if(close(fd)||!ok||rename(tmp,name)){unlink(tmp);return 0;}
    return 1;
}
