#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
int main(void){ int64_t n=700; double*a=malloc(n*n*8),*b=malloc(n*n*8),*c=malloc(n*n*8);
for(int64_t i=0;i<n*n;i++){a[i]=(double)(i%7)*0.5;b[i]=(double)(i%5)*0.25;c[i]=0;}
for(int64_t i=0;i<n;i++)for(int64_t k=0;k<n;k++){double aik=a[i*n+k];for(int64_t j=0;j<n;j++)c[i*n+j]=c[i*n+j]+aik*b[k*n+j];}
double s=0;for(int64_t i=0;i<n*n;i++)s+=c[i]; printf("%lld\n",(long long)s);}
