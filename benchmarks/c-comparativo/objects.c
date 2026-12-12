#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
typedef struct {int64_t x,y;} P; typedef struct {int64_t sum;} Acc;
static void add(Acc*a,P p){a->sum+=p.x*p.y;}
int main(void){ Acc*a=malloc(sizeof *a); a->sum=0; for(int64_t i=0;i<100000000;i++) add(a,(P){i&255,3}); printf("%lld\n",(long long)a->sum); free(a);}
