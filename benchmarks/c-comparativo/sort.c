#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
static int cmp(const void*a,const void*b){int64_t x=*(int64_t*)a,y=*(int64_t*)b;return (x>y)-(x<y);}
int main(void){int64_t *xs=malloc(8*1000000);uint64_t x=88172645463325252ULL;int64_t check=0;
for(int r=0;r<5;r++){for(int i=0;i<1000000;i++){x^=x<<13;x^=x>>7;x^=x<<17;xs[i]=(int64_t)(x>>20);}qsort(xs,1000000,8,cmp);check+=xs[0]+xs[500000]+xs[999999];}
printf("%lld\n",(long long)check);return 0;}
