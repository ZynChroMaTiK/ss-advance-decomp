#include "ssa/level_progress.h"
#include <stdio.h>
#include <stdlib.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"level progress line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned best(const SsaLevelProgress *p,const uint8_t key[32],unsigned count,unsigned level,unsigned mode){
    return ssa_level_progress_best(ssa_level_progress_find(p,key,count),level,mode);
}
static void checksum(uint8_t *bytes,size_t n){ssa_serious_put(bytes+n-4,ssa_serious_checksum(bytes,n-4));}
int main(void){
    static SsaLevelProgress p,q,saved;uint8_t other[32]={42};static uint8_t bytes[SSA_LEVEL_PROGRESS_BYTES+1],copy[SSA_LEVEL_PROGRESS_BYTES];
    CHECK(!ssa_level_progress_find(&p,ssa_advance_progress_key,12));
    CHECK(!ssa_level_progress_best(NULL,0,0));
    CHECK(ssa_level_progress_complete(&p,ssa_advance_progress_key,12,0,0,1)==1);
    CHECK(best(&p,ssa_advance_progress_key,12,0,0)==2 && !best(&p,ssa_advance_progress_key,12,0,1));
    CHECK(ssa_level_progress_complete(&p,ssa_advance_progress_key,12,0,0,0)==0 && best(&p,ssa_advance_progress_key,12,0,0)==2);
    CHECK(ssa_level_progress_complete(&p,ssa_advance_progress_key,12,0,SSA_ENEMY_BALANCE_SE1,0)==1);
    CHECK(best(&p,ssa_advance_progress_key,12,0,1)==1 && best(&p,ssa_advance_progress_key,12,0,0)==2);
    for(unsigned revision=2;revision<=SSA_ENEMY_BALANCE_SE1;++revision)for(unsigned d=0;d<6;++d)
        for(unsigned level=0;level<12;++level){
            CHECK(ssa_level_progress_complete(&p,ssa_advance_progress_key,12,level,revision,d)>=0);
            CHECK(best(&p,ssa_advance_progress_key,12,level,1)>d);
        }
    CHECK(best(&p,ssa_advance_progress_key,12,0,0)==2 && best(&p,ssa_advance_progress_key,12,11,1)==6);
    CHECK(ssa_level_progress_complete(&p,other,16,15,0,2)==1 && best(&p,other,16,15,0)==3);
    CHECK(!ssa_level_progress_find(&p,other,12) && !best(&p,other,16,15,1));
    saved=p;
    CHECK(ssa_level_progress_complete(&p,other,17,0,0,0)==-1);
    CHECK(ssa_level_progress_complete(&p,other,16,16,0,0)==-1);
    CHECK(ssa_level_progress_complete(&p,other,16,0,0,3)==-1);
    CHECK(ssa_level_progress_complete(&p,other,16,0,SSA_ENEMY_BALANCE_SE1,6)==-1);
    CHECK(ssa_level_progress_complete(&p,other,16,0,SSA_ENEMY_BALANCE_LEGACY,0)==-1);
    CHECK(ssa_level_progress_complete(&p,other,16,0,SSA_ENEMY_BALANCE_SE1+1,0)==-1 && !memcmp(&p,&saved,sizeof p));
    size_t n=ssa_level_progress_encode(&p,bytes,sizeof bytes);CHECK(n==152 && !memcmp(bytes,"SSABEST1",8));
    CHECK(ssa_level_progress_decode(&q,bytes,n) && !memcmp(&q,&p,sizeof p));saved=q;
    CHECK(!ssa_level_progress_encode(&p,copy,n-1));
    for(size_t i=0;i<n;++i){bytes[i]^=1;CHECK(!ssa_level_progress_decode(&q,bytes,n) && !memcmp(&q,&saved,sizeof q));bytes[i]^=1;}
    CHECK(!ssa_level_progress_decode(&q,bytes,n-1) && !ssa_level_progress_decode(&q,bytes,n+1));
    memcpy(copy,bytes,n);copy[48]=4;checksum(copy,n);CHECK(!ssa_level_progress_decode(&q,copy,n)); /* Original value out of range. */
    memcpy(copy,bytes,n);copy[64]=7;checksum(copy,n);CHECK(!ssa_level_progress_decode(&q,copy,n));
    memcpy(copy,bytes,n);copy[60]=1;checksum(copy,n);CHECK(!ssa_level_progress_decode(&q,copy,n)); /* Unused level. */
    memcpy(copy,bytes,n);copy[44]=17;checksum(copy,n);CHECK(!ssa_level_progress_decode(&q,copy,n));
    memcpy(copy,bytes,n);memcpy(copy+80,copy+12,32);checksum(copy,n);CHECK(!ssa_level_progress_decode(&q,copy,n));
    memcpy(copy,bytes,n);memcpy(copy,"SSASER01",8);checksum(copy,n);CHECK(!ssa_level_progress_decode(&q,copy,n));
    CHECK(!memcmp(&q,&saved,sizeof q));
    p.records[0].best[0][0]=4;CHECK(!ssa_level_progress_encode(&p,bytes,sizeof bytes));p=saved;
    CHECK(ssa_level_progress_complete(&p,other,2,1,SSA_ENEMY_BALANCE_SE1,2)==1);
    CHECK(!ssa_level_progress_find(&p,other,16) && !best(&p,other,2,1,0) && best(&p,other,2,1,1)==3);
    memset(&p,0,sizeof p);
    for(unsigned i=0;i<SSA_LEVEL_RECORDS;++i){uint8_t key[32]={0};ssa_serious_put(key,i);CHECK(ssa_level_progress_complete(&p,key,16,i%16,0,i%3)==1);}
    n=ssa_level_progress_encode(&p,bytes,sizeof bytes);CHECK(n==SSA_LEVEL_PROGRESS_BYTES && ssa_level_progress_decode(&q,bytes,n) && !memcmp(&p,&q,sizeof p));
    other[0]=0;other[1]=1;CHECK(ssa_level_progress_complete(&p,other,1,0,0,0)==-1);
    memset(&p,0,sizeof p);n=ssa_level_progress_encode(&p,bytes,sizeof bytes);CHECK(n==16 && ssa_level_progress_decode(&q,bytes,n) && !q.count);
    printf("PASS level difficulty records: %u checks; independent modes, upgrades, campaign identity, strict codec and bounds\n",checks);return 0;
}
