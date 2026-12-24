/* Confere o perfil do macOS do page-compile-worker: depois de
 * page_stream_restrict() o processo não abre arquivos, não cria socket nem
 * processo, mas ainda lê a entrada, escreve a saída e aloca memória. */
#include "../src/page_restrict.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/socket.h>
int main(void){
    if(page_stream_restrict()!=1){puts("restrict falhou");return 2;}
    int falhas=0;
    if(open("/etc/hosts",O_RDONLY)>=0){puts("abriu /etc/hosts");falhas++;}
    if(open("/tmp/assis-page-restrict",O_WRONLY|O_CREAT,0600)>=0){puts("criou arquivo");falhas++;}
    if(socket(AF_INET,SOCK_STREAM,0)>=0){puts("criou socket");falhas++;}
    pid_t p=fork();if(p==0)_exit(0);if(p>0){puts("criou processo");falhas++;}
    char *m=malloc(64*1024*1024);if(!m){puts("sem memória");falhas++;}else{memset(m,1,64*1024*1024);free(m);}
    char b[8];ssize_t n=read(0,b,sizeof(b));if(n!=3){puts("não leu a entrada");falhas++;}
    if(write(1,"ok\n",3)!=3)falhas++;
    return falhas?1:0;
}
