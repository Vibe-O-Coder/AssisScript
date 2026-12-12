#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
/* open addressing, splitmix hash: comparable to a decent HashMap<int,int> */
static uint64_t h64(uint64_t x){x^=x>>33;x*=0xff51afd7ed558ccdULL;x^=x>>33;return x;}
int main(void){ size_t cap=1<<21; int64_t*k=malloc(cap*8),*v=malloc(cap*8); char*u=calloc(cap,1);
for(int64_t i=0;i<1000000;i++){size_t p=h64(i)&(cap-1);while(u[p]&&k[p]!=i)p=(p+1)&(cap-1);u[p]=1;k[p]=i;v[p]=i*2;}
int64_t t=0; for(int r=0;r<20;r++) for(int64_t i=0;i<1000000;i++){size_t p=h64(i)&(cap-1);while(k[p]!=i)p=(p+1)&(cap-1);t+=v[p];}
printf("%lld\n",(long long)t);}
