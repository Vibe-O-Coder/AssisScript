#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
int main(void){ int64_t n=30000000; int64_t*s=malloc((n+1)*8); for(int64_t i=0;i<=n;i++)s[i]=1; s[0]=s[1]=0;
for(int64_t i=2;i*i<=n;i++) if(s[i]==1) for(int64_t j=i*i;j<=n;j+=i) s[j]=0; int64_t c=0; for(int64_t i=0;i<=n;i++)c+=s[i]; printf("%lld\n",(long long)c);}
