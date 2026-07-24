#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
    if(argc != 2){
        fprintf(2, "Usage: sixfive file\n");
        exit(1);
    }

    int fd = open(argv[1], O_RDONLY);
    if(fd < 0){
        fprintf(2, "sixfive: cannot open %s\n", argv[1]);
        exit(1);
    }

    char c;
    int num = 0;
    int in_num = 0;
    int prev_sep = 1;   // 文件开始视为分隔符

    while(read(fd, &c, 1) == 1){

        if(c >= '0' && c <= '9'){

            if(prev_sep && !in_num){
                // 一个新的合法数字开始
                in_num = 1;
                num = c - '0';
            }
            else if(in_num){
                // 数字继续
                num = num * 10 + c - '0';
            }
            else{
                // 前面不是分隔符，例如 abc123
            }

            prev_sep = 0;
        }
        else if(strchr(" -\r\t\n./,", c)){

            if(in_num){
                if(num % 5 == 0 || num % 6 == 0)
                    printf("%d\n", num);

                num = 0;
                in_num = 0;
            }

            prev_sep = 1;
        }
        else{
            // 普通字符，例如字母
            in_num = 0;
            num = 0;
            prev_sep = 0;
        }
    }

    // 文件结束也算分隔符
    if(in_num){
        if(num % 5 == 0 || num % 6 == 0)
            printf("%d\n", num);
    }

    close(fd);
    exit(0);
}