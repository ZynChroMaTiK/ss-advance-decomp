/* A second digest round at the frozen source token. Each positive vote is
 * the canonical prospective state, including the next generation and entry.
 * All-zero is reserved for a veto, never accepted as a successful digest.
 * Wire: SSACTR01 replaces SSACHS01, then append LE32 attempt, byte action
 * (1 retry / 2 advance), three zero bytes. The digest round checks all roles,
 * source slots, stages, exact tokens, lengths and each guest's own echo. */
static const uint8_t veto[32]={0};
static int open_vote(SsaCoopChecked *c){
    const SsaCoopSessionInfo *s=&c->info.current;
    if(!c->vote)c->vote=ssa_coop_verify_open(s->players,s->observer,s->generation,s->tick,c->now);
    if(!c->vote)return stop(c,SSA_CHECKED_LOCAL);
    if(ssa_coop_verify_poll(c->vote,c->now)<0)return stop(c,SSA_CHECKED_TIMEOUT);
    return 0;
}
static void suffix(const SsaCoopChecked *c,uint8_t *p){
    for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(c->info.attempt>>(8*i));
    p[4]=(uint8_t)(c->info.state==SSA_CHECKED_FATAL?1:2);
    memset(p+5,0,3);
}
/* Reliable releases queue per slot. Early guests can only send one report
 * before the host settles. Defer decoding until the exact next phase is known. */
static int defer_report(SsaCoopChecked *c,const SsaNetEvent *e){
    if(c->info.current.observer || !e->peer || e->peer>=c->info.current.players ||
       !(c->releases&(1u<<e->peer)) || c->early_size[e->peer] || e->data[16]!=1 ||
       !((e->size==52 && !memcmp(e->data,"SSACHS01",8)) ||
         (e->size==60 && !memcmp(e->data,"SSACTR01",8))))return stop(c,SSA_CHECKED_PROTOCOL);
    memcpy(c->early[e->peer],e->data,e->size);
    c->early_size[e->peer]=(uint8_t)e->size;
    return 0;
}
static int next_packet(SsaCoopChecked *c,SsaNetEvent *e){
    for(unsigned i=1;i<c->info.current.players;++i)if(c->early_size[i] && !(c->releases&(1u<<i))){
        e->peer=i;e->size=c->early_size[i];memcpy(e->data,c->early[i],e->size);
        c->early_size[i]=0;
        return 1;
    }
    int r=ssa_coop_stream_poll(c->stream,c->now,e);
    c->info.admission=ssa_coop_agreement_info(c->stream);
    return r;
}
static int vote_receive(SsaCoopChecked *c,SsaNetEvent *e){
    if(e->peer>=c->info.current.players)return stop(c,SSA_CHECKED_PROTOCOL);
    if(c->releases&(1u<<e->peer))return defer_report(c,e);
    uint8_t expected[8];suffix(c,expected);
    if(e->size<28 || memcmp(e->data,"SSACTR01",8) || memcmp(e->data+e->size-8,expected,8))
        return stop(c,SSA_CHECKED_PROTOCOL);
    if(open_vote(c)<0)return -1;
    memcpy(e->data,"SSACHS01",8);
    if(ssa_coop_verify_receive(c->vote,e->peer,e->data,e->size-8)!=1)return stop(c,SSA_CHECKED_PROTOCOL);
    return 0;
}
static int vote_send(SsaCoopChecked *c){
    const SsaCoopSessionInfo *s=&c->info.current;
    for(unsigned i=0;i<s->players;++i){
        if(i==s->observer || (s->observer && i))continue;
        uint8_t packet[SSA_COOP_VERIFY_MESSAGE+8];size_t n=0;
        int r=ssa_coop_verify_outgoing(c->vote,i,packet,sizeof packet-8,&n);
        if(r<0)return stop(c,SSA_CHECKED_LOCAL);
        if(!r)continue;
        memcpy(packet,"SSACTR01",8);suffix(c,packet+n);
        r=ssa_coop_stream_send(c->stream,i,packet,n+8);
        if(r<0)return stop(c,SSA_CHECKED_NETWORK);
        if(!r)continue;
        if(ssa_coop_verify_sent(c->vote,i)!=1)return stop(c,SSA_CHECKED_LOCAL);
        if(!s->observer && packet[16]==4)c->releases|=1u<<i;
        if(ssa_coop_verify_info(c->vote).state>=SSA_COOP_VERIFY_MATCHED)break;
    }
    return 0;
}
static int settle_vote(SsaCoopChecked *c){
    SsaCoopCheckedInfo *a=&c->info;
    SsaCoopSessionInfo next=a->current;
    uint8_t table[SSA_MAX_PLAYERS][32];
    if(ssa_coop_verify_result(c->vote,table,next.players)!=1)return stop(c,SSA_CHECKED_LOCAL);
    a->rejected=0;
    for(unsigned i=0;i<next.players;++i)if(!memcmp(table[i],veto,32))a->rejected|=1u<<i;
    c->releases=0;
    if(a->rejected){
        discard_pending(c);
        if(a->attempt==UINT32_MAX)return stop(c,SSA_CHECKED_LOCAL);
        ++a->attempt;
        return 1;
    }
    if(ssa_coop_verify_info(c->vote).mismatches){
        /* Retain the disagreeing candidate table. Never publish either world. */
        ssa_coop_verify_close(c->round);c->round=c->vote;c->vote=NULL;
        a->verification=ssa_coop_verify_info(c->round);a->local=c->candidate;
        a->state=SSA_CHECKED_DIVERGED;discard_pending(c);return 1;
    }
    if(!c->pending || !c->prepared || ssa_coop_publish(c->session,&c->pending)!=(int)c->prepared)
        return stop(c,SSA_CHECKED_LOCAL);
    ++next.generation;
    if(c->prepared==2)next.status=SSA_COOP_SESSION_COMPLETE;
    else{
        next.status=SSA_COOP_SESSION_ACTIVE;next.tick=0;
        if(a->state==SSA_CHECKED_EXIT)++next.map;
    }
    c->world=ssa_coop_session_game(c->session);
    if(!valid_world(c,&next))return stop(c,SSA_CHECKED_LOCAL);
    a->current=next;a->attempt=a->requested=a->respawned=0;
    ssa_coop_commands_close(c->commands);c->commands=c->fresh;c->fresh=NULL;
    discard_pending(c);
    if(c->scheduled){
        int enabled=c->input.enabled;
        ssa_pc_input_enable(&c->input,0);ssa_pc_input_enable(&c->input,enabled);
        reset_selection_generation(c);c->clock_started=c->phase=0;
    }
    /* Check the published state again on the normal channel before input. */
    c->check_published=1;
    return begin_round(c);
}
static int service_vote(SsaCoopChecked *c){
    if(c->vote && open_vote(c)<0)return -1;
    for(unsigned budget=0;budget<32;++budget){
        SsaNetEvent e;
        int r=next_packet(c,&e);
        if(r<0)return stop(c,SSA_CHECKED_NETWORK);
        if(!r)break;
        if(vote_receive(c,&e)<0)return -1;
        if(ssa_coop_verify_info(c->vote).state>=SSA_COOP_VERIFY_MATCHED)break;
    }
    if(!c->vote)return 1;
    if(ssa_coop_verify_info(c->vote).state<SSA_COOP_VERIFY_MATCHED && vote_send(c)<0)return -1;
    return ssa_coop_verify_info(c->vote).state>=SSA_COOP_VERIFY_MATCHED?settle_vote(c):1;
}
int ssa_coop_checked_transition(SsaCoopChecked *c,uint32_t gen,uint32_t tick,
                                uint32_t attempt,unsigned accept,uint64_t now,const SsaLoadControl *control){
    if(!c || c->busy || !frozen(c) || !attempt || accept>1 || c->info.attempt!=attempt ||
       gen!=c->info.current.generation || tick!=c->info.current.tick)return -1;
    if(ssa_coop_checked_poll(c,now)!=1 || !frozen(c) || c->info.attempt!=attempt)return -1;
    if(c->info.voted)return 0;
    if(open_vote(c)<0)return -1;
    SsaCoopDigest before;
    if(ssa_coop_session_digest(c->session,gen,tick,&before)!=1 || memcmp(before.value,c->info.local.value,32))
        return stop(c,SSA_CHECKED_DRIFT);
    c->busy=1;
    if(accept){
        int r=ssa_coop_prepare(c->session,gen,tick,c->info.state==SSA_CHECKED_EXIT,control,&c->pending,&c->candidate);
        if(r==1)c->fresh=ssa_coop_commands_open(c->info.current.players,c->info.current.observer,gen+1,0);
        if((r==2 || (r==1 && c->fresh)) && memcmp(c->candidate.value,veto,32))c->prepared=(unsigned)r;
        else{
            ssa_coop_discard(&c->pending);
            ssa_coop_commands_close(c->fresh);c->fresh=NULL;
        }
    }
    c->busy=0;
    if(ssa_coop_verify_submit(c->vote,c->prepared?c->candidate.value:veto)!=1)return stop(c,SSA_CHECKED_LOCAL);
    c->info.voted=1;
    return c->prepared?1:2;
}
