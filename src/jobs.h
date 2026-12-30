/* Offload terminal I/O and GPU probes. A sleeping worker cannot stall rendering. */
static pid_t job;
static int jobfd=-1,cancelling;
static time_t started_at;
static void cancel_job(void){
    if(job>0&&!cancelling){kill(job,SIGKILL);cancelling=1;addline("Cancel requested");}
}
static void collect_job(time_t now){
    if(job<=0)return;
    int status=0;
    pid_t r=waitpid(job,&status,WNOHANG);
    if(!r){if(now-started_at>40)cancel_job();return;}
    if(r<0&&errno==EINTR)return;
    char buf[256];lseek(jobfd,0,SEEK_SET);
    FILE *f=fdopen(jobfd,"r");
    if(f){
        while(fgets(buf,sizeof buf,f)){buf[strcspn(buf,"\r\n")]=0;addline(buf);}
        fclose(f);
    }else close(jobfd);
    if(r<0||WIFSIGNALED(status))addline(cancelling?"Cancelled":"Worker stopped");
    job=0;jobfd=-1;dirty=1;
}
static void launch_job(void){
    if(job){addline("Busy. Ctrl+C cancels.");return;}
    jobfd=open("/run/ui-job.tmp",O_CREAT|O_TRUNC|O_NOFOLLOW|O_RDWR|O_CLOEXEC,0600);
    if(jobfd<0){addline("No RAM file");return;}
    unlink("/run/ui-job.tmp");fflush(NULL);
    signal(SIGCHLD,SIG_DFL);
    struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);started_at=ts.tv_sec;cancelling=0;
    job=fork();
    if(!job){
        if(dup2(jobfd,1)<0||dup2(jobfd,2)<0)_exit(1);
        close(jobfd);
        command(edit);fflush(NULL);_exit(0);
    }
    if(job<0){close(jobfd);job=0;addline("Fork failed");return;}
    addline("Running... Ctrl+C to cancel");
}
