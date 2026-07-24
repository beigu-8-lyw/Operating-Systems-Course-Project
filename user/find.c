#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"
#include "kernel/fcntl.h"
#include "kernel/param.h"
void run_exec(char* filename,int argc,char* argv[])
{
    int pid;
    pid=fork();
    if(pid<0)
    {
        fprintf(2,"fork error\n");
        return;
    }
    if(pid==0)
    {
        char* args[MAXARG];
        int i;
        for(i=4;i<argc;i++)
        {
            args[i-4]=argv[i];
        }
        args[i-4]=filename;
        args[i-3]=0;
        exec(args[0],args);
        fprintf(2,"exec failed\n");
        exit(1);
    }
    else
    {
        wait(0);
    }
}
void find(char* path,char* name,int argc, char *argv[],int cmd_type)//1搜索，2
{   
    int fd;
    char buf[512];
    struct stat st;
    struct dirent de;
    if((fd = open(path, O_RDONLY)) < 0)
        return;
    if(fstat(fd, &st) < 0)
    {
        close(fd);
        return;
    }
    if(st.type!=T_DIR)
    {
        close(fd);
        return;
    }
    while(read(fd,&de,sizeof(de))==sizeof(de))
    {
        if(de.inum==0)
            continue;
        if(strcmp(de.name,".")==0||strcmp(de.name,"..")==0)
            continue;
        strcpy(buf,path);
        char* p=buf+strlen(buf);
        *p++='/';
        memmove(p,de.name,DIRSIZ);
        p[DIRSIZ]='\0';
        if(stat(buf,&st)<0)
            continue;
        if(st.type==T_DIR)
        {
            find(buf,name,argc,argv,cmd_type);
            continue;
        }
        if(st.type==T_FILE)
        {
            if(strcmp(de.name,name)==0)
            {
                if(cmd_type==0)
                {
                    printf("%s\n",buf);
                    continue;
                }
                if(cmd_type==1)
                {
                    run_exec(buf,argc,argv);
                }

            }
                
        }
    }
    close(fd);
}
int main(int argc, char *argv[])
{
    int exec_mode=0;
    if(argc>3&&strcmp(argv[3],"-exec")==0)
    {
        exec_mode=1;
        find(argv[1],argv[2],argc,argv,exec_mode);
    }
    if(argc==3)
        find(argv[1],argv[2],argc,argv,exec_mode);
    exit(0);
}

