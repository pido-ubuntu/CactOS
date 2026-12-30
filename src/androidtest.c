typedef void *P;
extern int __system_property_get(const char*,char*);
extern int __android_log_write(int,const char*,const char*);
extern int strcmp(const char*,const char*);
extern void __libc_init(P,P,int (*)(int,char**,char**),P) __attribute__((noreturn));
static int test(int argc,char **argv,char **env){
    (void)argc;(void)argv;(void)env;
    char b[92];
    if(__system_property_get("ro.product.device",b)!=6||strcmp(b,"cactus"))return 2;
    if(__android_log_write(4,"build",b)!=1)return 3;
    if(__system_property_get("ro.product.cpu.abi",b)!=9||strcmp(b,"arm64-v8a"))return 4;
    if(__android_log_write(4,"abi",b)!=1)return 5;
    if(__system_property_get("cactos.absent",b)||*b)return 6;
    return __android_log_write(4,"compat","Bionic properties + log OK")==1?0:7;
}
#ifndef CACT_MOCK
__attribute__((used,noreturn)) void start_c(P stack){
    static P ctors[8]={0};
    __libc_init(stack,0,test,ctors);
}
__asm__(".text\n.global _start\n_start:\nmov x0,sp\nb start_c\n");
#endif
