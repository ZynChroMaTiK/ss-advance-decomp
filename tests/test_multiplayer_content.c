#include "ssa/arena_session.h"
/* Run the existing loss/reordering, 16-player and checksum fixture through the
 * opt-in constructors too. Stock tests still compile/run separately unchanged. */
static const SsaMultiplayerContent content={SSA_MP_CONTENT_VERSION,SSA_MP_ORIGINAL_ARENA,SSA_MP_GRAPHICS|SSA_MP_XM|SSA_MP_SOUNDS,{1,2,3,4,5}};
static SsaArenaSession *content_host(uint16_t p,uint32_t c,unsigned n,unsigned m,unsigned f,uint64_t t){return ssa_arena_host_content(p,c,n,m,f,t,&content,0);}
static SsaArenaSession *content_lobby(uint16_t p,uint32_t c,unsigned n,unsigned m,unsigned f,uint64_t t){return ssa_arena_host_content(p,c,n,m,f,t,&content,1);}
static SsaArenaSession *content_join(const char *a,uint16_t p,uint32_t c,uint64_t t){return ssa_arena_join_content(a,p,c,t,&content);}
#define ssa_arena_host content_host
#define ssa_arena_host_lobby content_lobby
#define ssa_arena_join content_join
#define main embedded_stock_main
#include "test_arena_session.c"
#undef main
#undef ssa_arena_host
#undef ssa_arena_host_lobby
#undef ssa_arena_join
static void encoding(void){SsaMultiplayerContent out={0},before={0},c=content;uint8_t bytes[48],bad[49],sentinel[48];
    CHECK(ssa_multiplayer_content_encode(&content,bytes,sizeof bytes)==1);
    CHECK(ssa_multiplayer_content_decode(&out,bytes,sizeof bytes)==1 && !memcmp(&out,&content,sizeof out));
    before=out;memset(sentinel,0xa5,sizeof sentinel);
    for(unsigned test=0;test<10;++test){memcpy(bad,bytes,48);bad[48]=0;
        if(test==0)bad[0]=2;else if(test==1)bad[4]=2;else if(test==2)bad[8]=16;else if(test==3)bad[8]=0;
        else if(test==4)bad[8]=SSA_MP_DECALS;else if(test==5)bad[12]=1;else if(test==6)memset(bad+16,0,32);
        else if(test==7)bad[7]=1;
        CHECK(ssa_multiplayer_content_decode(&out,bad,test==8?47:test==9?49:48)==-1 && !memcmp(&out,&before,sizeof out));}
    c.version=2;memcpy(bytes,sentinel,48);CHECK(ssa_multiplayer_content_encode(&c,bytes,48)==-1 && !memcmp(bytes,sentinel,48));
    CHECK(!ssa_arena_host_content(0,1,2,12,20,0,&c,0));CHECK(!ssa_arena_join_content("127.0.0.1",1234,1,0,&c));
}
static void mismatch(unsigned change){SsaMultiplayerContent different=content;SsaArenaSession *h,*c;uint64_t t;
    if(change<32)different.identity[change]^=128;else different.capabilities=SSA_MP_GRAPHICS;
    h=ssa_arena_host_content(0,SSA_ARENA_PROTOCOL,2,12,20,0,&content,0);CHECK(h);
    c=ssa_arena_join_content("127.0.0.1",ssa_arena_port(h),SSA_ARENA_PROTOCOL,0,&different);CHECK(c);CHECK(ssa_arena_ready(h)==1);
    for(t=0;t<5000;t+=5){int a=ssa_arena_poll(h,t),b=ssa_arena_poll(c,t);
        CHECK(ssa_arena_info(h).state!=SSA_ARENA_RUNNING && ssa_arena_info(c).state!=SSA_ARENA_RUNNING);
        CHECK(!ssa_arena_can_submit(h) && !ssa_arena_can_submit(c));
        if(a<0 && b<0)break;}
    CHECK(ssa_arena_info(h).failure==SSA_ARENA_FAILURE_CONTENT && ssa_arena_info(c).failure==SSA_ARENA_FAILURE_CONTENT);
    CHECK(strstr(ssa_arena_failure_message(c),"mod mismatch"));ssa_arena_close(c);ssa_arena_close(h);
}
static void missing(unsigned forged){SsaArenaSession *h=ssa_arena_host_content(0,SSA_ARENA_PROTOCOL,2,12,20,0,&content,0);SsaNet *raw;SsaNetEvent e;uint64_t t;unsigned sent=0;
    CHECK(h);raw=ssa_net_join("127.0.0.1",ssa_arena_port(h),SSA_ARENA_PROTOCOL^SSA_ARENA_CONTENT_DOMAIN,0);CHECK(raw);CHECK(ssa_arena_ready(h)==1);
    for(t=0;t<32000;t+=5){while(ssa_net_poll(raw,t,&e)>0){}
        if(forged && !sent){uint8_t message[49]={'M'};
            if(forged==1)message[0]='R';else {CHECK(ssa_multiplayer_content_encode(&content,message+1,48)==1);message[13]=1;}
            sent=ssa_net_send(raw,0,message,forged==1?1:49)==1;}
        if(ssa_arena_poll(h,t)<0)break;CHECK(!ssa_arena_can_submit(h));}
    CHECK(ssa_arena_info(h).failure==SSA_ARENA_FAILURE_CONTENT);ssa_net_close(raw);ssa_arena_close(h);
}
static void isolated(void){SsaArenaSession *h=ssa_arena_host_content(0,SSA_ARENA_PROTOCOL,2,12,20,0,&content,0),*c;
    CHECK(h);c=ssa_arena_join("127.0.0.1",ssa_arena_port(h),SSA_ARENA_PROTOCOL,0);CHECK(c);
    for(uint64_t t=0;t<3000;t+=5){CHECK(ssa_arena_poll(h,t)==0 && ssa_arena_poll(c,t)==0);CHECK(ssa_arena_info(h).connected==1 && !ssa_arena_info(c).content_required);}
    ssa_arena_close(c);ssa_arena_close(h);
}
static void idle_lobby(void){SsaArenaSession *h=content_lobby(0,SSA_ARENA_PROTOCOL,3,12,20,0),*c;uint64_t t;unsigned connected=0;
    CHECK(h);CHECK(ssa_arena_poll(h,60000)==0);CHECK(ssa_arena_info(h).content_verified);
    c=content_join("127.0.0.1",ssa_arena_port(h),SSA_ARENA_PROTOCOL,60000);CHECK(c);
    for(t=60000;t<65000;t+=5){CHECK(ssa_arena_poll(h,t)==0 && ssa_arena_poll(c,t)==0);
        if(ssa_arena_info(h).connected==2 && ssa_arena_info(h).content_verified && ssa_arena_info(c).content_verified){connected=1;break;}}
    CHECK(connected);ssa_arena_close(c);ssa_arena_close(h);
}
int main(void){encoding();for(unsigned i=0;i<33;++i)mismatch(i);missing(0);missing(1);missing(2);isolated();idle_lobby();
    run(1);run(4);run(16);countdown();full_countdown();lobby_roster();
    puts("PASS full 256-bit content/capability agreement; version/mode/reserved validation; forged/missing proof; stock isolation; idle lobby admission; reliable 1/4/16-player matches and lobbies");return 0;}
