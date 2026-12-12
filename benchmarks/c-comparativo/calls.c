#include <stdio.h>
#include <stdint.h>
static int64_t mix(int64_t a,int64_t b){return (a*31+b)&65535;}
int main(void){ int64_t h=0; for(int64_t i=0;i<200000000;i++) h=mix(h,i); printf("%lld\n",(long long)h);}
