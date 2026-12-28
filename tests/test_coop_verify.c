#include "ssa/coop_verify.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"verify line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned rounds,peers,messages,malformed,echoes,deadlines,guards;
typedef struct Team {SsaCoopVerify *s[16];uint8_t d[16][32];unsigned n;uint32_t gen,tick;} Team;
static void init(Team *t,unsigned n,uint32_t gen,uint32_t tick){
    memset(t,0,sizeof *t);t->n=n;t->gen=gen;t->tick=tick;
    for(unsigned i=0;i<n;++i){t->s[i]=ssa_coop_verify_open(n,i,gen,tick,1000);CHECK(t->s[i]);
        for(unsigned j=0;j<32;++j)t->d[i][j]=(uint8_t)(j*17+tick);}
}
static void close_team(Team *t){for(unsigned i=0;i<t->n;++i)ssa_coop_verify_close(t->s[i]);}
static void submit(Team *t,unsigned i){uint8_t copy[32];memcpy(copy,t->d[i],32);
    CHECK(ssa_coop_verify_submit(t->s[i],copy)==1);memset(copy,0,32);
    CHECK(ssa_coop_verify_submit(t->s[i],copy)==0);}
static size_t peek(SsaCoopVerify *s,unsigned peer,uint8_t *p,unsigned kind){
    uint8_t copy[SSA_COOP_VERIFY_MESSAGE];size_t n=99,m=88;
    CHECK(ssa_coop_verify_outgoing(s,peer,p,SSA_COOP_VERIFY_MESSAGE,&n)==1 && p[16]==kind);
    CHECK(ssa_coop_verify_outgoing(s,peer,copy,sizeof copy,&m)==1 && n==m && !memcmp(p,copy,n));
    CHECK(!memcmp(p,"SSACHS01",8) && !p[19]);
    SsaCoopVerifyInfo i=ssa_coop_verify_info(s);
    for(unsigned j=0;j<4;++j){CHECK(p[8+j]==(uint8_t)(i.generation>>(8*j)));CHECK(p[12+j]==(uint8_t)(i.tick>>(8*j)));}
    CHECK(p[17]==i.players && p[18]==i.local);return n;
}
static void send(Team *t,unsigned from,unsigned to,unsigned kind){uint8_t p[SSA_COOP_VERIFY_MESSAGE];size_t n=peek(t->s[from],to,p,kind);
    CHECK(ssa_coop_verify_sent(t->s[from],to)==1 && ssa_coop_verify_sent(t->s[from],to)==-1);
    CHECK(ssa_coop_verify_receive(t->s[to],from,p,n)==1);memset(p,0,sizeof p);++messages;
}
static void unavailable(SsaCoopVerify *s,unsigned to){uint8_t p[SSA_COOP_VERIFY_MESSAGE],copy[SSA_COOP_VERIFY_MESSAGE];memset(p,0xaa,sizeof p);memcpy(copy,p,sizeof p);size_t n=123;
    CHECK(ssa_coop_verify_outgoing(s,to,p,sizeof p,&n)==0 && n==123 && !memcmp(p,copy,sizeof p));}
static void run(unsigned n,uint32_t gen,uint32_t tick,unsigned changed,unsigned bit,unsigned pattern){Team t;init(&t,n,gen,tick);
    if(pattern==1)t.d[changed][bit/8]^=(uint8_t)(1u<<(bit%8));
    else if(pattern==2)for(unsigned i=1;i<n;++i)t.d[i][i%32]^=(uint8_t)i;
    else if(pattern==3)memset(t.d,0,sizeof t.d);
    else if(pattern==4)memset(t.d,255,sizeof t.d);
    unsigned mask=0,first=SSA_MAX_PLAYERS;
    for(unsigned i=1;i<n;++i)if(memcmp(t.d[0],t.d[i],32)){mask|=1u<<i;if(first==SSA_MAX_PLAYERS)first=i;}
    for(unsigned i=n-1;i;--i){submit(&t,i);send(&t,i,0,1);}
    unavailable(t.s[0],1);CHECK(ssa_coop_verify_poll(t.s[0],1001)==0);submit(&t,0);
    CHECK(ssa_coop_verify_info(t.s[0]).mismatches==mask);
    for(unsigned i=n-1;i;--i){send(&t,0,i,2);CHECK(ssa_coop_verify_info(t.s[i]).state==SSA_COOP_VERIFY_CONFIRMING);
        send(&t,i,0,3);CHECK(ssa_coop_verify_poll(t.s[i],1001)==0);
        if(i>1)unavailable(t.s[0],i);}
    CHECK(ssa_coop_verify_info(t.s[0]).state==SSA_COOP_VERIFY_RELEASING);
    for(unsigned i=n-1;i;--i){send(&t,0,i,4);if(i>1)CHECK(ssa_coop_verify_poll(t.s[0],1002)==0);}
    for(unsigned i=0;i<n;++i){uint8_t out[16][32];memset(out,0xee,sizeof out);SsaCoopVerifyInfo info=ssa_coop_verify_info(t.s[i]);
        CHECK(ssa_coop_verify_poll(t.s[i],31000)==1 && !info.failure && info.state==(unsigned)(mask?SSA_COOP_VERIFY_DIVERGED:SSA_COOP_VERIFY_MATCHED));
        CHECK(info.generation==gen && info.tick==tick && info.received==(1u<<n)-1 && info.mismatches==mask && info.first_mismatch==first);
        if(mask)CHECK(!memcmp(info.expected,t.d[0],32) && !memcmp(info.actual,t.d[first],32));
        CHECK(ssa_coop_verify_result(t.s[i],out,n)==1 && !memcmp(out,t.d,32*n));
        CHECK(ssa_coop_verify_submit(t.s[i],t.d[i])==-1 && ssa_coop_verify_receive(t.s[i],i?0:1,NULL,0)==-1);
        ssa_coop_verify_fail(t.s[i]);CHECK(ssa_coop_verify_info(t.s[i]).state==info.state);++peers;
    }close_team(&t);++rounds;
}
/* Establish the receiver immediately before one of the four valid messages. */
static size_t fixture(Team *t,unsigned kind,uint8_t *p){init(t,3,0x12345678,0x90abcdef);
    for(unsigned i=1;i<3;++i)submit(t,i);
    if(kind==1)return peek(t->s[1],0,p,1);
    send(t,1,0,1);send(t,2,0,1);submit(t,0);
    if(kind==2)return peek(t->s[0],1,p,2);
    send(t,0,1,2);send(t,0,2,2);
    if(kind==3)return peek(t->s[1],0,p,3);
    send(t,1,0,3);send(t,2,0,3);return peek(t->s[0],1,p,4);
}
static void reject(SsaCoopVerify *s,unsigned source,const void *p,size_t n){
    SsaCoopVerifyInfo before=ssa_coop_verify_info(s);uint8_t old[16][32],out[16][32];memset(old,0x5a,sizeof old);memcpy(out,old,sizeof out);
    int had=ssa_coop_verify_result(s,old,before.players);CHECK(had>=0);
    CHECK(ssa_coop_verify_receive(s,source,p,n)==-1);SsaCoopVerifyInfo after=ssa_coop_verify_info(s);
    CHECK(after.state==SSA_COOP_VERIFY_FAILED && after.failure==SSA_COOP_VERIFY_PROTOCOL && before.received==after.received && before.mismatches==after.mismatches);
    CHECK(before.generation==after.generation && before.tick==after.tick && !memcmp(before.expected,after.expected,32) && !memcmp(before.actual,after.actual,32));
    CHECK(ssa_coop_verify_result(s,out,before.players)==had && !memcmp(old,out,sizeof old));
    ssa_coop_verify_fail(s);CHECK(ssa_coop_verify_poll(s,0)==-1 && ssa_coop_verify_info(s).failure==SSA_COOP_VERIFY_PROTOCOL);++malformed;
}
static void invalid_packets(void){
    for(unsigned kind=1;kind<=4;++kind){unsigned to=(kind==1 || kind==3)?0:1,from=to?0:1;
        for(unsigned length=0;length<=SSA_COOP_VERIFY_MESSAGE+1;++length){Team t;uint8_t p[SSA_COOP_VERIFY_MESSAGE+1]={0};size_t n=fixture(&t,kind,p);
            if(length!=n)reject(t.s[to],from,p,length);
            close_team(&t);}
        for(unsigned byte=0;byte<20;++byte)for(unsigned bit=0;bit<8;++bit){Team t;uint8_t p[SSA_COOP_VERIFY_MESSAGE];size_t n=fixture(&t,kind,p);
            p[byte]^=(uint8_t)(1u<<bit);reject(t.s[to],from,p,n);close_team(&t);}
        for(unsigned source=0;source<18;++source){Team t;uint8_t p[SSA_COOP_VERIFY_MESSAGE];size_t n=fixture(&t,kind,p);
            if(source!=from)reject(t.s[to],source,p,n);
            close_team(&t);}
        {Team t;uint8_t p[SSA_COOP_VERIFY_MESSAGE];size_t n=fixture(&t,kind,p);reject(t.s[to],from,NULL,n);close_team(&t);}
        if(kind!=4){Team t;uint8_t p[SSA_COOP_VERIFY_MESSAGE];size_t n=fixture(&t,kind,p);
            CHECK(ssa_coop_verify_receive(t.s[to],from,p,n)==1);reject(t.s[to],from,p,n);close_team(&t);}
    }
    /* An own-echo error in the last row must not publish earlier table rows. */
    for(unsigned slot=1;slot<16;++slot)for(unsigned bit=0;bit<256;++bit){Team t;init(&t,16,1,7);uint8_t p[SSA_COOP_VERIFY_MESSAGE];
        for(unsigned i=1;i<16;++i){submit(&t,i);send(&t,i,0,1);}submit(&t,0);
        size_t n=peek(t.s[0],slot,p,2);p[20+32*slot+bit/8]^=(uint8_t)(1u<<(bit%8));
        reject(t.s[slot],0,p,n);close_team(&t);++echoes;
    }
    /* Neither a result before report queuing nor an early acknowledgement/release. */
    for(unsigned kind=2;kind<=4;++kind){Team t;uint8_t p[SSA_COOP_VERIFY_MESSAGE];size_t n=fixture(&t,kind,p);Team early;init(&early,3,t.gen,t.tick);
        submit(&early,0);submit(&early,1);reject(early.s[kind==3?0:1],kind==3?1:0,p,n);close_team(&t);close_team(&early);}
}
static void clock_tests(void){
    for(unsigned kind=1;kind<=4;++kind)for(unsigned local=0;local<3;++local)for(unsigned clock=0;clock<2;++clock){Team t;uint8_t p[SSA_COOP_VERIFY_MESSAGE];(void)fixture(&t,kind,p);
        SsaCoopVerify *s=t.s[local];CHECK(ssa_coop_verify_poll(s,30999)==0);
        CHECK(ssa_coop_verify_poll(s,clock?30998:31000)==-1);SsaCoopVerifyInfo info=ssa_coop_verify_info(s);
        CHECK(info.failure==(unsigned)(clock?SSA_COOP_VERIFY_CLOCK:SSA_COOP_VERIFY_STALLED));ssa_coop_verify_fail(s);
        CHECK(ssa_coop_verify_info(s).failure==info.failure && ssa_coop_verify_submit(s,t.d[local])==-1);close_team(&t);++deadlines;
    }
    /* Traffic just before the deadline cannot extend it. */
    Team t;init(&t,2,1,0);CHECK(ssa_coop_verify_poll(t.s[0],30999)==0);submit(&t,1);send(&t,1,0,1);submit(&t,0);
    CHECK(ssa_coop_verify_poll(t.s[0],31000)==-1 && ssa_coop_verify_info(t.s[0]).failure==SSA_COOP_VERIFY_STALLED);close_team(&t);++deadlines;
    SsaCoopVerify *s=ssa_coop_verify_open(2,0,1,UINT32_MAX,UINT64_MAX-10);CHECK(s && ssa_coop_verify_poll(s,UINT64_MAX)==0);
    CHECK(ssa_coop_verify_poll(s,0)==-1 && ssa_coop_verify_info(s).failure==SSA_COOP_VERIFY_CLOCK);ssa_coop_verify_close(s);++deadlines;
}
static void local_guards(void){
    CHECK(!ssa_coop_verify_open(0,0,1,0,0) && !ssa_coop_verify_open(17,0,1,0,0) && !ssa_coop_verify_open(2,2,1,0,0) && !ssa_coop_verify_open(2,0,0,0,0));
    CHECK(ssa_coop_verify_info(NULL).failure==SSA_COOP_VERIFY_LOCAL && ssa_coop_verify_poll(NULL,0)==-1);
    CHECK(ssa_coop_verify_submit(NULL,NULL)==-1 && ssa_coop_verify_sent(NULL,0)==-1 && ssa_coop_verify_receive(NULL,0,NULL,0)==-1);
    ssa_coop_verify_close(NULL);ssa_coop_verify_fail(NULL);
    for(unsigned kind=1;kind<=4;++kind){Team t;uint8_t p[SSA_COOP_VERIFY_MESSAGE];size_t size=fixture(&t,kind,p);unsigned from=(kind==1 || kind==3)?1:0,to=from?0:1;
        for(size_t cap=0;cap<size;++cap){uint8_t out[SSA_COOP_VERIFY_MESSAGE],copy[SSA_COOP_VERIFY_MESSAGE];memset(out,0xb3,sizeof out);memcpy(copy,out,sizeof out);size_t n=987;
            CHECK(ssa_coop_verify_outgoing(t.s[from],to,out,cap,&n)==-1 && n==987 && !memcmp(out,copy,sizeof out));++guards;}
        CHECK(ssa_coop_verify_submit(t.s[from],NULL)==-1);
        CHECK(ssa_coop_verify_outgoing(t.s[from],to,NULL,sizeof p,&size)==-1 && ssa_coop_verify_outgoing(t.s[from],to,p,sizeof p,NULL)==-1);
        CHECK(ssa_coop_verify_sent(t.s[from],from)==-1 && ssa_coop_verify_outgoing(t.s[from],17,p,sizeof p,&size)==-1);
        uint8_t result[16][32],copy[16][32];memset(result,0xce,sizeof result);memcpy(copy,result,sizeof result);
        CHECK(ssa_coop_verify_result(t.s[from],result,2)==-1 && !memcmp(result,copy,sizeof result));
        CHECK(!ssa_coop_verify_info(t.s[from]).failure);ssa_coop_verify_fail(t.s[from]);
        CHECK(ssa_coop_verify_info(t.s[from]).failure==SSA_COOP_VERIFY_LOCAL && ssa_coop_verify_poll(t.s[from],0)==-1);
        close_team(&t);
    }
}
static void retained_diagnosis(void){
    for(unsigned reason=0;reason<3;++reason){Team t;init(&t,4,5,9);t.d[2][31]^=0x80;
        for(unsigned i=1;i<4;++i){submit(&t,i);send(&t,i,0,1);}submit(&t,0);
        send(&t,0,1,2);
        for(unsigned local=0;local<2;++local){SsaCoopVerifyInfo before=ssa_coop_verify_info(t.s[local]);CHECK(before.mismatches==4 && before.first_mismatch==2);
            if(!reason)CHECK(ssa_coop_verify_poll(t.s[local],31000)==-1);
            else if(reason==1)CHECK(ssa_coop_verify_receive(t.s[local],local?0:1,NULL,0)==-1);
            else ssa_coop_verify_fail(t.s[local]);
            SsaCoopVerifyInfo after=ssa_coop_verify_info(t.s[local]);uint8_t out[16][32];
            CHECK(after.state==SSA_COOP_VERIFY_FAILED && after.mismatches==4 && after.first_mismatch==2 && !memcmp(before.expected,after.expected,32) && !memcmp(before.actual,after.actual,32));
            CHECK(ssa_coop_verify_result(t.s[local],out,4)==1 && !memcmp(out,t.d,128));++guards;
        }close_team(&t);
    }
}
int main(void){
    local_guards();invalid_packets();clock_tests();retained_diagnosis();
    for(unsigned tick=0;tick<120;++tick){uint8_t digest[32]={0},out[1][32];digest[0]=(uint8_t)tick;
        SsaCoopVerify *solo=ssa_coop_verify_open(1,0,1,tick,1000);CHECK(solo);
        CHECK(ssa_coop_verify_poll(solo,1001)==0 && ssa_coop_verify_submit(solo,digest)==1);
        CHECK(ssa_coop_verify_info(solo).state==SSA_COOP_VERIFY_MATCHED && ssa_coop_verify_poll(solo,31000)==1);
        CHECK(ssa_coop_verify_result(solo,out,1)==1 && !memcmp(out[0],digest,32));
        CHECK(ssa_coop_verify_submit(solo,digest)==-1);ssa_coop_verify_close(solo);
    }
    for(unsigned n=2;n<=16;++n)for(unsigned pattern=0;pattern<5;++pattern){
        run(n,1,0,n-1,255,pattern);run(n,UINT32_MAX,UINT32_MAX,n-1,0,pattern);
        run(n,2,UINT32_MAX-1,0,127,pattern);
    }
    for(unsigned bit=0;bit<256;++bit){run(2,3,bit,0,bit,1);run(2,3,bit,1,bit,1);}
    for(unsigned slot=1;slot<16;++slot)run(16,4,17,slot,slot,1);
    printf("PASS digest agreement: %u rounds, %u settled peers, %u messages, %u malformed rejects, %u own-echo bit probes, %u deadline/clock cases, %u output/diagnostic guards; opaque digests and in-memory reliable handoff, no native hashing or UDP integration\n",rounds,peers,messages,malformed,echoes,deadlines,guards);return 0;
}
