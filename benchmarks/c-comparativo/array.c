#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
int main(void){ size_t cap=4,n=0; int64_t*v=malloc(cap*8); for(int64_t i=0;i<10000000;i++){ if(n==cap){cap*=2;v=realloc(v,cap*8);} v[n++]=i;}
 int64_t t=0; for(int r=0;r<10;r++) for(size_t i=0;i<n;i++) t+=v[i]; printf("%lld\n",(long long)t); free(v);}
