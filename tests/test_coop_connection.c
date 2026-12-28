#include "net_test_relay.h"
#define SSA_COOP_RANGED_MAIN connection_baseline_unused
#include "test_coop_ranged.c"
#include "ssa/coop_connection.h"
#include "ssa/net.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"connection line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned teams,worlds,guards,cancels,checkpoints,draws,refused_closes,mismatches,open_rejections;
static SsaCoopConnectionInfo connection_info(SsaCoopConnection *c){SsaCoopConnectionInfo i;CHECK(ssa_coop_connection_info(c,&i)==1);return i;}
static SsaCoopConnectionConfig config(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned map,unsigned observer,unsigned ff){
    SsaCoopConnectionConfig c={data,n,rom,rn,map,observer,ff};return c;
}
static void local_guard(const SsaCoopConnectionConfig *base,unsigned kind){
    SsaCoopConnection *c=NULL;SsaNet *listener=ssa_net_host(0,SSA_COOP_NET_PROTOCOL,0);CHECK(listener);
    CHECK(base->observer?ssa_coop_connection_join(&c,base,"127.0.0.1",ssa_net_port(listener),0,NULL)==1:ssa_coop_connection_host(&c,base,0,0,NULL)==1);
    SsaNativeGame *g=ssa_coop_connection_game(c);CHECK(g);uint32_t before=ranged_state(g);
    switch(kind){case 0:++g->frame_game.counter;break;case 1:g->frame_game.flags|=1;break;case 2:g->error_line=1;break;case 3:g->world.query_active=1;break;default:g->finished=1;break;}
    CHECK(ssa_coop_connection_poll(c,1)==-1 && connection_info(c).local_error && connection_info(c).agreement.state==SSA_COOP_AGREEMENT_FAILED);
    CHECK(ssa_coop_connection_game(c)==g && !ssa_coop_connection_port(c));
    if(kind==3){SsaCoopConnection *same=c;CHECK(ssa_coop_connection_close(&c)==-1 && c==same && ssa_coop_connection_game(c)==g);++refused_closes;}
    switch(kind){case 0:--g->frame_game.counter;break;case 1:g->frame_game.flags&=~1u;break;case 2:g->error_line=0;break;case 3:g->world.query_active=0;break;default:g->finished=0;break;}
    CHECK(ranged_state(g)==before && ssa_coop_connection_poll(c,2)==-1 && connection_info(c).local_error);
    CHECK(ssa_coop_connection_close(&c)==1 && !c && ssa_coop_connection_close(&c)==1);ssa_net_close(listener);++guards;
}
static void team(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned count,unsigned map,unsigned ff,SsaPcRenderer *renderer,SsaVulkanRenderer *vk){
    SsaCoopConnection *c[16]={0};SsaNativeGame *g[16];uint32_t hash[16];Relay relay[15];uint8_t *source=malloc(n);CHECK(source);memcpy(source,data,n);
    SsaCoopConnectionConfig cfg=config(source,n,rom,rn,map,0,ff);CHECK(ssa_coop_connection_host(&c[0],&cfg,0,0,NULL)==1);
    for(unsigned slot=count-1;slot;--slot){cfg.observer=slot;uint16_t port=relay_open(&relay[slot-1],ssa_coop_connection_port(c[0]));
        CHECK(ssa_coop_connection_join(&c[slot],&cfg,"127.0.0.1",port,0,NULL)==1);}
    memset(source,0,n);free(source); /* Native sessions own admitted package bytes. */
    for(unsigned i=0;i<count;++i){g[i]=ssa_coop_connection_game(c[i]);CHECK(g[i]);hash[i]=ranged_state(g[i]);
        SsaCoopConnectionInfo info=connection_info(c[i]);CHECK(info.entry.observer==i && info.entry.map==map && info.entry.players==count && info.entry.friendly_fire==ff && info.entry.player_lifecycle && info.entry.generation==2+ff && !info.entry.tick);}
    uint64_t now;for(now=0;now<29000;now+=5){unsigned agreed=0;
        for(unsigned i=1;i<count;++i)relay_pump(&relay[i-1]);
        for(unsigned i=0;i<count;++i){CHECK(ssa_coop_connection_poll(c[i],now)==0);SsaCoopConnectionInfo info=connection_info(c[i]);
            CHECK(!info.local_error && ssa_coop_connection_game(c[i])==g[i] && !g[i]->frame_game.counter);
            agreed+=info.agreement.state==SSA_COOP_AGREEMENT_AGREED;}
        if(agreed==count)break;
    }CHECK(now<29000);
    for(unsigned i=0;i<count;++i){CHECK(ranged_state(g[i])==hash[i]);
        CHECK(ssa_native_game_draw(g[i])==1 && ssa_pc_scene_draw(renderer,g[i])==1);
        renderer->hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(renderer,g[i])==1);renderer->hardware=NULL;
        CHECK(ranged_state(g[i])==hash[i]);draws+=3;++worlds;}
    if(map){g[count-1]->frame_game.flags|=1;CHECK(ssa_coop_connection_poll(c[count-1],now)==-1 && connection_info(c[count-1]).local_error);
        CHECK(ssa_coop_connection_game(c[count-1])==g[count-1]);g[count-1]->frame_game.flags&=~1u;
    }else CHECK(ssa_coop_connection_close(&c[count-1])==1);
    uint64_t end=now+3000;for(;now<end && connection_info(c[0]).agreement.state!=SSA_COOP_AGREEMENT_FAILED;now+=5){
        for(unsigned i=1;i<count;++i)relay_pump(&relay[i-1]);
        for(unsigned i=0;i+1<count;++i)(void)ssa_coop_connection_poll(c[i],now);
    }
    CHECK(connection_info(c[0]).agreement.failure==SSA_COOP_AGREEMENT_LEFT && !connection_info(c[0]).local_error);
    CHECK(ssa_coop_connection_poll(c[0],now)==-1 && ssa_coop_connection_game(c[0])==g[0] && ranged_state(g[0])==hash[0]);
    for(unsigned i=0;i<count;++i){if(c[i])CHECK(ranged_state(ssa_coop_connection_game(c[i]))==hash[i]);CHECK(ssa_coop_connection_close(&c[i])==1);}
    for(unsigned i=1;i<count;++i){CHECK(relay[i-1].duplicates && (relay[i-1].dropped&0x3e)==0x3e);CLOSE(relay[i-1].socket);}
    for(unsigned i=0;i<count;++i){cfg=config(data,n,rom,rn,map,i,ff);local_guard(&cfg,(i+map+ff)%5);}
    ++teams;
}
typedef struct Cancel {unsigned calls,stop;SsaCoopConnection **out,*old;SsaNativeGame *world;uint32_t hash;} Cancel;
static int cancel_connection(void *v){Cancel *c=v;CHECK(!*c->out && ssa_coop_connection_game(c->old)==c->world && ranged_state(c->world)==c->hash);++checkpoints;return ++c->calls!=c->stop;}
static void cancellation(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn){
    SsaCoopConnectionConfig cfg=config(data,n,rom,rn,0,0,1);SsaCoopConnection *old=NULL,*next=NULL;
    CHECK(ssa_coop_connection_host(&old,&cfg,0,0,NULL)==1);SsaNativeGame *world=ssa_coop_connection_game(old);uint32_t hash=ranged_state(world);
    Cancel cancel={0,0,&next,old,world,hash};SsaLoadControl control={cancel_connection,&cancel};
    SsaCoopConnection *same=old;CHECK(ssa_coop_connection_host(&old,&cfg,0,0,&control)==-1 && old==same && !cancel.calls);
    cfg.map=1;cfg.friendly_fire=0;
    for(unsigned guest=0;guest<2;++guest){cfg.observer=guest;cancel.calls=cancel.stop=0;
        CHECK(guest?ssa_coop_connection_join(&next,&cfg,"127.0.0.1",ssa_coop_connection_port(old),0,&control)==1:ssa_coop_connection_host(&next,&cfg,0,0,&control)==1);
        unsigned total=cancel.calls;CHECK(total>=3 && ssa_coop_connection_close(&next)==1);
        for(unsigned stop=1;stop<=total;++stop){cancel.calls=0;cancel.stop=stop;
            CHECK(guest?ssa_coop_connection_join(&next,&cfg,"127.0.0.1",ssa_coop_connection_port(old),0,&control)==-1:ssa_coop_connection_host(&next,&cfg,0,0,&control)==-1);
            CHECK(!next && cancel.calls==stop && ssa_coop_connection_game(old)==world && ranged_state(world)==hash);++cancels;
        }
    }
    cancel.calls=cancel.stop=0;cfg.observer=1;
    CHECK(ssa_coop_connection_host(&next,&cfg,0,0,&control)==-1 && !next && !cancel.calls);++open_rejections;
    cfg.observer=0;
    CHECK(ssa_coop_connection_join(&next,&cfg,"127.0.0.1",ssa_coop_connection_port(old),0,&control)==-1 && !next && !cancel.calls);++open_rejections;
    cfg.observer=1;
    CHECK(ssa_coop_connection_join(&next,&cfg,"invalid-address",ssa_coop_connection_port(old),0,NULL)==-1 && !next);++open_rejections;
    uint8_t bad=0;cfg.package=&bad;cfg.package_size=1;cfg.observer=0;
    CHECK(ssa_coop_connection_host(&next,&cfg,0,0,NULL)==-1 && !next);++open_rejections;
    CHECK(ssa_coop_connection_game(old)==world && ranged_state(world)==hash);
    CHECK(ssa_coop_connection_close(&old)==1);
}
static void mismatch(const uint8_t *a,size_t an,const uint8_t *b,size_t bn,const uint8_t *rom,size_t rn,unsigned map,unsigned ff){
    SsaCoopConnection *c[2]={0};SsaCoopConnectionConfig cfg=config(a,an,rom,rn,0,0,0);
    CHECK(ssa_coop_connection_host(&c[0],&cfg,0,0,NULL)==1);cfg=config(b,bn,rom,rn,map,1,ff);
    CHECK(ssa_coop_connection_join(&c[1],&cfg,"127.0.0.1",ssa_coop_connection_port(c[0]),0,NULL)==1);
    SsaNativeGame *g[2]={ssa_coop_connection_game(c[0]),ssa_coop_connection_game(c[1])};uint32_t h[2]={ranged_state(g[0]),ranged_state(g[1])};
    for(uint64_t now=0;now<3000;now+=5){unsigned failed=0;for(unsigned i=0;i<2;++i){(void)ssa_coop_connection_poll(c[i],now);failed+=connection_info(c[i]).agreement.state==SSA_COOP_AGREEMENT_FAILED;}if(failed==2)break;}
    CHECK(connection_info(c[0]).agreement.failure==SSA_COOP_AGREEMENT_CONTENT || connection_info(c[1]).agreement.failure==SSA_COOP_AGREEMENT_CONTENT);
    for(unsigned i=0;i<2;++i){CHECK(connection_info(c[i]).agreement.state==SSA_COOP_AGREEMENT_FAILED && !connection_info(c[i]).local_error && ssa_coop_connection_game(c[i])==g[i] && ranged_state(g[i])==h[i]);CHECK(ssa_coop_connection_close(&c[i])==1);}++mismatches;
}
int main(int argc,PathChar **argv){CHECK(argc==11);size_t rn;uint8_t *rom=readfile(argv[1],&rn);
    SsaPcRenderer renderer={0};CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
    for(unsigned file=2;file<11;++file){size_t n;uint8_t *data=readfile(argv[file],&n);unsigned count=(file-2)%3==0?2:(file-2)%3==1?4:16;
        for(unsigned map=0;map<2;++map)for(unsigned ff=0;ff<2;++ff)team(data,n,rom,rn,count,map,ff,&renderer,vk);
        cancellation(data,n,rom,rn);
        if(count==2){mismatch(data,n,data,n,rom,rn,1,0);mismatch(data,n,data,n,rom,rn,0,1);}
        free(data);
    }
    size_t an,bn;uint8_t *a=readfile(argv[2],&an),*b=readfile(argv[5],&bn);mismatch(a,an,b,bn,rom,rn,0,0);free(a);free(b);
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);ssa_pc_renderer_free(&renderer);free(rom);
    printf("PASS live co-op binding: %u teams, %u owned observer worlds, %u local guards, %u cancelled opens, %u callback checks, %u renderer draws, %u retained close failures, %u mismatches, %u rejected opens; frozen tick0, both rules, owned package bytes and UDP admission\n",teams,worlds,guards,cancels,checkpoints,draws,refused_closes,mismatches,open_rejections);return 0;
}
