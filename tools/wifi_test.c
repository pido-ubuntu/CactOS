#include <sys/resource.h>
#define main beforemain
#include "../src/init.c"
#undef main
#include <assert.h>
static pid_t launcher_pid; static int detected_chip;
static void wifi_load(void){} static void spawn_runtime(int x){} static int radio_power(int x,int n){if(x)pause();return 1;} static void runtime_devices(void){}
#define open(...) (-1)
#define unlink(s) ((void)0)
#include "../src/netservice.h"
#undef unlink
#undef open
int main(void){
 char b[]="header\na\t2412\t-75\t[ESS]\tTest\nb\t2412\t-39\t[WPA2-PSK-CCMP][ESS]\tA\\x20B\nc\t2412\t-60\t[ESS]\tTest\nd\t2412\t-80\t[WPA2-SAE-CCMP][ESS]\tWPA3\n";
 scan_results(b);
 assert(ns.n==3&&ns.ap[1].rssi==-60&&!strcmp(ns.ap[0].ssid,"A B")&&ns.ap[2].security==2);
 wifi=ns;page=SHADE;render();assert(at(100,610)==I_OPEN);action(I_OPEN,0);render();
 assert(at(180,550)==I_AP);action(I_AP,0);render();assert(netentry);action(I_SHIFT,0);action('A',0);assert(!strcmp(secret,"A"));action(I_BACK,0);assert(!*secret&&!netentry);
 action(I_RADIO,0);render();assert(at(500,440)==I_TRIES);action(I_BACK,0);assert(!netentry);
 power_begin(1);assert(power_pid>0);power_begin(0);
 for(int i=0;i<100&&power_pid;i++){usleep(10000);power_tick();}
 assert(!power_pid&&!wanted);
 int pair[2];assert(!socketpair(AF_UNIX,SOCK_DGRAM,0,pair));ctrl=pair[0];
 WifiRequest q={.ap=ns.ap[0]};strcpy(q.key,"short");assert(!join_ap(&q));
 strcpy(q.key,"example1");
 pid_t p=fork();assert(p>=0);
 if(!p){
 const char*cmd[]={"REMOVE_NETWORK all","ADD_NETWORK","SET_NETWORK 7 ssid 412042","SET_NETWORK 7 key_mgmt WPA-PSK","SET_NETWORK 7 proto RSN","SET_NETWORK 7 psk \"example1\"","SELECT_NETWORK 7"};
 for(int i=0;i<7;i++){char m[256]={0};assert(recv(pair[1],m,255,0)>0);assert(!strcmp(m,cmd[i]));send(pair[1],i==1?"7\n":"OK",2,0);}
 _exit(0);
 }
 assert(join_ap(&q));int st;assert(waitpid(p,&st,0)==p&&st==0);puts("PASS SSID + UI + WPA2 mock");
}
