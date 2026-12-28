/* Included by the Windows checked-owner test. A separate direct session drives
 * the PCM reference. Only the host owns a device, the other observer is silent. */
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"checked audio line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static SsaCoopCheckedAudioInfo output_info(SsaCoopChecked *c){
    SsaCoopCheckedAudioInfo a;
    CHECK(ssa_coop_checked_audio_info(c,&a)==1);
    const SsaCoopSoundInfo *s=&a.sounds;
    CHECK(a.music.enabled && a.music.gameplay_music && !a.native_error && !a.device.error &&
          s->enabled && s->footsteps_enabled && s->player_sounds_enabled && s->enemy_sounds_enabled &&
          s->mover_sounds_enabled && s->damage_sounds_enabled && s->effect_sounds_enabled &&
          !s->error && !s->footsteps_error && !s->player_sounds_error && !s->enemy_sounds_error &&
          !s->mover_sounds_error && !s->damage_sounds_error && !s->effect_sounds_error);
    return a;
}
typedef struct OutputProbe {
    SsaCoopSession *reference;
    SsaCoopChecked *owner;
    unsigned ready,failed,closed,resets,gain,writes;
    const int16_t *buffers[SSA_COOP_AUDIO_BUFFER_LIMIT];
    int16_t copy[SSA_COOP_AUDIO_BUFFER_LIMIT][960];
} OutputProbe;
static void output_guard(OutputProbe *p){
    SsaCoopCheckedAudioInfo a;
    CHECK(!ssa_coop_checked_game(p->owner) && ssa_coop_checked_poll(p->owner,0)==-1 &&
          ssa_coop_checked_audio_info(p->owner,&a)==-1 && ssa_coop_checked_audio_gain(p->owner,100)==-1 &&
          ssa_coop_checked_audio_close(p->owner)==-1 && ssa_coop_checked_close(&p->owner)==-1);
    for(unsigned i=0;i<SSA_COOP_AUDIO_BUFFER_LIMIT;++i)if(p->buffers[i])CHECK(!memcmp(p->buffers[i],p->copy[i],sizeof p->copy[i]));
}
static int output_reset(void *v){
    OutputProbe *p=v;output_guard(p);++p->resets;p->ready=0;
    for(unsigned i=0;i<SSA_COOP_AUDIO_BUFFER_LIMIT;++i)p->buffers[i]=NULL;
    return 1;
}
static int output_close(void *v){
    OutputProbe *p=v;output_guard(p);
    if(++p->closed==1)return -1;
    return output_reset(p);
}
static int output_ready(void *v,unsigned slot){
    OutputProbe *p=v;output_guard(p);
    if(!(p->ready&(1u<<slot)))return 0;
    p->buffers[slot]=NULL;p->ready&=~(1u<<slot);return 1;
}
static int output_write(void *v,unsigned slot,const int16_t *pcm,unsigned frames){
    OutputProbe *p=v;output_guard(p);
    CHECK(frames==480 && !p->buffers[slot]);
    if(p->failed)return -1;
    int16_t expected[960];SsaCoopSessionInfo a;
    CHECK(ssa_coop_session_info(p->reference,&a)==1 &&
          ssa_coop_session_music_render(p->reference,a.generation,a.tick,expected,frames)==1);
    for(unsigned j=0;j<960;++j)CHECK(pcm[j]==expected[j]*(int)p->gain/100);
    p->buffers[slot]=pcm;memcpy(p->copy[slot],pcm,sizeof expected);++p->writes;
    return 1;
}
static int output_gate_buffered(PathChar **argv,unsigned buffers){
    size_t rn,n;uint8_t *rom=readfile(argv[1],&rn),*data=readfile(argv[2],&n);
    SsaCoopConnectionConfig cfg={data,n,rom,rn,0,0,0};
    SsaCoopChecked *peer[2]={0};SsaCoopSession *s=NULL;
    CHECK(ssa_coop_session_open(&s,data,n,0,0,rom,rn,NULL)==1 && ssa_coop_session_lifecycle_start(s,1,0)==1);
    CHECK(ssa_coop_session_gameplay_music_start(s,2,0,48000,NULL)==1 &&
          ssa_coop_session_sounds_set(s,2,0,1)==1 && ssa_coop_session_footsteps_set(s,2,0,1)==1 &&
          ssa_coop_session_player_sounds_set(s,2,0,1)==1 && ssa_coop_session_enemy_sounds_set(s,2,0,1)==1 &&
          ssa_coop_session_mover_sounds_set(s,2,0,1)==1 && ssa_coop_session_damage_sounds_set(s,2,0,1)==1 &&
          ssa_coop_session_effect_sounds_set(s,2,0,1)==1);
    CHECK(ssa_coop_checked_open(&peer[0],&cfg,NULL,0,0,NULL)==1);
    cfg.observer=1;
    CHECK(ssa_coop_checked_open(&peer[1],&cfg,"127.0.0.1",ssa_coop_checked_port(peer[0]),0,NULL)==1);
    free(data);
    OutputProbe p={0};p.owner=peer[0];p.reference=s;p.gain=100;
    SsaCoopAudioSink sink={&p,output_ready,output_write,output_reset,output_close},bad=sink;
    bad.close=NULL;
    CHECK(ssa_coop_checked_audio_open(p.owner,1,0,48000,100,&sink)==-1 &&
          ssa_coop_checked_audio_open(p.owner,2,0,48000,100,&bad)==-1 &&
          (buffers==SSA_COOP_AUDIO_BUFFERS?ssa_coop_checked_audio_open(p.owner,2,0,48000,100,&sink):
           ssa_coop_checked_audio_open_buffered(p.owner,2,0,48000,100,&sink,buffers))==1 &&
          ssa_coop_checked_audio_open(p.owner,2,0,48000,100,&sink)==-1 && !p.writes);
    unsigned now=0;
    for(unsigned t=0;t<=96;++t){
        for(;now<50000;++now){
            CHECK(!ssa_coop_checked_poll(peer[0],now) && !ssa_coop_checked_poll(peer[1],now));
            if(info(peer[0]).state==SSA_CHECKED_INPUT && info(peer[1]).state==SSA_CHECKED_INPUT)break;
        }
        CHECK(now<50000 && info(peer[0]).current.tick==t && info(peer[1]).current.tick==t);
        SsaCoopCheckedAudioInfo a=output_info(p.owner);
        CHECK(a.device.queued==buffers && a.device.buffers==buffers && a.device.tick==t && a.music.frames==p.writes*480);
        if(t==96){
            CHECK(a.device.peak && p.resets==2);
            printf("PASS mixed %u frames %llu steps %llu player %llu effects %u replacement\n",
                   p.writes*480,(unsigned long long)a.sounds.footsteps_emitted,
                   (unsigned long long)a.sounds.player_sounds_emitted,
                   (unsigned long long)a.sounds.effect_sounds_emitted,a.music.using_replacement);
            p.failed=1;p.ready=1;
            CHECK(!ssa_coop_checked_poll(p.owner,now) && ssa_coop_checked_audio_info(p.owner,&a)==1 &&
                  a.device.error==SSA_COOP_AUDIO_WRITE_ERROR && !a.device.queued && p.resets==3);
        }else{
            if(t==24 || t==48){
                p.gain=t==24?37:100;CHECK(ssa_coop_checked_audio_gain(p.owner,p.gain)==1);
            }
            p.ready=1u<<(t%buffers);
            unsigned before=p.writes;
            CHECK(!ssa_coop_checked_poll(p.owner,++now) && p.writes>before && info(p.owner).current.tick==t);
        }
        SsaCoopMoveCommand cmd[2]={{0}};
        for(unsigned j=0;j<2;++j){cmd[j].controls_enabled=1;cmd[j].keys=(t/16)%2?0x40:0x80;}
        cmd[1].weapon=t?0:3;cmd[1].fire_pressed=t==20;cmd[1].fire_held=t>=20 && t<60;
        for(unsigned j=0;j<2;++j)CHECK(ssa_coop_checked_submit(peer[j],2,t,&cmd[j],now)==1);
        CHECK(ssa_coop_session_step(s,2,t,cmd,2)==1);
        unsigned advanced=0;
        for(;now<50000 && advanced!=3;++now)for(unsigned j=0;j<2;++j)if(!(advanced&(1u<<j))){
            int rc=ssa_coop_checked_step(peer[j],2,t,now);CHECK(rc==0 || rc==1);
            if(rc)advanced|=1u<<j;
        }
        CHECK(advanced==3);
        if(t<96){
            /* Local playback advances while the peer withholds verification.
             * No simulation tick or remote PCM cursor is needed to refill. */
            for(unsigned wait=0;wait<(t?1u:80u);++wait){
                unsigned writes=p.writes;
                p.ready=1;
                CHECK(!ssa_coop_checked_poll(peer[0],now+=10) && info(peer[0]).state==SSA_CHECKED_VERIFYING &&
                      p.writes==writes+1 && info(peer[0]).current.tick==t+1);
            }
        }
    }
    for(;now<50000;++now){
        CHECK(!ssa_coop_checked_poll(peer[0],now) && !ssa_coop_checked_poll(peer[1],now));
        if(info(peer[0]).state==SSA_CHECKED_INPUT && info(peer[1]).state==SSA_CHECKED_INPUT)break;
    }
    CHECK(now<50000 && info(peer[0]).current.tick==97 && !memcmp(info(peer[0]).local.value,info(peer[1]).local.value,32));
    SsaNativeGame *world=ssa_coop_checked_game(peer[0]);
    CHECK(ssa_coop_checked_close(&peer[0])==-1 && p.closed==1 && ssa_coop_checked_game(peer[0])==world);
    CHECK(ssa_coop_checked_close(&peer[0])==1 && !peer[0] && p.closed==2 &&
          ssa_coop_checked_close(&peer[1])==1 && ssa_coop_session_close(&s)==1);
    free(rom);
    puts("PASS local playback during verification wait, gain, reentry, write failure and retained close");
    return 0;
}
static int output_gate(PathChar **argv){
    CHECK(output_gate_buffered(argv,SSA_COOP_AUDIO_BUFFERS)==0);
    return output_gate_buffered(argv,SSA_COOP_AUDIO_BUFFER_LIMIT);
}
