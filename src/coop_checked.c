#include "ssa/coop_checked.h"
#include "coop_agreement_internal.h"
#include "coop_transition_internal.h"
#ifdef _WIN32
#include "coop_audio_win32.h"
#endif
#include <stdlib.h>
#include <string.h>

struct SsaCoopChecked {
    SsaCoopSession *session;
    SsaNativeGame *world;
    SsaCoopAgreement *stream;
    SsaCoopCommands *commands;
    SsaCoopVerify *round,*ahead;
    SsaCoopVerify *vote;
    SsaCoopTransition *pending;
    SsaCoopCommands *fresh;
    SsaCoopDigest candidate;
    unsigned prepared,check_published;
    /* One early report per released guest, never commands or asset bytes. */
    uint8_t early[SSA_MAX_PLAYERS][60],early_size[SSA_MAX_PLAYERS];
    SsaCoopCheckedInfo info;
    uint64_t now,started;
    unsigned busy,hashed,bundles,releases,requests;
    SsaPcInput input;
    uint64_t sample_time;
    unsigned scheduled,weapon,variant,aim_mode,phase,clock_started;
    unsigned previous_weapon,previous_variant,selection_generation;
    SsaCoopAudioDevice *device;
#ifdef _WIN32
    SsaCoopWin32Audio *wave;
#endif
};
static void reset_selection_generation(SsaCoopChecked *c){
    c->weapon=c->variant=c->previous_weapon=c->previous_variant=0;
    c->selection_generation=c->info.current.generation;
}
#include "coop_checked_audio.inc"

static void disconnect(SsaCoopChecked *c){
    ssa_coop_agreement_close(c->stream);
    c->stream=NULL;
}
static int frozen(const SsaCoopChecked *c){
    return c->info.state==SSA_CHECKED_FATAL || c->info.state==SSA_CHECKED_EXIT;
}
static void discard_pending(SsaCoopChecked *c){
    ssa_coop_discard(&c->pending);
    ssa_coop_commands_close(c->fresh);c->fresh=NULL;
    ssa_coop_verify_close(c->vote);c->vote=NULL;
    c->prepared=c->info.voted=0;
}
static int stop(SsaCoopChecked *c,unsigned reason){
    if(c->info.state<SSA_CHECKED_DIVERGED || frozen(c)){
        c->info.state=SSA_CHECKED_FAILED;
        c->info.failure=reason;
        if(c->round)c->info.verification=ssa_coop_verify_info(c->round);
        discard_pending(c);
    }
    disconnect(c);
    audio_suspend(c);
    return -1;
}
static void destroy(SsaCoopChecked *c){
    ssa_coop_commands_close(c->commands);
    ssa_coop_verify_close(c->round);
    ssa_coop_verify_close(c->ahead);
    free(c);
}
int ssa_coop_checked_close(SsaCoopChecked **handle){
    if(!handle)return -1;
    SsaCoopChecked *c=*handle;
    if(!c)return 1;
    if(c->busy)return -1;
    c->busy=1;
    disconnect(c);
    discard_pending(c);
    if(audio_release(c)!=1 || ssa_coop_session_close(&c->session)!=1){
        (void)stop(c,SSA_CHECKED_LOCAL);
        c->busy=0;
        return -1;
    }
    destroy(c);
    *handle=NULL;
    return 1;
}
static int valid_world(SsaCoopChecked *c,const SsaCoopSessionInfo *expected){
    SsaCoopSessionInfo s;
    SsaCoopMusicInfo music;
    return c->world && ssa_coop_session_game(c->session)==c->world &&
        !c->world->error_line && !c->world->finished && !(c->world->frame_game.flags&1) &&
        ssa_coop_session_music_info(c->session,&music)==1 &&
        music.suspended==(unsigned)(expected->status!=SSA_COOP_SESSION_ACTIVE) &&
        ssa_coop_session_info(c->session,&s)==1 &&
        s.generation==expected->generation && s.tick==expected->tick &&
        s.status==expected->status && s.players==expected->players &&
        s.observer==expected->observer && s.map==expected->map &&
        s.player_lifecycle==expected->player_lifecycle && s.friendly_fire==expected->friendly_fire &&
        !memcmp(s.identity,expected->identity,32);
}
static int checked_open(SsaCoopChecked **out,const SsaCoopConnectionConfig *cfg,const char *ip,
                          uint16_t port,uint64_t now,const SsaLoadControl *control,SsaCoopLobby *lobby){
    if(!out || *out || !cfg || !cfg->package || !cfg->package_size || !cfg->rom ||
       cfg->rom_size!=0x800000 || cfg->map>=16 || cfg->observer>=SSA_MAX_PLAYERS ||
       cfg->friendly_fire>1 || (ip?(!port || !cfg->observer):cfg->observer!=0) ||
       !ssa_load_continue(control))return -1;
    SsaCoopChecked *c=calloc(1,sizeof *c);
    if(!c)return -1;
    SsaCoopAgreementDescriptor descriptor;
    SsaCoopSessionInfo *s=&c->info.current;
    if(ssa_coop_session_open(&c->session,cfg->package,cfg->package_size,cfg->map,cfg->observer,
                             cfg->rom,cfg->rom_size,control)!=1 ||
       ssa_coop_session_lifecycle_start(c->session,1,0)!=1 ||
       ssa_coop_session_friendly_fire_set(c->session,2,0,cfg->friendly_fire)!=1 ||
       ssa_coop_session_info(c->session,s)!=1 ||
       ssa_coop_agreement_describe(c->session,&descriptor)!=1)goto fail;
    if(lobby && cfg->map!=ssa_coop_session_initial_map(c->session))goto fail;
    c->world=ssa_coop_session_game(c->session);
    if(!valid_world(c,s) || !ssa_load_continue(control))goto fail;
    c->commands=ssa_coop_commands_open(s->players,s->observer,s->generation,s->tick);
    if(!c->commands)goto fail;
    if(!ssa_load_continue(control) || *out)goto fail;
    c->stream=lobby?ssa_coop_checked_stream_lobby(lobby,&descriptor,now):
        ssa_coop_checked_stream(ip,port,&descriptor,s->observer,now);
    if(!c->stream)goto fail;
    c->info.admission=ssa_coop_agreement_info(c->stream);
    c->now=c->started=now;
    *out=c;
    return 1;
fail:
    (void)ssa_coop_checked_close(&c);
    return -1;
}
int ssa_coop_checked_open(SsaCoopChecked **out,const SsaCoopConnectionConfig *cfg,const char *ip,
                          uint16_t port,uint64_t now,const SsaLoadControl *control){
    return checked_open(out,cfg,ip,port,now,control,NULL);
}
int ssa_coop_checked_open_lobby(SsaCoopChecked **out,const SsaCoopConnectionConfig *cfg,
                                SsaCoopLobby *lobby,uint64_t now,const SsaLoadControl *control){
    SsaCoopLobbyInfo info=ssa_coop_lobby_info(lobby);
    if(!cfg || info.state!=SSA_COOP_LOBBY_STARTING || cfg->observer!=info.local ||
       cfg->friendly_fire!=info.config.friendly_fire)return -1;
    return checked_open(out,cfg,info.host?NULL:"lobby",1,now,control,lobby);
}
uint16_t ssa_coop_checked_port(const SsaCoopChecked *c){
    return c && !c->busy && c->stream?ssa_coop_agreement_port(c->stream):0;
}
int ssa_coop_checked_info(const SsaCoopChecked *c,SsaCoopCheckedInfo *out){
    if(!c || !out || c->busy)return -1;
    *out=c->info;
    return 1;
}
int ssa_coop_checked_table(const SsaCoopChecked *c,uint8_t (*out)[32],unsigned count){
    if(!c || !out || c->busy || count!=c->info.current.players)return -1;
    return c->round?ssa_coop_verify_result(c->round,out,count):0;
}
SsaNativeGame *ssa_coop_checked_game(SsaCoopChecked *c){return c && !c->busy?c->world:NULL;}

static int begin_round(SsaCoopChecked *c){
    const SsaCoopSessionInfo *s=&c->info.current;
    ssa_coop_verify_close(c->round);
    c->round=c->ahead;
    c->ahead=NULL;
    if(!c->round)c->round=ssa_coop_verify_open(s->players,s->observer,s->generation,s->tick,c->now);
    if(!c->round)return stop(c,SSA_CHECKED_LOCAL);
    c->info.verification=ssa_coop_verify_info(c->round);
    if(c->info.verification.generation!=s->generation || c->info.verification.tick!=s->tick)
        return stop(c,SSA_CHECKED_PROTOCOL);
    c->info.submitted=c->hashed=c->releases=c->bundles=c->requests=0;
    memset(&c->info.local,0,sizeof c->info.local);
    c->started=c->now;
    c->info.state=SSA_CHECKED_VERIFYING;
    return 0;
}
#include "coop_checked_transition.inc"
/* The checked stream uses bit 4 of the row flags for a slot's explicit respawn request.
 * Strip the extension before invoking the stricter unmodified v2 codec. */
static int receive_rows(SsaCoopChecked *c,SsaNetEvent *e){
    const SsaCoopSessionInfo *s=&c->info.current;
    unsigned rows=s->observer?s->players:1,mask=0,stride=ssa_coop_commands_row_size(e->data,e->size);
    if(!stride || e->size!=SSA_COOP_COMMAND_HEADER+rows*stride)return stop(c,SSA_CHECKED_PROTOCOL);
    for(unsigned i=0;i<rows;++i){
        unsigned slot=s->observer?i:e->peer;
        uint8_t *flags=e->data+SSA_COOP_COMMAND_HEADER+i*stride+6;
        if(*flags&16){
            if(c->world->players[slot].inventory.health>0)return stop(c,SSA_CHECKED_PROTOCOL);
            mask|=1u<<slot;
            *flags&=0xef;
        }
    }
    if(s->observer && ((mask^c->requests)&(1u<<s->observer)))return stop(c,SSA_CHECKED_PROTOCOL);
    if(ssa_coop_commands_receive(c->commands,e->peer,e->data,e->size)!=1)return stop(c,SSA_CHECKED_PROTOCOL);
    c->requests|=mask;
    return 0;
}
static int receive(SsaCoopChecked *c,SsaNetEvent *e){
    const SsaCoopSessionInfo *s=&c->info.current;
    if(e->peer>=s->players)return stop(c,SSA_CHECKED_PROTOCOL);
    unsigned bit=1u<<e->peer;
    if(!memcmp(e->data,"SSACTR01",8)){
        if(c->info.state!=SSA_CHECKED_VERIFYING || ssa_coop_verify_info(c->round).mismatches ||
           (s->status!=SSA_COOP_SESSION_FATAL && !ssa_coop_session_at_exit(c->session)))
            return stop(c,SSA_CHECKED_PROTOCOL);
        return defer_report(c,e);
    }
    if(!memcmp(e->data,"SSACHS01",8)){
        SsaCoopVerify *v=c->round;
        if(c->info.state==SSA_CHECKED_INPUT){
            /* A guest can finish a queued bundle while the host is waiting to
             * step. Only its next report is legal. The host has not hashed yet. */
            if(s->observer || !(c->bundles&bit) || s->tick==UINT32_MAX)return stop(c,SSA_CHECKED_PROTOCOL);
            if(!c->ahead){
                /* Each successful request increments generation once. The
                 * exact outcome is checked again after the host's own step. */
                uint32_t generation=0;
                for(unsigned i=0;i<4;++i)generation|=(uint32_t)e->data[8+i]<<(8*i);
                unsigned limit=0;
                for(unsigned m=c->requests;m;m>>=1)limit+=m&1;
                if(generation<s->generation || generation-s->generation>limit)return stop(c,SSA_CHECKED_PROTOCOL);
                c->ahead=ssa_coop_verify_open(s->players,0,generation,s->tick+1,c->now);
            }
            v=c->ahead;
            if(!v)return stop(c,SSA_CHECKED_LOCAL);
        }
        if(ssa_coop_verify_poll(v,c->now)<0)return stop(c,SSA_CHECKED_TIMEOUT);
        if(ssa_coop_verify_receive(v,e->peer,e->data,e->size)!=1)return stop(c,SSA_CHECKED_PROTOCOL);
    }else{
        /* A released guest can submit while another release is backpressured.
         * The host still cannot send bundles or execute until all are queued. */
        if(c->info.state!=SSA_CHECKED_INPUT &&
           (s->observer || !(c->releases&bit) || ssa_coop_verify_info(c->round).mismatches ||
            s->status!=SSA_COOP_SESSION_ACTIVE || ssa_coop_session_at_exit(c->session)))
            return stop(c,SSA_CHECKED_PROTOCOL);
        return receive_rows(c,e);
    }
    return 0;
}
static int send_packets(SsaCoopChecked *c){
    const SsaCoopSessionInfo *s=&c->info.current;
    int check=c->info.state==SSA_CHECKED_VERIFYING;
    for(unsigned i=0;i<s->players;++i){
        if(i==s->observer || (s->observer && i))continue;
        uint8_t packet[SSA_COOP_VERIFY_MESSAGE];
        size_t n=0;
        int r=check?ssa_coop_verify_outgoing(c->round,i,packet,sizeof packet,&n):
                    ssa_coop_commands_outgoing(c->commands,i,packet,sizeof packet,&n);
        if(r<0)return stop(c,SSA_CHECKED_LOCAL);
        if(!r)continue;
        if(!check){
            unsigned rows=s->observer?1:s->players,stride=ssa_coop_commands_row_size(packet,n);
            for(unsigned j=0;j<rows;++j)if(c->requests&(1u<<(s->observer?s->observer:j)))
                packet[SSA_COOP_COMMAND_HEADER+j*stride+6]|=16;
        }
        r=ssa_coop_stream_send(c->stream,i,packet,n);
        if(r<0)return stop(c,SSA_CHECKED_NETWORK);
        if(!r)continue;
        if(check){
            if(ssa_coop_verify_sent(c->round,i)!=1)return stop(c,SSA_CHECKED_LOCAL);
            if(!s->observer && packet[16]==4)c->releases|=1u<<i;
            if(ssa_coop_verify_info(c->round).state>=SSA_COOP_VERIFY_MATCHED)break;
        }else{
            if(ssa_coop_commands_sent(c->commands,i)!=1)return stop(c,SSA_CHECKED_LOCAL);
            if(!s->observer)c->bundles|=1u<<i;
        }
    }
    return 0;
}
static int service(SsaCoopChecked *c,uint64_t now){
    const SsaCoopSessionInfo *s=&c->info.current;
    if(c->info.state==SSA_CHECKED_FAILED)return -1;
    if(c->info.state>=SSA_CHECKED_DIVERGED && !frozen(c)){
        /* The final reliable release can still need retransmission. Keep the
         * frozen result even if the transport subsequently closes. */
        SsaNetEvent ignored;
        if(c->stream && now>=c->now){
            c->now=now;
            if(ssa_coop_stream_poll(c->stream,now,&ignored)!=0)disconnect(c);
        }
        return 1;
    }
    if(now<c->now)return stop(c,SSA_CHECKED_CLOCK);
    c->now=now;
    if(!valid_world(c,s))return stop(c,SSA_CHECKED_LOCAL);
    if(frozen(c))return service_vote(c);
    if((c->round && ssa_coop_verify_poll(c->round,now)<0) ||
       (c->ahead && ssa_coop_verify_poll(c->ahead,now)<0) ||
       now-c->started>=30000)return stop(c,SSA_CHECKED_TIMEOUT);
    for(unsigned budget=0;budget<32;++budget){
        SsaNetEvent e;
        int r=next_packet(c,&e);
        if(r<0)return stop(c,SSA_CHECKED_NETWORK);
        if(c->info.state==SSA_CHECKED_ADMITTING &&
           (r || c->info.admission.state==SSA_COOP_AGREEMENT_AGREED)){
            if(begin_round(c)<0)return -1;
        }
        if(!r)break;
        if(receive(c,&e)<0)return -1;
        if(c->info.state==SSA_CHECKED_VERIFYING && ssa_coop_verify_info(c->round).state>=SSA_COOP_VERIFY_MATCHED)break;
    }
    if(c->info.admission.state!=SSA_COOP_AGREEMENT_AGREED)return 0;
    if(c->info.state==SSA_CHECKED_VERIFYING){
        if(!c->hashed){
            if(ssa_coop_session_digest(c->session,s->generation,s->tick,&c->info.local)!=1)return stop(c,SSA_CHECKED_LOCAL);
            if(c->check_published && memcmp(c->candidate.value,c->info.local.value,32))return stop(c,SSA_CHECKED_DRIFT);
            c->check_published=0;
            if(ssa_coop_verify_submit(c->round,c->info.local.value)!=1)return stop(c,SSA_CHECKED_LOCAL);
            c->hashed=1;
        }
        if(ssa_coop_verify_info(c->round).state<SSA_COOP_VERIFY_MATCHED && send_packets(c)<0)return -1;
        c->info.verification=ssa_coop_verify_info(c->round);
        if(c->info.verification.state<SSA_COOP_VERIFY_MATCHED)return 0;
        if(c->info.verification.state==SSA_COOP_VERIFY_DIVERGED)c->info.state=SSA_CHECKED_DIVERGED;
        else if(s->status==SSA_COOP_SESSION_COMPLETE)c->info.state=SSA_CHECKED_COMPLETE;
        else if(s->status==SSA_COOP_SESSION_FATAL)c->info.state=SSA_CHECKED_FATAL;
        else if(ssa_coop_session_at_exit(c->session))c->info.state=SSA_CHECKED_EXIT;
        else if(s->tick==UINT32_MAX)c->info.state=SSA_CHECKED_EXHAUSTED;
        else c->info.state=SSA_CHECKED_INPUT;
        if(frozen(c)){
            c->releases=0;c->info.attempt=1;c->info.rejected=0;
        }
        c->started=now;
        return c->info.state==SSA_CHECKED_INPUT?0:1;
    }
    return send_packets(c);
}
int ssa_coop_checked_poll(SsaCoopChecked *c,uint64_t now){
    if(!c || c->busy)return -1;
    c->busy=1;
    int r=service(c,now);
    if(audio_attached(c)){
        /* Audio transport is local. Ordinary peer/input/checksum waits must
         * not stop its sample clock; gameplay still waits for agreement.
         * Actual exits, wipes and terminal failures retain their flush. */
        if(c->info.state==SSA_CHECKED_INPUT ||
           (c->info.state==SSA_CHECKED_VERIFYING && c->info.current.status==SSA_COOP_SESSION_ACTIVE &&
            !ssa_coop_session_at_exit(c->session)))audio_pump(c);
        else if(c->info.state>=SSA_CHECKED_DIVERGED)audio_suspend(c);
    }
    c->busy=0;
    return r;
}
static int token(const SsaCoopChecked *c,uint32_t gen,uint32_t tick){
    return c && !c->busy && c->info.state<SSA_CHECKED_DIVERGED &&
           c->info.current.generation==gen && c->info.current.tick==tick;
}
static int submit(SsaCoopChecked *c,uint32_t gen,uint32_t tick,
                            const SsaCoopMoveCommand *cmd,uint64_t now,unsigned respawn){
    if(!token(c,gen,tick) || !cmd || ssa_coop_checked_poll(c,now)!=0)return -1;
    if(c->info.state!=SSA_CHECKED_INPUT)return 0;
    unsigned slot=c->info.current.observer;
    if(respawn && c->world->players[slot].inventory.health>0)return -1;
    int r=ssa_coop_commands_submit(c->commands,cmd);
    if(r==1){
        c->info.submitted=1;
        if(respawn)c->requests|=1u<<slot;
    }
    return r;
}
static int step(SsaCoopChecked *c,uint32_t gen,uint32_t tick,uint64_t now){
    if(!token(c,gen,tick) || ssa_coop_checked_poll(c,now)!=0)return -1;
    if(c->info.state!=SSA_CHECKED_INPUT)return 0;
    SsaCoopSessionInfo next=c->info.current;
    SsaCoopMoveCommand batch[SSA_MAX_PLAYERS];
    int r=ssa_coop_commands_take(c->commands,batch,next.players);
    if(!r)return 0;
    if(r!=1 || tick==UINT32_MAX)return stop(c,SSA_CHECKED_LOCAL);
    SsaCoopDigest current;
    if(ssa_coop_session_digest(c->session,gen,tick,&current)!=1)return stop(c,SSA_CHECKED_LOCAL);
    if(memcmp(current.value,c->info.local.value,32))return stop(c,SSA_CHECKED_DRIFT);
    c->busy=1;
    r=ssa_coop_session_step(c->session,gen,tick,batch,next.players);
    c->busy=0;
    if(r!=1 && r!=SSA_COOP_TRAVERSE_FATAL)return stop(c,SSA_CHECKED_LOCAL);
    next.tick++;
    if(r==SSA_COOP_TRAVERSE_FATAL)next.status=SSA_COOP_SESSION_FATAL;
    if(!valid_world(c,&next))return stop(c,SSA_CHECKED_LOCAL);
    c->info.current=next;
    if(ssa_coop_commands_commit(c->commands,gen,tick)!=1)return stop(c,SSA_CHECKED_LOCAL);
    c->info.requested=c->requests;
    c->info.respawned=0;
    if(r==1 && next.tick!=UINT32_MAX && c->requests){
        for(unsigned i=0;i<next.players;++i)if(c->requests&(1u<<i)){
            c->busy=1;
            int result=ssa_coop_session_respawn(c->session,next.generation,next.tick,i);
            c->busy=0;
            if(result<0)return stop(c,SSA_CHECKED_LOCAL);
            if(!result)continue;
            ++next.generation;
            if(!valid_world(c,&next))return stop(c,SSA_CHECKED_LOCAL);
            c->info.current=next;
            c->info.respawned|=1u<<i;
        }
        if(next.generation!=gen){
            SsaCoopCommands *fresh=ssa_coop_commands_open(next.players,next.observer,next.generation,next.tick);
            if(!fresh)return stop(c,SSA_CHECKED_LOCAL);
            ssa_coop_commands_close(c->commands);
            c->commands=fresh;
        }
    }
    if(begin_round(c)<0)return -1;
    /* Retire old-generation PCM at real lifecycle boundaries. Ordinary
     * verification continues this client's audio independently of its peers. */
    if(audio_attached(c) && (next.generation!=gen || next.status!=SSA_COOP_SESSION_ACTIVE ||
       ssa_coop_session_at_exit(c->session)))audio_suspend(c);
    return r;
}
int ssa_coop_checked_submit(SsaCoopChecked *c,uint32_t gen,uint32_t tick,
                            const SsaCoopMoveCommand *cmd,uint64_t now){
    return c && !c->scheduled?submit(c,gen,tick,cmd,now,0):-1;
}
int ssa_coop_checked_respawn(SsaCoopChecked *c,uint32_t gen,uint32_t tick,uint64_t now){
    SsaCoopMoveCommand neutral={0};
    return c && !c->scheduled?submit(c,gen,tick,&neutral,now,1):-1;
}
int ssa_coop_checked_step(SsaCoopChecked *c,uint32_t gen,uint32_t tick,uint64_t now){
    return c && !c->scheduled?step(c,gen,tick,now):-1;
}

#include "coop_checked_frame.inc"

int ssa_coop_checked_ping(const SsaCoopChecked *c,unsigned player,unsigned *ms){return c?ssa_coop_stream_ping(c->stream,player,ms):0;}
