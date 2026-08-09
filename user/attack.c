#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"
#include "kernel/riscv.h"

int
main(int argc, char *argv[])
{
  // Your code here.
  char* p=sbrk(PGSIZE*8);
  char secert_string[32];
  int num=0;
  for(int i=0;i<PGSIZE*8;i++)
  {
    if((p[i]>='a'&&p[i]<='z')||(p[i]>='A'&&p[i]<='Z')||(p[i]>='0'&&p[i]<='9'))
    {
      secert_string[num++]=p[i];
    }
    else
    {
      if(num>=5)
      {
        secert_string[num]=0;
        fprintf(1,"%s\n",secert_string);
        num=0;
      }
      else
      {
        num=0;
      }
    }
  }
  exit(1);
}
