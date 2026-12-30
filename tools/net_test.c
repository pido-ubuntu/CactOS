#define main cact_main
#include "../src/init.c"
#undef main
#include <assert.h>
int main(void){
    char ssid[33];unsigned char b[]={3,1,7,0,4,'T','e','s','t'};
    assert(wssid(b,sizeof b,ssid)&&!strcmp(ssid,"Test"));
    for(size_t i=0;i<sizeof b;i++)assert(!wssid(b,i,ssid));
    WReq q={0},outer={0};q.h.nlmsg_len=outer.h.nlmsg_len=20;
    int freq=2412;
    wput(&q,NL80211_BSS_FREQUENCY,&freq,4);
    wput(&q,NL80211_BSS_INFORMATION_ELEMENTS,b,sizeof b);
    wput(&outer,NL80211_ATTR_BSS|NLA_F_NESTED,q.data,q.h.nlmsg_len-20);
    assert(wbss(outer.data,outer.h.nlmsg_len-20));
    int len=0;outer.data[0]=0;assert(!wattr(outer.data,outer.h.nlmsg_len-20,NL80211_ATTR_BSS,&len));
    for(int i=0;i<20000;i++){
        unsigned char r[128];int n=rand()%128;
        for(int j=0;j<n;j++)r[j]=rand();
        wattr(r,n,1,&len);wssid(r,n,ssid);
    }
    puts("PASS nl80211");
}
