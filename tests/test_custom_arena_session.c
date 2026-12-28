#include "ssa/arena_session.h"
static SsaMultiplayerContent content={SSA_MP_CONTENT_VERSION,SSA_MP_CUSTOM_ARENA,SSA_MP_MAP,{1,2,3,4},16};
static SsaArenaSession *custom_host(uint16_t p,uint32_t c,unsigned n,unsigned m,unsigned f,uint64_t t){(void)m;return ssa_arena_host_content(p,c,n,SSA_MP_CUSTOM_MAP_SLOT,f,t,&content,0);}
static SsaArenaSession *custom_lobby(uint16_t p,uint32_t c,unsigned n,unsigned m,unsigned f,uint64_t t){(void)m;return ssa_arena_host_content(p,c,n,SSA_MP_CUSTOM_MAP_SLOT,f,t,&content,1);}
static SsaArenaSession *custom_join(const char *a,uint16_t p,uint32_t c,uint64_t t){return ssa_arena_join_content(a,p,c,t,&content);}
#define ssa_arena_host custom_host
#define ssa_arena_host_lobby custom_lobby
#define ssa_arena_join custom_join
#define SSA_TEST_ARENA_MAP SSA_MP_CUSTOM_MAP_SLOT
#define main embedded_session_main
#include "test_arena_session.c"
#undef main
#undef ssa_arena_host
#undef ssa_arena_host_lobby
#undef ssa_arena_join
static void limits(void){SsaMultiplayerContent c=content,out={0};uint8_t bytes[48];
    CHECK(ssa_multiplayer_content_encode(&c,bytes,48)==1 && ssa_multiplayer_content_decode(&out,bytes,48)==1 && !memcmp(&c,&out,sizeof c));
    for(unsigned i=0;i<4;++i){c=content;if(!i)c.player_limit=0;else if(i==1)c.player_limit=17;else if(i==2)c.capabilities|=1;else c.mode=3;
        CHECK(ssa_multiplayer_content_encode(&c,bytes,48)==-1);}
    c=content;c.capabilities=SSA_MP_ARENA_ITEMS;CHECK(ssa_multiplayer_content_encode(&c,bytes,48)==-1);
    c=content;c.capabilities=SSA_MP_MAP|64;CHECK(ssa_multiplayer_content_encode(&c,bytes,48)==-1);
    c=content;c.player_limit=1;CHECK(!ssa_arena_host_content(0,SSA_ARENA_PROTOCOL,2,SSA_MP_CUSTOM_MAP_SLOT,20,0,&c,0));
    CHECK(!ssa_arena_host_content(0,SSA_ARENA_PROTOCOL,1,12,20,0,&c,0));
    CHECK(!ssa_arena_host(0,SSA_ARENA_PROTOCOL,1,SSA_MP_CUSTOM_MAP_SLOT,20,0));
}
static void incompatible(unsigned mode){SsaMultiplayerContent other=content;SsaArenaSession *h,*c;
    if(mode==2)other.capabilities=SSA_MP_MAP|SSA_MP_ARENA_ITEMS;
    else if(mode){other.mode=SSA_MP_ORIGINAL_ARENA;other.capabilities=SSA_MP_GRAPHICS;other.player_limit=0;}else other.player_limit=15;
    h=custom_host(0,SSA_ARENA_PROTOCOL,2,16,20,0);CHECK(h);
    c=ssa_arena_join_content("127.0.0.1",ssa_arena_port(h),SSA_ARENA_PROTOCOL,0,&other);CHECK(c);
    for(uint64_t t=0;t<5000;t+=5){int a=ssa_arena_poll(h,t),b=ssa_arena_poll(c,t);CHECK(!ssa_arena_can_submit(h) && !ssa_arena_can_submit(c));if(a<0 && b<0)break;}
    CHECK(ssa_arena_info(h).failure==SSA_ARENA_FAILURE_CONTENT && ssa_arena_info(c).failure==SSA_ARENA_FAILURE_CONTENT);ssa_arena_close(h);ssa_arena_close(c);
}
static void forged_config(unsigned map){SsaMultiplayerContent c=content;SsaNet *h;SsaArenaSession *guest;SsaNetEvent e;unsigned sent=0;
    c.player_limit=map==12?16:1;h=ssa_net_host(0,SSA_ARENA_PROTOCOL^SSA_ARENA_CONTENT_DOMAIN,0);CHECK(h);
    guest=ssa_arena_join_content("127.0.0.1",ssa_net_port(h),SSA_ARENA_PROTOCOL,0,&c);CHECK(guest);
    for(uint64_t t=0;t<5000;t+=5){while(ssa_net_poll(h,t,&e)>0)if(e.type==SSA_NET_CONNECTED){uint8_t proof[49]={'M'};CHECK(ssa_multiplayer_content_encode(&c,proof+1,48)==1);CHECK(ssa_net_send(h,0,proof,49)==1);sent=1;}
        if(sent==1){uint8_t cfg[6]={'C',2,1,(uint8_t)map,20,SSA_ARENA_RULES_DEFAULT};int r=ssa_net_send(h,0,cfg,6);CHECK(r>=0);if(r)sent=2;}
        if(ssa_arena_poll(guest,t)<0)break;}
    CHECK(ssa_arena_info(guest).state==SSA_ARENA_FAILED && !ssa_arena_can_submit(guest));ssa_arena_close(guest);ssa_net_close(h);
}
int main(void){limits();incompatible(0);incompatible(1);incompatible(2);forged_config(12);forged_config(16);
    run(1);run(4);run(16);countdown();full_countdown();lobby_roster();
    content.capabilities|=SSA_MP_ARENA_ITEMS;limits();run(1);run(4);run(16);
    puts("PASS custom arena mode/capability/capacity admission; original-mode and item-capability isolation; forged configurations; reliable geometry/item 1/4/16 peers, countdown and roster departures");return 0;}
