#include "ssa/coop_commands.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"commands line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned rounds,invalids,batches,retries;
static SsaCoopMoveCommand sample(unsigned slot,unsigned tick){
    SsaCoopMoveCommand c={0};unsigned v=slot+tick;
    c.keys=((v&63)<<4)|((v&64)?0x10000:0);c.yaw_delta=(int32_t)((v*997)%65536)-32768;
    c.jump_down=v&1;c.controls_enabled=(v>>1)&1;c.fire_held=(v>>2)&1;c.fire_pressed=(v>>3)&1;c.weapon=v%11;return c;
}
static void same(const SsaCoopMoveCommand *a,const SsaCoopMoveCommand *b){
    CHECK(a->keys==b->keys && a->yaw_delta==b->yaw_delta && a->jump_down==b->jump_down && a->controls_enabled==b->controls_enabled &&
        a->weapon==b->weapon && a->fire_held==b->fire_held && a->fire_pressed==b->fire_pressed);
}
static void deliver(SsaCoopCommands *sender,SsaCoopCommands *receiver,unsigned from,unsigned to){
    uint8_t a[SSA_COOP_COMMAND_MESSAGE],b[SSA_COOP_COMMAND_MESSAGE];size_t n=0,m=0;
    CHECK(ssa_coop_commands_outgoing(sender,to,a,sizeof a,&n)==1);
    CHECK(ssa_coop_commands_outgoing(sender,to,b,sizeof b,&m)==1 && m==n && !memcmp(a,b,n));++retries;
    CHECK(ssa_coop_commands_sent(sender,to)==1 && ssa_coop_commands_sent(sender,to)==-1);
    CHECK(ssa_coop_commands_receive(receiver,from,a,n)==1);
}
static void prepare(SsaCoopCommands **s,unsigned players,const SsaCoopMoveCommand *commands){
    SsaCoopMoveCommand sentinel[SSA_MAX_PLAYERS],saved[SSA_MAX_PLAYERS];memset(sentinel,0x6d,sizeof sentinel);memcpy(saved,sentinel,sizeof saved);
    /* Host input may arrive last; no missing slot is synthesized. */
    for(unsigned i=players-1;i;--i){CHECK(ssa_coop_commands_submit(s[i],&commands[i])==1);deliver(s[i],s[0],i,0);}
    CHECK(ssa_coop_commands_take(s[0],sentinel,players)==0 && !memcmp(sentinel,saved,sizeof saved));
    CHECK(ssa_coop_commands_submit(s[0],&commands[0])==1);
    for(unsigned i=0;i<players;++i){CHECK(ssa_coop_commands_submit(s[i],&commands[i])==0);
        CHECK(ssa_coop_commands_take(s[i],sentinel,players)==0 && !memcmp(sentinel,saved,sizeof saved));}
    for(unsigned i=players-1;i;--i){deliver(s[0],s[i],0,i);
        if(i>1)CHECK(ssa_coop_commands_take(s[0],sentinel,players)==0 && !memcmp(sentinel,saved,sizeof saved));}
}
static void run(unsigned players,unsigned ticks,uint32_t generation,uint32_t start){
    SsaCoopCommands *s[SSA_MAX_PLAYERS];SsaCoopMoveCommand commands[SSA_MAX_PLAYERS],out[SSA_MAX_PLAYERS];
    for(unsigned i=0;i<players;++i){s[i]=ssa_coop_commands_open(players,i,generation,start);CHECK(s[i]);}
    for(unsigned t=0;t<ticks;++t){for(unsigned i=0;i<players;++i)commands[i]=sample(i,t);
        prepare(s,players,commands);
        for(unsigned i=0;i<players;++i){CHECK(ssa_coop_commands_info(s[i]).state==SSA_COOP_COMMAND_READY);
            CHECK(ssa_coop_commands_commit(s[i],generation,start+t)==-1);
            CHECK(ssa_coop_commands_take(s[i],out,players-1)==-1);
            CHECK(ssa_coop_commands_take(s[i],out,players)==1);for(unsigned j=0;j<players;++j)same(&out[j],&commands[j]);++batches;
            memset(out,0x3c,sizeof out);SsaCoopMoveCommand saved[SSA_MAX_PLAYERS];memcpy(saved,out,sizeof saved);
            CHECK(ssa_coop_commands_take(s[i],out,players)==0 && !memcmp(out,saved,sizeof saved));
            CHECK(ssa_coop_commands_commit(s[i],generation^1u,start+t)==-1);
            CHECK(ssa_coop_commands_commit(s[i],generation,start+t+1)==-1);
            CHECK(ssa_coop_commands_commit(s[i],generation,start+t)==1);
            CHECK(ssa_coop_commands_commit(s[i],generation,start+t)==-1);
        }++rounds;
    }
    for(unsigned i=0;i<players;++i){SsaCoopCommandInfo info=ssa_coop_commands_info(s[i]);CHECK(info.tick==start+ticks && info.generation==generation);
        if(info.tick==UINT32_MAX){CHECK(info.state==SSA_COOP_COMMAND_EXHAUSTED && ssa_coop_commands_submit(s[i],&commands[i])==-1);}
        ssa_coop_commands_close(s[i]);}
}
static void rejected(SsaCoopCommands *s,unsigned source,const uint8_t *packet,size_t size){
    SsaCoopCommandInfo before=ssa_coop_commands_info(s);SsaCoopMoveCommand out[16],copy[16];memset(out,0x5a,sizeof out);memcpy(copy,out,sizeof out);
    CHECK(ssa_coop_commands_receive(s,source,packet,size)==-1);SsaCoopCommandInfo after=ssa_coop_commands_info(s);
    CHECK(after.state==SSA_COOP_COMMAND_FAILED && after.failure==SSA_COOP_COMMAND_PROTOCOL && before.tick==after.tick && before.generation==after.generation);
    CHECK(ssa_coop_commands_take(s,out,after.players)==-1 && !memcmp(out,copy,sizeof out));
    ssa_coop_commands_fail(s);CHECK(ssa_coop_commands_info(s).failure==SSA_COOP_COMMAND_PROTOCOL);ssa_coop_commands_close(s);++invalids;
}
static void malformed(void){
    SsaCoopCommands *h=ssa_coop_commands_open(2,0,3,7),*g=ssa_coop_commands_open(2,1,3,7);CHECK(h && g);
    SsaCoopMoveCommand c=sample(1,0),host=sample(0,0);uint8_t input[148],bundle[148],p[149];size_t in=0,bn=0;
    CHECK(ssa_coop_commands_submit(g,&c)==1 && ssa_coop_commands_outgoing(g,0,input,sizeof input,&in)==1 && in==28);
    CHECK(ssa_coop_commands_sent(g,0)==1 && ssa_coop_commands_receive(h,1,input,in)==1 && ssa_coop_commands_submit(h,&host)==1);
    CHECK(ssa_coop_commands_outgoing(h,1,bundle,sizeof bundle,&bn)==1 && bn==36);
    ssa_coop_commands_close(h);ssa_coop_commands_close(g);
    for(unsigned guest=0;guest<2;++guest){const uint8_t *original=guest?bundle:input;size_t n=guest?bn:in;
        /* Every wrong length, every header byte, bad row flags/keys/weapon and
         * the guest's otherwise valid but altered echoed local command. */
        for(unsigned mode=0;mode<174;++mode){SsaCoopCommands *s=ssa_coop_commands_open(2,guest,3,7);CHECK(s);size_t size=n;memset(p,0,sizeof p);memcpy(p,original,n);
            if(guest){CHECK(ssa_coop_commands_submit(s,&c)==1 && ssa_coop_commands_sent(s,0)==1);}
            if(mode<150){size=mode;if(size==n){ssa_coop_commands_close(s);continue;}}
            else if(mode<170)p[mode-150]^=0x80;
            else if(mode==170)p[20]=1;
            else if(mode==171)p[26]=0x80;
            else if(mode==172)p[n-1]=11;
            else{if(!guest){ssa_coop_commands_close(s);continue;}p[28+4]^=1;}
            rejected(s,guest?0:1,p,size);
        }
        for(unsigned source=0;source<18;++source){if(source==(guest?0u:1u))continue;
            SsaCoopCommands *s=ssa_coop_commands_open(2,guest,3,7);CHECK(s);
            if(guest){CHECK(ssa_coop_commands_submit(s,&c)==1 && ssa_coop_commands_sent(s,0)==1);}
            rejected(s,source,original,n);
        }
        SsaCoopCommands *s=ssa_coop_commands_open(2,guest,3,7);CHECK(s);
        if(guest){CHECK(ssa_coop_commands_submit(s,&c)==1 && ssa_coop_commands_sent(s,0)==1);}
        CHECK(ssa_coop_commands_receive(s,guest?0:1,original,n)==1);rejected(s,guest?0:1,original,n);
    }
    g=ssa_coop_commands_open(2,1,3,7);rejected(g,0,bundle,bn); /* before own input */
    g=ssa_coop_commands_open(2,1,3,7);CHECK(ssa_coop_commands_submit(g,&c)==1);rejected(g,0,bundle,bn); /* before queued */
}
static void local_invalid(void){
    CHECK(!ssa_coop_commands_open(0,0,1,0) && !ssa_coop_commands_open(17,0,1,0) && !ssa_coop_commands_open(2,2,1,0));
    CHECK(!ssa_coop_commands_open(2,0,0,0) && !ssa_coop_commands_open(2,0,1,UINT32_MAX));
    SsaCoopCommands *s=ssa_coop_commands_open(2,1,1,0);CHECK(s);SsaCoopMoveCommand c={0};
    for(unsigned mode=0;mode<8;++mode){memset(&c,0,sizeof c);
        switch(mode){case 0:c.keys=1;break;case 1:c.yaw_delta=-32769;break;case 2:c.yaw_delta=32768;break;case 3:c.jump_down=2;break;
        case 4:c.controls_enabled=2;break;case 5:c.weapon=11;break;case 6:c.fire_held=2;break;default:c.fire_pressed=2;break;}
        CHECK(ssa_coop_commands_submit(s,&c)==-1 && ssa_coop_commands_info(s).state==SSA_COOP_COMMAND_WAITING);++invalids;
    }
    c=sample(1,0);CHECK(ssa_coop_commands_submit(s,&c)==1);uint8_t bytes[148],saved[148];memset(bytes,0x25,sizeof bytes);memcpy(saved,bytes,sizeof bytes);size_t size=99;
    CHECK(ssa_coop_commands_outgoing(s,0,bytes,27,&size)==-1 && size==99 && !memcmp(bytes,saved,sizeof bytes));
    CHECK(ssa_coop_commands_outgoing(s,1,bytes,sizeof bytes,&size)==-1 && size==99);
    CHECK(ssa_coop_commands_sent(s,1)==-1 && ssa_coop_commands_outgoing(s,0,bytes,sizeof bytes,&size)==1 && size==28);
    /* Golden row: slot1 tick0 -> keys0x10,yaw-31771,jump1,controls/fire0,weapon1. */
    const uint8_t expected[28]={'S','S','A','C','M','D','0','1',1,0,0,0,0,0,0,0,1,2,1,0,0x10,0,0,0,0xe5,0x83,1,1};
    CHECK(!memcmp(bytes,expected,sizeof expected));
    ssa_coop_commands_fail(s);CHECK(ssa_coop_commands_receive(s,0,bytes,size)==-1 && ssa_coop_commands_info(s).failure==SSA_COOP_COMMAND_LOCAL);
    ssa_coop_commands_close(s);ssa_coop_commands_close(NULL);
}
#ifndef SSA_COOP_COMMANDS_MAIN
#define SSA_COOP_COMMANDS_MAIN main
#endif
int SSA_COOP_COMMANDS_MAIN(void){
    local_invalid();malformed();
    SsaCoopCommands *solo=ssa_coop_commands_open(1,0,1,0);CHECK(solo);
    for(unsigned tick=0;tick<120;++tick){SsaCoopMoveCommand in=sample(0,tick),out;
        CHECK(ssa_coop_commands_take(solo,&out,1)==0);
        CHECK(ssa_coop_commands_submit(solo,&in)==1 && ssa_coop_commands_info(solo).state==SSA_COOP_COMMAND_READY);
        CHECK(ssa_coop_commands_take(solo,&out,1)==1);same(&in,&out);
        CHECK(ssa_coop_commands_commit(solo,1,tick)==1);
    }
    ssa_coop_commands_close(solo);
    for(unsigned players=2;players<=16;++players){run(players,128,3,0);run(players,1,UINT32_MAX,UINT32_MAX-1);}
    printf("PASS command rounds: %u rounds, %u canonical batches, %u stable resend peeks, %u rejected messages/commands; all rosters2..16, exact epochs, backpressure, atomic decoding and no tick wrap\n",rounds,batches,retries,invalids);return 0;
}
