/* Properties private to this process. Chip ID supplied by the MTK loader. */
extern int strcmp(const char*,const char*),strncmp(const char*,const char*,unsigned long);
extern char *getenv(const char*);
extern int dprintf(int,const char*,...),vdprintf(int,const char*,__builtin_va_list),snprintf(char*,unsigned long,const char*,...);
static struct kv{char key[80],val[92];} pairs[12];
int property_get(const char*k,char*v,const char*def){
 if(!v||!k)return 0;
 const char *x=def?def:"";
 if(!strcmp(k,"vendor.connsys.driver.ready")&&getenv("CACT_CHIP"))x="yes";
 if(!strcmp(k,"persist.vendor.connsys.chipid")&&getenv("CACT_CHIP"))x=getenv("CACT_CHIP");
 if(!strcmp(k,"ro.hardware")||!strcmp(k,"ro.board.platform")||!strcmp(k,"ro.hardware.gralloc"))x="mt6765";
 if(!strcmp(k,"ro.hardware.egl"))x="mtk";
 for(int i=0;i<12;i++)if(*pairs[i].key&&!strcmp(k,pairs[i].key)){x=pairs[i].val;break;}
 int n=snprintf(v,92,"%s",x);
 if(getenv("CACT_CHIP"))dprintf(2,"get %s = %s\n",k,v);
 return n>=92?91:n;
}
int property_set(const char*k,const char*v){
 if(!k||!v||!getenv("CACT_CHIP"))return -1;
 for(int i=0;i<12;i++)if(!*pairs[i].key||!strcmp(k,pairs[i].key)){
  snprintf(pairs[i].key,80,"%s",k);snprintf(pairs[i].val,92,"%s",v);
  return 0;
 }
 return -1;
}
int __android_log_print(int pri,const char *tag,const char *fmt,...){
 __builtin_va_list ap;__builtin_va_start(ap,fmt);
 dprintf(2,"%d/%s ",pri,tag?tag:"app");int r=vdprintf(2,fmt,ap);__builtin_va_end(ap);
 dprintf(2,"\n");return r;
}
/* Compatibility symbols needed by newer Android 11 libraries copied into
   /system/gpu64 by the installer. Loaded through LD_PRELOAD so the dynamic
   linker finds them before the older runtime libhidlbase/libprocessgroup. */
const char* get_sched_policy_profile_name(int policy){
    static const char* const names[]={
        "SCHED_SP_DEFAULT","SCHED_SP_BACKGROUND","SCHED_SP_FOREGROUND",
        "SCHED_SP_DEFAULT","SCHED_SP_FOREGROUND","SCHED_SP_FOREGROUND",
        "SCHED_SP_TOP_APP","SCHED_SP_RT_APP","SCHED_SP_DEFAULT"};
    if(policy<-1||policy>=7)return 0;
    return names[policy+1];
}
long cact_getRequestingSid(void) __asm__("_ZN7android8hardware16getRequestingSidERKNS_2spINS_4hidl4base4V1_05IBaseEEE");
long cact_getRequestingSid(void){return 0;}
int cact_getMinSchedulerPolicy(void) __asm__("_ZN7android8hardware21getMinSchedulerPolicyERKNS_2spINS_4hidl4base4V1_05IBaseEEE");
int cact_getMinSchedulerPolicy(void){return 0;}
int cact_checkSubclass(void) __asm__("_ZNK7android4hidl4base4V1_08BnHwBase13checkSubclassEPKv");
int cact_checkSubclass(void){return 0;}
int cact_onValueRetrieval(void) __asm__("_ZNK7android8hardware7details13return_status16onValueRetrievalEv");
int cact_onValueRetrieval(void){return 0;}
unsigned long long atrace_get_enabled_tags(void){return 0;}
