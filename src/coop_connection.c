#include "ssa/coop_connection.h"
#include <stdlib.h>
#include <string.h>
struct SsaCoopConnection {
    SsaCoopSession *session;SsaCoopAgreement *agreement;SsaNativeGame *world;
    SsaCoopRelay *relay;
    SsaCoopConnectionInfo info;unsigned busy;
};
static int snapshot_valid(SsaCoopConnection *c,const SsaCoopSessionInfo *a){
    SsaCoopSessionInfo s;SsaCoopMusicInfo m;
    if(ssa_coop_session_info(c->session,&s)!=1 || ssa_coop_session_music_info(c->session,&m)!=1 ||
       ssa_coop_session_game(c->session)!=c->world || !c->world || c->world->finished || c->world->error_line ||
       (c->world->frame_game.flags&1) || m.suspended!=(unsigned)(a->status!=SSA_COOP_SESSION_ACTIVE))return 0;
    return s.generation==a->generation && s.tick==a->tick && s.status==a->status && s.map==a->map &&
        s.observer==a->observer && s.players==a->players && s.friendly_fire==a->friendly_fire &&
        s.player_lifecycle==a->player_lifecycle && !memcmp(s.identity,a->identity,sizeof s.identity);
}
static int entry_valid(SsaCoopConnection *c){return snapshot_valid(c,c->info.live?&c->info.current:&c->info.entry);}
static void cache_relay(SsaCoopConnection *c){if(c->relay){c->info.relay=ssa_coop_relay_info(c->relay);c->info.agreement=c->info.relay.agreement;}}
static void disconnect(SsaCoopConnection *c){ssa_coop_agreement_close(c->agreement);c->agreement=NULL;ssa_coop_relay_close(c->relay);c->relay=NULL;}
static int local_failure(SsaCoopConnection *c){
    if(!c->info.stop){
        c->info.stop=SSA_COOP_CONNECTION_FAILED;
        if(c->info.agreement.state!=SSA_COOP_AGREEMENT_FAILED){c->info.local_error=1;
            if(c->relay){ssa_coop_relay_fail(c->relay);cache_relay(c);}c->info.agreement.state=SSA_COOP_AGREEMENT_FAILED;}
    }
    disconnect(c);return -1;
}
static int open_connection(SsaCoopConnection **out,const SsaCoopConnectionConfig *config,const char *ip,uint16_t port,uint64_t now,const SsaLoadControl *control,unsigned host,unsigned live){
    SsaCoopConnection *c;SsaCoopAgreementDescriptor descriptor;
    if(!out || *out || !config || !config->package || !config->package_size || !config->rom || config->rom_size!=0x800000 ||
       config->map>=16 || config->friendly_fire>1 || config->observer>=SSA_MAX_PLAYERS ||
       (host?config->observer!=0:!config->observer || !ip || !port) || !ssa_load_continue(control))return -1;
    c=calloc(1,sizeof *c);if(!c)return -1;c->info.live=live;
    if(ssa_coop_session_open(&c->session,config->package,config->package_size,config->map,config->observer,config->rom,config->rom_size,control)!=1 ||
       ssa_coop_session_lifecycle_start(c->session,1,0)!=1 || ssa_coop_session_info(c->session,&c->info.entry)!=1 ||
       ssa_coop_session_friendly_fire_set(c->session,c->info.entry.generation,0,config->friendly_fire)!=1 ||
       ssa_coop_session_info(c->session,&c->info.entry)!=1 || ssa_coop_agreement_describe(c->session,&descriptor)!=1)goto fail;
    c->world=ssa_coop_session_game(c->session);c->info.current=c->info.entry;
    if(!entry_valid(c) || !ssa_load_continue(control))goto fail;
    if(live){c->relay=host?ssa_coop_relay_host(port,&descriptor,now):ssa_coop_relay_join(ip,port,&descriptor,config->observer,now);if(!c->relay)goto fail;cache_relay(c);}
    else{c->agreement=host?ssa_coop_agreement_host(port,&descriptor,now):ssa_coop_agreement_join(ip,port,&descriptor,config->observer,now);if(!c->agreement)goto fail;c->info.agreement=ssa_coop_agreement_info(c->agreement);}
    if(!ssa_load_continue(control) || *out)goto fail;
    *out=c;return 1;
fail:
    disconnect(c);
    /* Provisional world is never exposed to a callback or caller, and native
     * construction/setters return idle. Its normal close therefore cannot be busy. */
    (void)ssa_coop_session_close(&c->session);free(c);return -1;
}
int ssa_coop_connection_host(SsaCoopConnection **out,const SsaCoopConnectionConfig *config,uint16_t port,uint64_t now,const SsaLoadControl *control){return open_connection(out,config,NULL,port,now,control,1,0);}
int ssa_coop_connection_join(SsaCoopConnection **out,const SsaCoopConnectionConfig *config,const char *ip,uint16_t port,uint64_t now,const SsaLoadControl *control){return open_connection(out,config,ip,port,now,control,0,0);}
int ssa_coop_connection_host_live(SsaCoopConnection **out,const SsaCoopConnectionConfig *config,uint16_t port,uint64_t now,const SsaLoadControl *control){return open_connection(out,config,NULL,port,now,control,1,1);}
int ssa_coop_connection_join_live(SsaCoopConnection **out,const SsaCoopConnectionConfig *config,const char *ip,uint16_t port,uint64_t now,const SsaLoadControl *control){return open_connection(out,config,ip,port,now,control,0,1);}
uint16_t ssa_coop_connection_port(const SsaCoopConnection *c){return c && !c->busy?(c->info.live?ssa_coop_relay_port(c->relay):ssa_coop_agreement_port(c->agreement)):0;}
int ssa_coop_connection_info(const SsaCoopConnection *c,SsaCoopConnectionInfo *out){if(!c || !out)return -1;*out=c->info;return 1;}
SsaNativeGame *ssa_coop_connection_game(SsaCoopConnection *c){return c && !c->busy?c->world:NULL;}
static int live_poll(SsaCoopConnection *c,uint64_t now){
    if(!entry_valid(c))return local_failure(c);
    int r=ssa_coop_relay_poll(c->relay,now);cache_relay(c);
    if(r<0){c->info.stop=SSA_COOP_CONNECTION_FAILED;disconnect(c);return -1;}
    const SsaCoopCommandInfo *i=&c->info.relay.commands;const SsaCoopSessionInfo *s=&c->info.current;
    if(!entry_valid(c) || i->generation!=s->generation || i->tick!=s->tick || i->players!=s->players || i->local!=s->observer)return local_failure(c);
    return 0;
}
int ssa_coop_connection_poll(SsaCoopConnection *c,uint64_t now){
    if(!c || c->busy || c->info.stop || c->info.agreement.state==SSA_COOP_AGREEMENT_FAILED)return -1;
    c->busy=1;
    if(c->info.live){int result=live_poll(c,now);c->busy=0;return result;}
    if(!entry_valid(c)){(void)local_failure(c);c->busy=0;return -1;}
    int result=ssa_coop_agreement_poll(c->agreement,now);
    c->info.agreement=ssa_coop_agreement_info(c->agreement);
    if(result<0){c->info.stop=SSA_COOP_CONNECTION_FAILED;disconnect(c);}
    c->busy=0;return result;
}
static int live_token(const SsaCoopConnection *c,uint32_t generation,uint32_t tick){return c && !c->busy && c->info.live && !c->info.stop && generation==c->info.current.generation && tick==c->info.current.tick;}
int ssa_coop_connection_submit(SsaCoopConnection *c,uint32_t generation,uint32_t tick,const SsaCoopMoveCommand *command,uint64_t now){
    if(!live_token(c,generation,tick) || !command)return -1;
    c->busy=1;int result=live_poll(c,now);
    if(!result){result=ssa_coop_relay_submit(c->relay,generation,tick,command);cache_relay(c);}
    c->busy=0;return result;
}
int ssa_coop_connection_step(SsaCoopConnection *c,uint32_t generation,uint32_t tick,uint64_t now){
    if(!live_token(c,generation,tick))return -1;
    c->busy=1;int result=-1;SsaCoopMoveCommand commands[SSA_MAX_PLAYERS];
    if(live_poll(c,now)<0)goto done;
    result=ssa_coop_relay_take(c->relay,commands,c->info.current.players);cache_relay(c);
    if(!result)goto done;
    if(result!=1 || tick==UINT32_MAX){result=local_failure(c);goto done;}
    result=ssa_coop_session_step(c->session,generation,tick,commands,c->info.current.players);
    if(result!=1 && result!=SSA_COOP_TRAVERSE_FATAL){result=local_failure(c);goto done;}
    SsaCoopSessionInfo expected=c->info.current;expected.tick=tick+1;expected.status=result==1?SSA_COOP_SESSION_ACTIVE:SSA_COOP_SESSION_FATAL;
    if(!snapshot_valid(c,&expected)){result=local_failure(c);goto done;}
    c->info.current=expected;
    if(ssa_coop_relay_commit(c->relay,generation,tick)!=1){cache_relay(c);result=local_failure(c);goto done;}
    cache_relay(c);
    if(result==SSA_COOP_TRAVERSE_FATAL || expected.tick==UINT32_MAX){c->info.stop=result==SSA_COOP_TRAVERSE_FATAL?SSA_COOP_CONNECTION_FATAL:SSA_COOP_CONNECTION_EXHAUSTED;disconnect(c);}
done:
    c->busy=0;return result;
}
int ssa_coop_connection_close(SsaCoopConnection **handle){
    if(!handle)return -1;
    SsaCoopConnection *c=*handle;if(!c)return 1;if(c->busy)return -1;
    c->busy=1;disconnect(c);
    if(ssa_coop_session_close(&c->session)!=1){(void)local_failure(c);c->busy=0;return -1;}
    free(c);*handle=NULL;return 1;
}
