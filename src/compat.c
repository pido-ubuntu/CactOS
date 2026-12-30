/* Native Android subset for programs explicitly linked to libcactandroid. */
extern int strcmp(const char*,const char*);
extern char *strcpy(char*,const char*);
extern unsigned long strlen(const char*);
extern int dprintf(int,const char*,...);
int __system_property_get(const char *key,char *dst){
    const char *names[]={"ro.product.device","ro.product.cpu.abi","ro.product.model","ro.hardware","ro.product.manufacturer","ro.build.type"};
    const char *values[]={"cactus","arm64-v8a","Redmi 6A","mt6765","Xiaomi","userdebug"};
    if(!dst)return 0;
    dst[0]=0;
    for(int i=0;key&&i<6;i++)if(!strcmp(key,names[i])){strcpy(dst,values[i]);return (int)strlen(dst);}
    return 0;
}
int __android_log_write(int priority,const char *tag,const char *msg){
    if(!msg)return -1;
    return dprintf(2,"%d/%.64s %.1024s\n",priority,tag?tag:"app",msg)<0?-1:1;
}
