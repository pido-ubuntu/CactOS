#define MAX_AP 36
typedef struct {char ssid[33];int security,rssi;} AccessPoint;
typedef struct {int phase,n,single,slow,chip;char msg[80],ip[32],active[33];AccessPoint ap[MAX_AP];} WifiState;
typedef struct {int op;AccessPoint ap;char key[64];} WifiRequest;
enum {N_OFF,N_START,N_SCAN,N_SELECT,N_JOIN,N_LEASE,N_ON,N_FAIL,N_STOP};
enum {W_ENABLE=1,W_STOP,W_SCAN,W_JOIN,W_DISCONNECT,W_ATTEMPTS,W_DELAY};
static int net_request(int op,AccessPoint *ap,const char *key){
    WifiRequest q={.op=op};
    if(ap)q.ap=*ap;
    if(key&&op==W_JOIN)snprintf(q.key,sizeof q.key,"%s",key);
    int f=open("/run/wifi.queue",O_WRONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);
    if(f<0){explicit_bzero(&q,sizeof q);return -1;}
    int ok=write(f,&q,sizeof q)==sizeof q;
    close(f);explicit_bzero(&q,sizeof q);return ok?0:-1;
}
static int net_read(WifiState *v){
    int f=open("/run/wifi.state",O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    if(f<0)return 0;
    WifiState a;
    int ok=read(f,&a,sizeof a)==sizeof a&&a.n>=0&&a.n<=MAX_AP;
    close(f);if(ok)*v=a;return ok;
}
