#include <stdio.h>
#include <stdint.h>
int main(void){ int64_t count=0; for(int64_t y=0;y<600;y++) for(int64_t x=0;x<800;x++){ double cr=(double)x/400.0-1.5, ci=(double)y/300.0-1.0, zr=0,zi=0; int64_t k=0;
 while(k<200 && zr*zr+zi*zi<4.0){ double t=zr*zr-zi*zi+cr; zi=2.0*zr*zi+ci; zr=t; k++;} count+=k;} printf("%lld\n",(long long)count);}
