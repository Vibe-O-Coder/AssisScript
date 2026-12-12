#include <stdio.h>
#include <stdint.h>
int main(void){ volatile int64_t lim=500000000; int64_t t=0; for(int64_t i=0;i<lim;i++) t+=(i*8+7)&1023; printf("%lld\n",(long long)t);}
