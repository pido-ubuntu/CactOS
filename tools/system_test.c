#define FOG_DIR "no-ram-apps/"
#define FOG_SYS_DIR "system/apps"
#define FOG_APK_DIR "system/apk"
#define main bootmain
#include "../src/init.c"
#undef main
#include <assert.h>
int main(void){
 fogscan();assert(napp==4);
 for(int i=0;i<napp;i++){
   printf("%s %s\n",apps[i].id,apps[i].title);
   if(apps[i].mode==3){page=APPS;action(600+i,0);action(620,0);assert(vm.val==1);}
   else{char name[64];snprintf(name,sizeof name,"apps/%s.fog",apps[i].id);
     Fog f;assert(fogload(name,&f));assert(!memcmp(&f,&apps[i],sizeof f));}
 }
 return 0;
}
