#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <unistd.h>
int main(void){
 umask(022);
 const char *reason=getenv("reason"),*dev=getenv("interface");
 if(!dev||strcmp(dev,"wlan0")||!reason)return 0;
 if(!strcmp(reason,"DEPARTED")||!strcmp(reason,"STOP")||!strcmp(reason,"EXPIRE")||!strcmp(reason,"NOCARRIER")){
    unlink("/etc/resolv.conf");return 0;
 }
 char *list=getenv("new_domain_name_servers");
 if(!list)return 0;
 FILE *f=fopen("/etc/resolv.new","w");if(!f)return 1;
 int n=0;
 for(char *s=strtok(list," ");s&&n<3;s=strtok(NULL," ")){
    struct in_addr a;
    if(inet_pton(AF_INET,s,&a)==1){fprintf(f,"nameserver %s\n",s);n++;}
 }
 if(fclose(f)||!n){unlink("/etc/resolv.new");return 1;}
 return rename("/etc/resolv.new","/etc/resolv.conf")!=0;
}
