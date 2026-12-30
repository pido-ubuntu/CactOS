/* Generic Netlink nl80211. No credentials, packet capture or association. */
typedef struct {struct nlmsghdr h;struct genlmsghdr g;unsigned char data[128];} WReq;
static void wput(WReq*r,unsigned type,const void*value,size_t len){
    struct nlattr*a=(void*)((char*)r+r->h.nlmsg_len);
    a->nla_type=type;a->nla_len=NLA_HDRLEN+len;
    memcpy((char*)a+NLA_HDRLEN,value,len);r->h.nlmsg_len+=NLA_ALIGN(a->nla_len);
}
static const unsigned char*wattr(const unsigned char*p,int size,int type,int*len){
    while(size>=4){
        uint16_t u[2];memcpy(u,p,4);
        if(u[0]<4||u[0]>size)return NULL;
        if((u[1]&NLA_TYPE_MASK)==type){*len=u[0]-4;return p+4;}
        int step=NLA_ALIGN(u[0]);if(step>size)return NULL;
        p+=step;size-=step;
    }
    return NULL;
}
static int wssid(const unsigned char*p,int n,char out[33]){
    while(n>=2){
        int l=p[1];if(l>n-2)return 0;
        if(!p[0]&&l&&l<=32){
            for(int i=0;i<l;i++)out[i]=p[2+i]>=32&&p[2+i]<127?p[2+i]:'?';
            out[l]=0;return 1;
        }
        p+=l+2;n-=l+2;
    }
    return 0;
}
static int wbss(const unsigned char*p,int n){
    int size=0,l=0;const unsigned char*b=wattr(p,n,NL80211_ATTR_BSS,&size);if(!b)return 0;
    const unsigned char*ie=wattr(b,size,NL80211_BSS_INFORMATION_ELEMENTS,&l);
    char ssid[33];if(!ie||!wssid(ie,l,ssid))return 0;
    unsigned freq=0;const unsigned char*f=wattr(b,size,NL80211_BSS_FREQUENCY,&l);
    if(f&&l==4)memcpy(&freq,f,4);
    printf("%4u MHz  %s\n",freq,ssid);return 1;
}
static int wquery(int fd,int family,int idx,int op){
    WReq q={0};q.h.nlmsg_type=family;q.h.nlmsg_len=NLMSG_HDRLEN+GENL_HDRLEN;
    q.h.nlmsg_seq=100+op;q.h.nlmsg_flags=NLM_F_REQUEST|(op==2?NLM_F_DUMP:op?NLM_F_ACK:0);
    q.g.cmd=op==0?CTRL_CMD_GETFAMILY:op==1?NL80211_CMD_TRIGGER_SCAN:NL80211_CMD_GET_SCAN;q.g.version=1;
    if(!op)wput(&q,CTRL_ATTR_FAMILY_NAME,"nl80211",8);
    else{
        wput(&q,NL80211_ATTR_IFINDEX,&idx,4);
        if(op==1){struct nlattr wild={.nla_len=4,.nla_type=1};wput(&q,NL80211_ATTR_SCAN_SSIDS|NLA_F_NESTED,&wild,4);}
    }
    struct sockaddr_nl peer={.nl_family=AF_NETLINK};
    if(sendto(fd,&q,q.h.nlmsg_len,0,(void*)&peer,sizeof peer)<0)return -errno;
    int count=0;
    for(int i=0;i<128;i++){
        _Alignas(8) unsigned char buf[32768];socklen_t sl=sizeof peer;
        int n=recvfrom(fd,buf,sizeof buf,MSG_TRUNC,(void*)&peer,&sl);
        if(n<0)return -errno;
        if(n>(int)sizeof buf||peer.nl_pid)return -EPROTO;
        for(struct nlmsghdr*h=(void*)buf;NLMSG_OK(h,(unsigned)n);h=NLMSG_NEXT(h,n)){
            if(h->nlmsg_seq!=q.h.nlmsg_seq)continue;
            if(h->nlmsg_type==NLMSG_DONE)return count;
            if(h->nlmsg_type==NLMSG_ERROR){
                int err;if(h->nlmsg_len<NLMSG_LENGTH(4))return -EPROTO;
                memcpy(&err,NLMSG_DATA(h),4);return err;
            }
            if(h->nlmsg_len<NLMSG_LENGTH(GENL_HDRLEN))continue;
            unsigned char*p=(unsigned char*)NLMSG_DATA(h)+GENL_HDRLEN;
            int len=h->nlmsg_len-NLMSG_LENGTH(GENL_HDRLEN);
            if(!op){
                int l;const unsigned char*f=wattr(p,len,CTRL_ATTR_FAMILY_ID,&l);
                uint16_t id;if(!f||l!=2)return -EPROTO;
                memcpy(&id,f,2);return id;
            }
            if(op==2&&count<64)count+=wbss(p,len);
        }
    }
    return -ETIMEDOUT;
}
static void wscan(void){
    if(!standalone)return;
    int s=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);if(s<0){perror("socket");return;}
    struct ifreq r={0};strcpy(r.ifr_name,"wlan0");
    if(ioctl(s,SIOCGIFINDEX,&r)<0){puts("wlan0 absent. Check drivers and vendor modules.");close(s);return;}
    int idx=r.ifr_ifindex;
    if(ioctl(s,SIOCGIFFLAGS,&r)<0){perror("flags");close(s);return;}
    short saved=r.ifr_flags;
    if(!(saved&IFF_UP)){r.ifr_flags|=IFF_UP;if(ioctl(s,SIOCSIFFLAGS,&r)<0){perror("wlan0 up");close(s);return;}}
    int fd=socket(AF_NETLINK,SOCK_RAW|SOCK_CLOEXEC,NETLINK_GENERIC);
    struct timeval t={3,0};
    if(fd<0||setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof t))perror("netlink");
    else{
        int id=wquery(fd,GENL_ID_CTRL,idx,0);
        int rc=id>0?wquery(fd,id,idx,1):id;
        if(!rc&&id>0){sleep(4);puts("Scan cache (may contain earlier results)");rc=wquery(fd,id,idx,2);}
        if(rc<0)printf("nl80211: %s\n",strerror(-rc));else printf("Networks: %d\n",rc);
    }
    if(fd>=0)close(fd);
    if(!(saved&IFF_UP)){r.ifr_flags=saved;if(ioctl(s,SIOCSIFFLAGS,&r)<0)perror("restore flags");}
    close(s);
}
