/* One process owns the launcher, supplicant and DHCP lease. No keys on disk. */
#include <sys/un.h>
#include <poll.h>
#include <arpa/inet.h>
static WifiState ns;
static pid_t wpapid,dhpid;
static int ctrl=-1,netid=-1,tries,netphase;
static long nettime(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec;}
static long deadline;
static void publish(int phase,const char *why){
    ns.phase=phase;snprintf(ns.msg,sizeof ns.msg,"%s",why);
    int fd=open("/run/wifi.tmp",O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW,0600);
    if(fd<0)return;
    int ok=write(fd,&ns,sizeof ns)==sizeof ns;
    close(fd);if(ok)rename("/run/wifi.tmp","/run/wifi.state");
    printf("WiFi %d %s\n",phase,why);
}
static pid_t netexec(char *const a[]){
    pid_t p=fork();
    if(!p){
        int fd=open("/dev/null",O_RDONLY);
        if(fd<0||dup2(fd,0)<0)_exit(125);
        for(int i=3;i<1024;i++)close(i);
        char *env[]={"PATH=/system/bin",NULL};
        execve(a[0],a,env);perror(a[0]);_exit(127);
    }
    return p>0?p:0;
}
static int childrunning(pid_t *p){
    if(*p<=0)return 0;
    int st=0;pid_t r=waitpid(*p,&st,WNOHANG);
    if(!r||(r<0&&errno==EINTR))return 1;
    printf("service %d stopped status %d\n",*p,st);*p=0;return 0;
}
static void stopchild(pid_t *p){
    if(!childrunning(p))return;
    kill(*p,SIGTERM);
    for(int i=0;i<30&&childrunning(p);i++)usleep(50000);
    if(*p){kill(*p,SIGKILL);waitpid(*p,NULL,WNOHANG);*p=0;}
}
static void lease_stop(void){
    stopchild(&dhpid);ns.ip[0]=0;unlink("/etc/resolv.conf");
}
static void client_close(void){
    if(ctrl>=0)close(ctrl);
    ctrl=-1;unlink("/run/wpa.client");
}
static int wcmd(const char *cmd,char *buf,size_t sz){
    if(ctrl<0){
        struct sockaddr_un here={.sun_family=AF_UNIX,.sun_path="/run/wpa.client"};
        struct sockaddr_un there={.sun_family=AF_UNIX,.sun_path="/run/wpa/wlan0"};
        ctrl=socket(AF_UNIX,SOCK_DGRAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0);unlink(here.sun_path);
        if(ctrl<0||bind(ctrl,(void*)&here,sizeof here)||connect(ctrl,(void*)&there,sizeof there)){client_close();return 0;}
    }
    struct pollfd pf={ctrl,POLLIN,0};
    if(send(ctrl,cmd,strlen(cmd),0)<0||poll(&pf,1,1600)<=0){client_close();return 0;}
    ssize_t n=recv(ctrl,buf,sz-1,0);if(n<0){client_close();return 0;}
    buf[n]=0;return strncmp(buf,"FAIL",4)&&strncmp(buf,"UNKNOWN",7);
}
static int wok(const char *s){char b[128];return wcmd(s,b,sizeof b)&&!strncmp(b,"OK",2);}
static int ensuresupp(void){
    if(childrunning(&wpapid))return 1;
    client_close();unlink("/run/wpa/wlan0");
    char *a[]={"/system/bin/wpa_supplicant","-i","wlan0","-D","nl80211","-C","/run/wpa","-q",NULL};
    wpapid=netexec(a);
    for(int i=0;i<50&&childrunning(&wpapid);i++){
        char b[16];if(wcmd("PING",b,sizeof b)&&!strncmp(b,"PONG",4))return 1;
        usleep(100000);
    }
    stopchild(&wpapid);return 0;
}
static pid_t power_pid;
static int wanted,writing,expired;
static void power_begin(int on){
    wanted=on;
    if(power_pid>0){
        if(!on && writing&&!expired){kill(power_pid,SIGKILL);publish(N_STOP,"Cancel power-on");}
        return;
    }
    writing=on;expired=0;
    power_pid=fork();
    if(!power_pid)_exit(radio_power(on,ns.single?1:8)?0:1);
    if(power_pid<0){power_pid=0;publish(N_FAIL,"Power fork");return;}
    deadline=nettime()+15;
    publish(on?N_START:N_STOP,on?"WMT power-on":"WMT power-off");
}
static void scan_begin(void){
    netphase=0;
    if(!ensuresupp()){publish(N_FAIL,"WPA / drvlog");return;}
    char b[64]={0};
    if(!wcmd("SCAN",b,sizeof b)&&strncmp(b,"FAIL-BUSY",9)){publish(N_FAIL,"Scan failed");return;}
    tries=0;netphase=N_SCAN;deadline=nettime()+(ns.slow?8:4);publish(N_SCAN,"Scan");
}
static void power_tick(void){
    long now=nettime();
    if(power_pid>0){
        int st=0;pid_t done=waitpid(power_pid,&st,WNOHANG);
        if(done<0&&errno==EINTR)return;
        if(!done){
            if(now>=deadline&&!expired){
                kill(power_pid,SIGKILL);expired=1;publish(N_FAIL,"WMT write timeout");
            }
            return;
        }
        power_pid=0;
        if(writing!=wanted){power_begin(wanted);return;}
        if(expired||done<0||!WIFEXITED(st)||WEXITSTATUS(st)){publish(N_FAIL,"WMT power failed");return;}
        deadline=now+10;
    }
    if(ns.phase!=N_START&&ns.phase!=N_STOP)return;
    if((!access("/sys/class/net/wlan0",F_OK))==wanted){
        if(wanted)scan_begin();else publish(N_OFF,"Off");
    }else if(now>=deadline)publish(N_FAIL,wanted?"wlan0 missing":"wlan0 still present");
}
static void enable_radio(void){
    if(power_pid||ns.phase==N_STOP||ns.phase==N_START)return;
    if(!access("/sys/class/net/wlan0",F_OK)){scan_begin();return;}
    publish(N_START,"Starting");
    if(!childrunning(&launcher_pid)){
        wifi_load();ns.chip=detected_chip;
        if(!detected_chip||access("/sys/module/wlan_drv_gen4m",F_OK)){publish(N_FAIL,"MTK modules / vendor");return;}
        spawn_runtime(1);usleep(650000);
    }
    if(!childrunning(&launcher_pid)){publish(N_FAIL,"WMT exit / drvlog");return;}
    power_begin(1);
}
static int decode_ssid(char out[33],const char *s){
    int n=0;
    while(*s){
        unsigned c=(unsigned char)*s++;
        if(c=='\\'){
            if(*s=='x'&&isxdigit(s[1])&&isxdigit(s[2])){
                char tmp[3]={s[1],s[2],0};c=strtoul(tmp,NULL,16);s+=3;
            }else if(*s=='\\'||*s=='"')c=*s++;else return 0;
        }
        if(c<32||c==127||n>=32)return 0;
        out[n++]=(char)c;
    }
    out[n]=0;return n;
}
static void scan_results(char *buf){
    ns.n=0;char *save=NULL,*s=strtok_r(buf,"\n",&save);
    while(s&&(s=strtok_r(NULL,"\n",&save))){
        char *fields[4],*r=s;int i;
        for(i=0;i<4;i++){fields[i]=strsep(&r,"\t");if(!r)break;}
        if(i!=4)continue;
        char *f=fields[3];
        if(!strstr(f,"[ESS]"))continue;
        AccessPoint a={.rssi=atoi(fields[2])};
        if(!decode_ssid(a.ssid,r))continue;
        if(strstr(f,"PSK")&&strstr(f,"WPA2"))a.security=1;
        else if(strstr(f,"WPA")||strstr(f,"WEP")||strstr(f,"OWE")||strstr(f,"RSN")||strstr(f,"SAE"))a.security=2;
        for(i=0;i<ns.n;i++)if(!strcmp(ns.ap[i].ssid,a.ssid)&&ns.ap[i].security==a.security)break;
        if(i<ns.n){if(a.rssi>ns.ap[i].rssi)ns.ap[i]=a;}
        else if(ns.n<MAX_AP)ns.ap[ns.n++]=a;
    }
    for(int i=1;i<ns.n;i++)for(int j=i;j>0&&ns.ap[j].rssi>ns.ap[j-1].rssi;j--){
        AccessPoint a=ns.ap[j];ns.ap[j]=ns.ap[j-1];ns.ap[j-1]=a;
    }
}
static int join_ap(WifiRequest *q){
    int valid=0;
    for(int i=0;i<ns.n;i++)if(ns.ap[i].security==q->ap.security&&!strcmp(ns.ap[i].ssid,q->ap.ssid))valid=1;
    if(!valid||q->ap.security>1||q->ap.security<0)return 0;
    size_t len=strlen(q->key);
    if(q->ap.security&&(len<8||len>63))return 0;
    for(size_t i=0;i<len;i++)if((unsigned char)q->key[i]<32||(unsigned char)q->key[i]>126)return 0;
    lease_stop();ns.active[0]=0;
    char b[256],hex[65]={0};
    for(size_t i=0;q->ap.ssid[i];i++)snprintf(hex+i*2,3,"%02x",(unsigned char)q->ap.ssid[i]);
    if(!wok("REMOVE_NETWORK all")||!wcmd("ADD_NETWORK",b,sizeof b)||!isdigit(*b))return 0;
    netid=atoi(b);
    snprintf(b,sizeof b,"SET_NETWORK %d ssid %s",netid,hex);
    if(!wok(b))return 0;
    snprintf(b,sizeof b,"SET_NETWORK %d key_mgmt %s",netid,q->ap.security?"WPA-PSK":"NONE");
    if(!wok(b))return 0;
    if(q->ap.security){
        snprintf(b,sizeof b,"SET_NETWORK %d proto RSN",netid);if(!wok(b))return 0;
        snprintf(b,sizeof b,"SET_NETWORK %d psk \"%s\"",netid,q->key);
        int ok=wok(b);explicit_bzero(b,sizeof b);if(!ok)return 0;
    }
    snprintf(b,sizeof b,"SELECT_NETWORK %d",netid);
    if(!wok(b))return 0;
    snprintf(ns.active,sizeof ns.active,"%s",q->ap.ssid);return 1;
}
static void net_action(WifiRequest *q){
    q->key[63]=q->ap.ssid[32]=0;
    if(q->op==W_ATTEMPTS||q->op==W_DELAY){
        if(q->op==W_ATTEMPTS)ns.single=!ns.single;else ns.slow=!ns.slow;
        char msg[80];strcpy(msg,ns.msg);publish(ns.phase,msg);return;
    }
    if(q->op==W_STOP){
        lease_stop();client_close();stopchild(&wpapid);
        ns.n=0;ns.active[0]=0;netphase=0;
        if(power_pid||!access("/dev/wmtWifi",F_OK))power_begin(0);
        else publish(N_OFF,"Off");
    }else if(power_pid||ns.phase==N_STOP||ns.phase==N_START){return;
    }else if(q->op==W_DISCONNECT){
        lease_stop();wok("DISCONNECT");wok("REMOVE_NETWORK all");ns.active[0]=0;netphase=0;
        publish(N_SELECT,"Disconnected");
    }else if(q->op==W_ENABLE||q->op==W_SCAN){
        netphase=0;enable_radio();
    }else if(q->op==W_JOIN){
        if(!join_ap(q)){netphase=0;publish(N_FAIL,"Network setup failed");return;}
        netphase=N_JOIN;deadline=nettime()+30;publish(N_JOIN,"Connecting");
    }
}
static int ip_addr(char *ip){
    int fd=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);if(fd<0)return 0;
    struct ifreq r={0};strcpy(r.ifr_name,"wlan0");
    int rc=ioctl(fd,SIOCGIFADDR,&r);close(fd);
    if(rc)return 0;
    struct sockaddr_in addr;memcpy(&addr,&r.ifr_addr,sizeof addr);
    return addr.sin_addr.s_addr&&inet_ntop(AF_INET,&addr.sin_addr,ip,32)!=NULL;
}
static void net_tick(void){
    if(power_pid||ns.phase==N_START||ns.phase==N_STOP){power_tick();return;}
    if(!netphase)return;
    char b[32768]={0};long now=nettime();
    if(netphase==N_SCAN){
        if(now<deadline)return;
        if(!wcmd("SCAN_RESULTS",b,sizeof b)){netphase=0;publish(N_FAIL,"Scan results");return;}
        scan_results(b);
        if(!ns.n&&tries++<3){deadline=now+2;return;}
        if(!ns.active[0]){netphase=0;publish(N_SELECT,ns.n?"Select":"No networks");return;}
        netphase=N_JOIN;deadline=now+25;publish(N_JOIN,"Checking");
    }
    if(!wcmd("STATUS",b,sizeof b)||!strstr(b,"wpa_state=COMPLETED")){
        if(netphase!=N_JOIN){lease_stop();netphase=N_JOIN;deadline=now+25;publish(N_JOIN,"Reconnecting");}
        else if(now>deadline){lease_stop();wok("DISCONNECT");wok("REMOVE_NETWORK all");ns.active[0]=0;netphase=0;publish(N_FAIL,"Association timeout");}
        return;
    }
    if(netphase==N_JOIN){
        if(!childrunning(&dhpid)){
            char *argv[]={"/system/bin/dhcpcd","-4","-B","-L","-f","/system/etc/dhcpcd.conf","-c","/system/bin/dns-hook","wlan0",NULL};
            dhpid=netexec(argv);
        }
        netphase=N_LEASE;deadline=now+30;publish(N_LEASE,"DHCP");
    }
    char ip[32];
    if(childrunning(&dhpid)&&ip_addr(ip)){
        if(netphase!=N_ON||strcmp(ns.ip,ip)){strcpy(ns.ip,ip);netphase=N_ON;publish(N_ON,"IPv4");}
    }else if(netphase==N_ON||now>deadline||!dhpid){
        lease_stop();netphase=0;publish(N_FAIL,"DHCP / drvlog");
    }
}
static void run_network(void){
    struct rlimit loglimit={1048576,1048576};setrlimit(RLIMIT_FSIZE,&loglimit);signal(SIGXFSZ,SIG_IGN);
    signal(SIGCHLD,SIG_DFL);signal(SIGPIPE,SIG_IGN);umask(077);
    int log=open("/run/wifi.log",O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW,0600);
    if(log<0)_exit(1);
    dup2(log,1);dup2(log,2);close(log);setvbuf(stdout,NULL,_IONBF,0);
    runtime_devices();
    mkdir("/etc",0755);chmod("/etc",0755);mkdir("/run/leases",0700);mkdir("/run/dhcpcd",0700);mkdir("/run/wpa",0700);
    if(mkfifo("/run/wifi.queue",0600)&&errno!=EEXIST)_exit(1);
    int fd=open("/run/wifi.queue",O_RDWR|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);if(fd<0)_exit(1);
    publish(N_OFF,"Off");
    for(;;){
        struct pollfd pf={fd,POLLIN,0};
        if(poll(&pf,1,700)>0){
            WifiRequest q={0};if(read(fd,&q,sizeof q)==sizeof q)net_action(&q);
            explicit_bzero(&q,sizeof q);
        }
        net_tick();
        struct stat st;if(!fstat(1,&st)&&st.st_size>262144){ftruncate(1,0);lseek(1,0,SEEK_SET);}
    }
}
