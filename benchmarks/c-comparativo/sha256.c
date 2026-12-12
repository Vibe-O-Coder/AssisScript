#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
static const uint32_t K[64]={0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
#define R(x,n) (((x)>>(n))|((x)<<(32-(n))))
static uint32_t h[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
static void comp(const uint8_t*b){uint32_t w[64];for(int t=0;t<16;t++)w[t]=(uint32_t)b[4*t]<<24|(uint32_t)b[4*t+1]<<16|(uint32_t)b[4*t+2]<<8|b[4*t+3];
for(int t=16;t<64;t++){uint32_t x=w[t-15],y=w[t-2];w[t]=w[t-16]+(R(x,7)^R(x,18)^(x>>3))+w[t-7]+(R(y,17)^R(y,19)^(y>>10));}
uint32_t a=h[0],bb=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
for(int t=0;t<64;t++){uint32_t t1=hh+(R(e,6)^R(e,11)^R(e,25))+((e&f)^(~e&g))+K[t]+w[t];uint32_t t2=(R(a,2)^R(a,13)^R(a,22))+((a&bb)^(a&c)^(bb&c));hh=g;g=f;f=e;e=d+t1;d=c;c=bb;bb=a;a=t1+t2;}
h[0]+=a;h[1]+=bb;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=hh;}
int main(void){size_t n=1048576;uint8_t*d=malloc(n);for(size_t i=0;i<n;i++)d[i]=(uint8_t)(i*31&255);
uint64_t total=0;for(int r=0;r<32;r++){for(size_t i=0;i<n;i+=64)comp(d+i);total+=n;}
uint8_t b[64]={0x80};uint64_t bits=total*8;for(int k=0;k<8;k++)b[56+k]=bits>>(56-8*k);comp(b);
for(int i=0;i<8;i++)printf("%08x",h[i]);printf("\n");return 0;}
