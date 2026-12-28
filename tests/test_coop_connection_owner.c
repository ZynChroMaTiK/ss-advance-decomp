#include "ssa/coop_connection.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"connection owner line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
/* Detached service doubles: verify the actual owner, not native gameplay/UDP. */
struct SsaCoopSession {SsaNativeGame game;SsaCoopSessionInfo info;};
struct SsaCoopAgreement {SsaCoopAgreementInfo info;};
struct SsaCoopRelay {SsaCoopRelayInfo info;SsaCoopMoveCommand command;unsigned submitted;};
static unsigned fault,sessions,agreements,session_frees,agreement_frees,probes,cases;
static unsigned relays,relay_frees,native_steps,relay_polls,live_cases;
static SsaCoopSession *latest;
static SsaCoopConnection *active;
static void reenter(void){if(!active)return;SsaCoopConnection *same=active;SsaCoopConnectionInfo i;
    CHECK(ssa_coop_connection_info(active,&i)==1 && !ssa_coop_connection_game(active) && !ssa_coop_connection_port(active));
    CHECK(ssa_coop_connection_poll(active,0)==-1 && ssa_coop_connection_close(&same)==-1 && same==active);++probes;
    SsaCoopMoveCommand command={0};CHECK(ssa_coop_connection_submit(active,0,0,&command,0)==-1 && ssa_coop_connection_step(active,0,0,0)==-1);
}
int ssa_coop_session_open(SsaCoopSession **out,const void *data,size_t n,unsigned map,unsigned observer,const uint8_t *rom,size_t rn,const SsaLoadControl *control){
    CHECK(out && !*out && data && n && rom && rn==0x800000);
    if(fault==1 || !ssa_load_continue(control))return -1;
    SsaCoopSession *s=calloc(1,sizeof *s);CHECK(s);++sessions;
    if(!ssa_load_continue(control)){free(s);--sessions;++session_frees;return -1;}
    s->info.generation=1;s->info.status=SSA_COOP_SESSION_ACTIVE;s->info.players=2;s->info.observer=observer;s->info.map=map;s->info.identity[0]=42;
    *out=s;latest=s;return 1;
}
int ssa_coop_session_lifecycle_start(SsaCoopSession *s,uint32_t gen,uint32_t tick){CHECK(s && gen==1 && !tick);if(fault==2)return -1;s->info.player_lifecycle=1;++s->info.generation;return 1;}
int ssa_coop_session_friendly_fire_set(SsaCoopSession *s,uint32_t gen,uint32_t tick,unsigned ff){CHECK(s && gen==s->info.generation && !tick && ff<=1);if(fault==3)return -1;if(ff!=s->info.friendly_fire){s->info.friendly_fire=ff;++s->info.generation;}return 1;}
int ssa_coop_session_info(const SsaCoopSession *s,SsaCoopSessionInfo *out){if(!s || fault==6)return -1;*out=s->info;out->tick=s->game.frame_game.counter;return 1;}
int ssa_coop_session_music_info(const SsaCoopSession *s,SsaCoopMusicInfo *out){if(!s || fault==7 || s->game.world.query_active)return -1;memset(out,0,sizeof *out);out->suspended=s->game.error_line || (s->game.frame_game.flags&1) || s->info.status!=SSA_COOP_SESSION_ACTIVE;return 1;}
SsaNativeGame *ssa_coop_session_game(SsaCoopSession *s){return s && fault!=8?&s->game:NULL;}
int ssa_coop_session_close(SsaCoopSession **out){if(!out)return -1;SsaCoopSession *s=*out;if(!s)return 1;reenter();if(s->game.world.query_active)return -1;free(s);*out=NULL;--sessions;++session_frees;return 1;}
int ssa_coop_agreement_describe(SsaCoopSession *s,SsaCoopAgreementDescriptor *out){CHECK(s->info.player_lifecycle && s->info.generation==2+s->info.friendly_fire);if(fault==4)return -1;memset(out,0,sizeof *out);out->bytes[0]=42;out->bytes[20]=(uint8_t)s->info.generation;return 1;}
static SsaCoopAgreement *make(const SsaCoopAgreementDescriptor *d,unsigned slot){CHECK(d->bytes[0]==42);if(fault==5)return NULL;
    SsaCoopAgreement *a=calloc(1,sizeof *a);CHECK(a);++agreements;a->info.players=2;a->info.local=slot;a->info.connected=a->info.matched=1;return a;}
SsaCoopAgreement *ssa_coop_agreement_host(uint16_t port,const SsaCoopAgreementDescriptor *d,uint64_t now){CHECK(!port && !now);return make(d,0);}
SsaCoopAgreement *ssa_coop_agreement_join(const char *ip,uint16_t port,const SsaCoopAgreementDescriptor *d,unsigned slot,uint64_t now){CHECK(!strcmp(ip,"127.0.0.1") && port==1234 && slot==1 && !now);return make(d,slot);}
uint16_t ssa_coop_agreement_port(const SsaCoopAgreement *a){return a?1234:0;}
SsaCoopAgreementInfo ssa_coop_agreement_info(const SsaCoopAgreement *a){CHECK(a);return a->info;}
int ssa_coop_agreement_poll(SsaCoopAgreement *a,uint64_t now){(void)now;reenter();if(fault==9){a->info.state=SSA_COOP_AGREEMENT_FAILED;a->info.failure=SSA_COOP_AGREEMENT_NETWORK;return -1;}a->info.state=SSA_COOP_AGREEMENT_AGREED;return 0;}
void ssa_coop_agreement_close(SsaCoopAgreement *a){if(a){reenter();free(a);--agreements;++agreement_frees;}}
static SsaCoopRelay *make_relay(const SsaCoopAgreementDescriptor *d,unsigned slot){CHECK(d->bytes[0]==42);if(fault==5)return NULL;
    SsaCoopRelay *r=calloc(1,sizeof *r);CHECK(r);++relays;r->info.agreement.players=r->info.commands.players=2;
    r->info.agreement.local=r->info.commands.local=slot;r->info.commands.generation=d->bytes[20];return r;
}
SsaCoopRelay *ssa_coop_relay_host(uint16_t port,const SsaCoopAgreementDescriptor *d,uint64_t now){CHECK(!port && !now);return make_relay(d,0);}
SsaCoopRelay *ssa_coop_relay_join(const char *ip,uint16_t port,const SsaCoopAgreementDescriptor *d,unsigned slot,uint64_t now){CHECK(!strcmp(ip,"127.0.0.1") && port==1234 && slot==1 && !now);return make_relay(d,slot);}
uint16_t ssa_coop_relay_port(const SsaCoopRelay *r){return r?1234:0;}
SsaCoopRelayInfo ssa_coop_relay_info(const SsaCoopRelay *r){CHECK(r);return r->info;}
int ssa_coop_relay_poll(SsaCoopRelay *r,uint64_t now){(void)now;reenter();++relay_polls;
    if(fault==22){r->info.agreement.state=SSA_COOP_AGREEMENT_FAILED;r->info.agreement.failure=SSA_COOP_AGREEMENT_LEFT;r->info.failure=SSA_COOP_RELAY_NETWORK;return -1;}
    r->info.agreement.state=SSA_COOP_AGREEMENT_AGREED;if(fault==18)++r->info.commands.tick;return 0;
}
int ssa_coop_relay_submit(SsaCoopRelay *r,uint32_t gen,uint32_t tick,const SsaCoopMoveCommand *c){reenter();CHECK(gen==r->info.commands.generation && tick==r->info.commands.tick);
    if(c->weapon>10)return -1;
    if(r->submitted)return 0;
    r->command=*c;r->submitted=1;return 1;
}
int ssa_coop_relay_take(SsaCoopRelay *r,SsaCoopMoveCommand *out,unsigned count){reenter();CHECK(count==2);
    if(fault==20)return -1;
    if(!r->submitted || r->info.commands.state==SSA_COOP_COMMAND_TAKEN)return 0;
    memset(out,0,count*sizeof *out);out[r->info.commands.local]=r->command;r->info.commands.state=SSA_COOP_COMMAND_TAKEN;return 1;
}
int ssa_coop_relay_commit(SsaCoopRelay *r,uint32_t gen,uint32_t tick){reenter();CHECK(gen==r->info.commands.generation && tick==r->info.commands.tick && r->info.commands.state==SSA_COOP_COMMAND_TAKEN);
    if(fault==16){r->info.failure=SSA_COOP_RELAY_LOCAL;r->info.agreement.state=SSA_COOP_AGREEMENT_FAILED;return -1;}
    ++r->info.commands.tick;r->info.commands.state=SSA_COOP_COMMAND_WAITING;r->submitted=0;return 1;
}
void ssa_coop_relay_fail(SsaCoopRelay *r){if(r){reenter();if(!r->info.failure){r->info.failure=SSA_COOP_RELAY_LOCAL;r->info.agreement.state=SSA_COOP_AGREEMENT_FAILED;}}}
void ssa_coop_relay_close(SsaCoopRelay *r){if(r){reenter();free(r);--relays;++relay_frees;}}
int ssa_coop_session_step(SsaCoopSession *s,uint32_t gen,uint32_t tick,const SsaCoopMoveCommand *commands,unsigned count){
    reenter();CHECK(count==2 && gen==s->info.generation && tick==s->game.frame_game.counter && commands[s->info.observer].weapon==1);++native_steps;
    if(fault==13)return 0;
    if(fault==14){s->game.error_line=1;return -1;}
    ++s->game.frame_game.counter;
    if(fault==12)++s->game.frame_game.counter;
    if(fault==17)++s->info.generation;
    if(fault==21)s->game.world.query_active=1;
    if(fault==23)s->info.status=SSA_COOP_SESSION_COMPLETE;
    if(fault==15){s->info.status=SSA_COOP_SESSION_FATAL;return SSA_COOP_TRAVERSE_FATAL;}
    return 1;
}
typedef struct Budget {unsigned calls,stop;SsaCoopConnection **out;} Budget;
static int budget(void *v){Budget *b=v;CHECK(!*b->out);return ++b->calls!=b->stop;}
static int open_owner(SsaCoopConnection **out,unsigned guest,const SsaLoadControl *control){uint8_t data=0;SsaCoopConnectionConfig cfg={&data,1,&data,0x800000,0,guest,guest};
    return guest?ssa_coop_connection_join(out,&cfg,"127.0.0.1",1234,0,control):ssa_coop_connection_host(out,&cfg,0,0,control);
}
static int open_live(SsaCoopConnection **out,unsigned guest,const SsaLoadControl *control){uint8_t data=0;SsaCoopConnectionConfig cfg={&data,1,&data,0x800000,0,guest,guest};
    return guest?ssa_coop_connection_join_live(out,&cfg,"127.0.0.1",1234,0,control):ssa_coop_connection_host_live(out,&cfg,0,0,control);
}
static void live_owner(void){
    for(unsigned guest=0;guest<2;++guest){SsaCoopConnection *c=NULL;
        for(fault=1;fault<=8;++fault){CHECK(open_live(&c,guest,NULL)==-1 && !c && !sessions && !relays);++live_cases;}
        fault=0;Budget b={0,0,&c};SsaLoadControl control={budget,&b};CHECK(open_live(&c,guest,&control)==1 && b.calls==5);CHECK(ssa_coop_connection_close(&c)==1);
        for(unsigned stop=1;stop<=5;++stop){b.calls=0;b.stop=stop;CHECK(open_live(&c,guest,&control)==-1 && !c && b.calls==stop && !sessions && !relays);++live_cases;}
        CHECK(open_live(&c,guest,NULL)==1);SsaCoopMoveCommand command={0};command.weapon=1;SsaCoopConnectionInfo i;unsigned gen=2+guest;
        CHECK(ssa_coop_connection_info(c,&i)==1 && i.live && !i.stop && !i.current.tick);
        unsigned calls=relay_polls;CHECK(ssa_coop_connection_submit(c,gen+1,0,&command,0)==-1 && ssa_coop_connection_step(c,gen,1,0)==-1 && relay_polls==calls);
        active=c;CHECK(ssa_coop_connection_step(c,gen,0,0)==0);command.weapon=11;CHECK(ssa_coop_connection_submit(c,gen,0,&command,0)==-1);command.weapon=1;
        CHECK(ssa_coop_connection_submit(c,gen,0,&command,0)==1 && ssa_coop_connection_submit(c,gen,0,&command,0)==0);
        CHECK(ssa_coop_connection_step(c,gen,0,0)==1 && ssa_coop_connection_step(c,gen,0,0)==-1 && ssa_coop_connection_step(c,gen,1,0)==0);active=NULL;
        CHECK(ssa_coop_connection_info(c,&i)==1 && !i.stop && i.current.tick==1 && !i.entry.tick && i.relay.commands.tick==1);
        CHECK(ssa_coop_connection_close(&c)==1);++live_cases;
        for(unsigned mode=0;mode<18;++mode){fault=0;CHECK(open_live(&c,guest,NULL)==1);SsaNativeGame *g=ssa_coop_connection_game(c);CHECK(g);
            CHECK(ssa_coop_connection_submit(c,gen,0,&command,0)==1);unsigned steps_before=native_steps;
            switch(mode){case 0:++g->frame_game.counter;break;case 1:g->frame_game.flags=1;break;case 2:g->error_line=1;break;case 3:g->finished=1;break;
            case 4:++latest->info.observer;break;case 5:latest->info.identity[31]=1;break;case 6:g->world.query_active=1;break;
            case 7:fault=22;break;case 8:fault=18;break;case 9:fault=13;break;case 10:fault=14;break;case 11:fault=12;break;
            case 12:fault=17;break;case 13:fault=21;break;case 14:fault=20;break;case 15:fault=16;break;case 16:fault=15;break;default:fault=23;break;}
            active=c;CHECK(ssa_coop_connection_step(c,gen,0,1)==(mode==16?2:-1));active=NULL;
            CHECK(ssa_coop_connection_info(c,&i)==1 && i.stop==(mode==16?SSA_COOP_CONNECTION_FATAL:SSA_COOP_CONNECTION_FAILED));
            CHECK(!ssa_coop_connection_port(c) && ssa_coop_connection_game(c)==g && !relays && sessions==1);
            CHECK(native_steps==steps_before+(mode>=9 && mode!=14));
            if(mode==15 || mode==16)CHECK(i.current.tick==1 && g->frame_game.counter==1 && !i.entry.tick && !i.local_error);
            if(mode==7)CHECK(i.relay.failure==SSA_COOP_RELAY_NETWORK && i.agreement.failure==SSA_COOP_AGREEMENT_LEFT && !i.local_error);
            unsigned after=native_steps;CHECK(ssa_coop_connection_step(c,gen,i.current.tick,2)==-1 && ssa_coop_connection_submit(c,gen,i.current.tick,&command,2)==-1 && ssa_coop_connection_poll(c,2)==-1 && native_steps==after);
            SsaCoopConnectionInfo stopped=i;g->world.query_active=1;active=c;CHECK(ssa_coop_connection_close(&c)==-1 && c==active);active=NULL;
            CHECK(ssa_coop_connection_info(c,&i)==1 && i.stop==stopped.stop && i.local_error==stopped.local_error && i.relay.failure==stopped.relay.failure);
            fault=0;g->world.query_active=0;active=c;CHECK(ssa_coop_connection_close(&c)==1 && !c);active=NULL;CHECK(!sessions && !relays);++live_cases;
        }
    }
}
int main(void){
    for(unsigned guest=0;guest<2;++guest){
        for(fault=1;fault<=8;++fault){SsaCoopConnection *c=NULL;CHECK(open_owner(&c,guest,NULL)==-1 && !c && !sessions && !agreements);++cases;}
        fault=0;SsaCoopConnection *c=NULL;Budget b={0,0,&c};SsaLoadControl control={budget,&b};CHECK(open_owner(&c,guest,&control)==1);unsigned total=b.calls;
        CHECK(total==5 && ssa_coop_connection_close(&c)==1);
        for(unsigned stop=1;stop<=total;++stop){b.calls=0;b.stop=stop;CHECK(open_owner(&c,guest,&control)==-1 && !c && b.calls==stop && !sessions && !agreements);++cases;}
        for(unsigned mode=0;mode<10;++mode){fault=0;CHECK(open_owner(&c,guest,NULL)==1);SsaNativeGame *g=ssa_coop_connection_game(c);CHECK(g);SsaCoopConnectionInfo before,after;
            CHECK(ssa_coop_connection_info(c,&before)==1);active=c;CHECK(ssa_coop_connection_poll(c,0)==0);active=NULL;
            switch(mode){case 0:++g->frame_game.counter;break;case 1:g->frame_game.flags=1;break;case 2:g->error_line=1;break;case 3:g->finished=1;break;
            case 4:++latest->info.observer;break;case 5:latest->info.identity[31]=1;break;case 6:fault=6;break;case 7:fault=7;break;case 8:fault=8;break;default:fault=9;break;}
            active=c;CHECK(ssa_coop_connection_poll(c,1)==-1);active=NULL;
            CHECK(ssa_coop_connection_info(c,&after)==1 && !memcmp(&before.entry,&after.entry,sizeof before.entry));
            CHECK(after.agreement.state==SSA_COOP_AGREEMENT_FAILED && after.local_error==(mode!=9) && !agreements && sessions==1);
            CHECK(ssa_coop_connection_game(c)==g && ssa_coop_connection_poll(c,2)==-1);fault=0;
            g->world.query_active=1;active=c;CHECK(ssa_coop_connection_close(&c)==-1 && c==active && sessions==1);active=NULL;
            CHECK(ssa_coop_connection_info(c,&before)==1 && before.agreement.failure==after.agreement.failure && before.local_error==after.local_error);
            g->world.query_active=0;active=c;CHECK(ssa_coop_connection_close(&c)==1 && !c);active=NULL;
            CHECK(!sessions && !agreements && ssa_coop_connection_close(&c)==1);++cases;
        }
        CHECK(open_owner(&c,guest,NULL)==1);
        SsaNativeGame *g=ssa_coop_connection_game(c);g->world.query_active=1;active=c;
        CHECK(ssa_coop_connection_close(&c)==-1 && c==active);active=NULL;SsaCoopConnectionInfo i;CHECK(ssa_coop_connection_info(c,&i)==1 && i.local_error);
        g->world.query_active=0;CHECK(ssa_coop_connection_close(&c)==1);++cases;
    }
    live_owner();CHECK(!sessions && !agreements && !relays);
    printf("PASS connection owner: %u legacy cases, %u live cases, %u rejected reentry probes, %u native step calls, %u released worlds, %u released transports; service doubles for construction, cancellation, exact-once steps, postconditions, fatal/error and failed-close retention\n",cases,live_cases,probes,native_steps,session_frees,agreement_frees+relay_frees);return 0;
}
