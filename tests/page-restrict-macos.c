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
#include <netinet/in.h>
#include <arpa/inet.h>
int main(void){
    if(page_stream_restrict()!=1){puts("restrict falhou");return 2;}
    int falhas=0;
    if(open("/etc/hosts",O_RDONLY)>=0){puts("abriu /etc/hosts");falhas++;}
    if(open("/tmp/assis-page-restrict",O_WRONLY|O_CREAT,0600)>=0){puts("criou arquivo");falhas++;}
    /* O perfil deixa criar um socket solto, mas nega bind/connect (rede).
     * No compilador, RLIMIT_NOFILE=3 impede até o socket solto. */
    int s=socket(AF_INET,SOCK_STREAM,0);
    if(s>=0){
        struct sockaddr_in a;memset(&a,0,sizeof(a));a.sin_len=sizeof(a);a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(0x7f000001);
        if(bind(s,(struct sockaddr*)&a,sizeof(a))==0){puts("bind permitido");falhas++;}
        a.sin_port=htons(22);
        if(connect(s,(struct sockaddr*)&a,sizeof(a))==0){puts("connect permitido");falhas++;}
        close(s);
    }
    pid_t p=fork();if(p==0)_exit(0);if(p>0){puts("criou processo");falhas++;}
    char *m=malloc(64*1024*1024);if(!m){puts("sem memória");falhas++;}else{memset(m,1,64*1024*1024);free(m);}
    char b[8];ssize_t n=read(0,b,sizeof(b));if(n!=3){puts("não leu a entrada");falhas++;}
    fflush(stdout);
    if(!falhas&&write(1,"ok\n",3)!=3)falhas++;
    return falhas?1:0;
}
