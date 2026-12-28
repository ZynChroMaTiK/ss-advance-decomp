/* Alternate invocation of the real boss fixture. Drive a second mixer directly
 * from controller state, with independently decoded tracks and no co-op hooks. */
#include "ssa/audio.h"
#include "ssa/coop_digest.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"gameplay music line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
typedef struct ScoreRef {
    SsaAudio mixer;
    SsaXm *tracks[SSA_MUSIC_COUNT],*authored;
} ScoreRef;
static unsigned score_frames,score_cancels,score_digests;
static SsaCoopMusicInfo score_info(SsaCoopSession *s){
    SsaCoopMusicInfo v;CHECK(ssa_coop_session_music_info(s,&v)==1);return v;
}
static void score_free(ScoreRef *r){
    for(unsigned i=0;i<SSA_MUSIC_COUNT;++i)ssa_xm_free(r->tracks[i]);
    ssa_xm_free(r->authored);free(r);
}
static void score_custom(ScoreRef *r,const SsaCampaignPreview *c,unsigned map,unsigned slot){
    const uint8_t *p=NULL;unsigned n=0,gain=65536,repeat=0;
    if(!slot){p=c->music[map];n=c->music_sizes[map];gain=c->music_gain[map];repeat=c->music_repeat[map];}
    else if(slot!=65535){
        CHECK(slot<=c->event_music_count);
        p=c->event_tracks[slot-1];n=c->event_sizes[slot-1];gain=c->event_gains[slot-1];repeat=c->event_repeat[slot-1];
    }
    SsaXm *track=n?ssa_xm_load(p,n,r->mixer.sample_rate,repeat):NULL;
    CHECK(!n || track);ssa_audio_set_xm(&r->mixer,track,gain/65536.0,1);
    ssa_xm_free(r->authored);r->authored=track;
}
static ScoreRef *score_ref(const SsaCoopPreview *p,const uint8_t *rom,size_t rn,unsigned rate,unsigned map,unsigned command){
    const SsaMusicReplacements *bank=&p->music_replacements;
    ScoreRef *r=calloc(1,sizeof *r);CHECK(r && ssa_audio_init(&r->mixer,rom,rn,rate)==1);
    for(unsigned i=0;i<SSA_MUSIC_COUNT;++i)if(bank->sizes[i]){
        r->tracks[i]=ssa_xm_load(bank->tracks[i],bank->sizes[i],rate,bank->repeat[i]);CHECK(r->tracks[i]);
    }
    ssa_audio_set_original_music(&r->mixer,r->tracks,bank->gains);
    if(p->campaign.music_sizes[map])score_custom(r,&p->campaign,map,0);
    else CHECK(ssa_audio_music(&r->mixer,command,map)==(command!=2 || map<14));
    return r;
}
static void score_compare(SsaCoopSession *s,ScoreRef *r,unsigned blocks,int audible){
    int16_t actual[1024],expected[1024]={0};SsaCoopMusicInfo before=score_info(s);
    int sound=0;SsaCoopDigest first,last;
    CHECK(before.enabled && before.gameplay_music && before.suspended==!r);
    CHECK(ssa_coop_session_digest(s,before.generation,before.tick,&first)==1);
    for(unsigned i=0;i<blocks;++i){
        CHECK(ssa_coop_session_music_render(s,before.generation,before.tick,actual,512)==1);
        if(r)CHECK(ssa_audio_render(&r->mixer,expected,512)==1 && !r->mixer.errors);
        CHECK(!memcmp(actual,expected,sizeof actual));
        for(unsigned j=0;j<1024;++j)sound|=actual[j]!=0;
        score_frames+=512;
    }
    SsaCoopMusicInfo after=score_info(s);
    CHECK(after.frames==before.frames+(r?blocks*512:0) && after.selection==before.selection);
    CHECK(audible<0 || audible==sound);
    if(r){
        CHECK(after.original_command==r->mixer.music_command);
        CHECK(after.original_song==(r->mixer.players[0].active?r->mixer.players[0].song:0));
        CHECK(after.using_replacement==(r->mixer.original_xm!=NULL));
    }
    CHECK(ssa_coop_session_digest(s,before.generation,before.tick,&last)==1 && !memcmp(&first,&last,sizeof first));
    ++score_digests;
}
static void score_cancel(SsaCoopSession *s,unsigned advance){
    SsaCoopMusicInfo v=score_info(s);SsaNativeGame *g=ssa_coop_session_game(s);
    for(unsigned stop=1;stop<=2;++stop){
        BossCancel b={0,stop};SsaLoadControl control={cancel_boss,&b};
        int rc=advance?ssa_coop_session_advance(s,v.generation,v.tick,&control):ssa_coop_session_retry(s,v.generation,v.tick,&control);
        SsaCoopMusicInfo after=score_info(s);
        CHECK(rc==-1 && b.calls==stop && ssa_coop_session_game(s)==g && v.frames==after.frames &&
              v.original_command==after.original_command && v.original_song==after.original_song && v.selection==after.selection);
        ++score_cancels;
    }
}
static void score_attach(SsaCoopSession *s,unsigned rate){
    SsaCoopMusicInfo v=score_info(s);CHECK(!v.enabled);
    CHECK(ssa_coop_session_gameplay_music_start(s,v.generation,v.tick+1,rate,NULL)==-1);
    for(unsigned stop=1;stop<=2;++stop){
        BossCancel b={0,stop};SsaLoadControl control={cancel_boss,&b};
        CHECK(ssa_coop_session_gameplay_music_start(s,v.generation,v.tick,rate,&control)==-1 && b.calls==stop);
        CHECK(!score_info(s).enabled);++score_cancels;
    }
    CHECK(ssa_coop_session_gameplay_music_start(s,v.generation,v.tick,rate,NULL)==1);
    CHECK(ssa_coop_session_music_start(s,v.generation,v.tick,rate,NULL)==-1);
    CHECK(score_info(s).sample_rate==rate && !score_info(s).frames);
}
static void score_retry(SsaCoopSession *s,SsaCoopMoveCommand *cmd,unsigned count,int offset,unsigned rate){
    SsaNativeGame *g=ssa_coop_session_game(s);unsigned tick=0;
    place(g,1,offset+1880,offset+512,49152);
    CHECK(ssa_coop_session_music_stop(s,1,0)==1);
    /* Activate while detached. Attach only after the boss has armed a phase. */
    while(tick<1800){
        if(!g->custom.boss_armed)replenish(g,1);
        else{
            if(!score_info(s).enabled){
                score_attach(s,rate);CHECK(score_info(s).original_command==19 && score_info(s).original_song==131);
                int16_t pcm[1024];CHECK(ssa_coop_session_music_render(s,1,tick,pcm,512)==1);
            }
            g->players[1].inventory.health=g->players[1].entity_health=1;
        }
        damage_progress(g,1,tick);
        int rc=ssa_coop_session_step(s,1,tick++,cmd,count);
        if(rc==SSA_COOP_TRAVERSE_FATAL)break;
        CHECK(rc==1);
    }
    CHECK(score_info(s).frames==512 && score_info(s).original_command==19);
    score_compare(s,NULL,1,0);score_cancel(s,0);score_compare(s,NULL,1,0);
    CHECK(ssa_coop_session_retry(s,1,tick,NULL)==1);
    CHECK(!score_info(s).frames && score_info(s).original_command==2 && score_info(s).sample_rate==rate);
}
static void score_levels(const SsaCoopPreview *p,const uint8_t *data,size_t n,const uint8_t *rom,size_t rn){
    static const unsigned ids[]={115,116,117,118,119,122,123,124,125,126,134,134,135,135,0,0};
    CHECK(p->campaign.count==16);
    for(unsigned map=0;map<16;++map){
        SsaCoopSession *s=NULL;
        CHECK(ssa_coop_session_open(&s,data,n,map,0,rom,rn,NULL)==1);score_attach(s,8000);
        ScoreRef *r=score_ref(p,rom,rn,8000,map,2);
        CHECK(score_info(s).original_song==ids[map] && score_info(s).using_replacement==(map<10));
        score_compare(s,r,8,map<14?1:0);score_free(r);CHECK(ssa_coop_session_close(&s)==1);
    }
}
static void score_fight(SsaCoopSession *s,const SsaCoopPreview *p,const uint8_t *rom,size_t rn,unsigned profile,unsigned map,unsigned rate){
    SsaCoopMoveCommand cmd[16]={0};unsigned count=p->player_count,gen=1,tick=0;
    int offset=p->starts[map][0].x-128;
    for(unsigned i=0;i<count;++i)cmd[i].controls_enabled=1;
    score_attach(s,rate);
    ScoreRef *r=score_ref(p,rom,rn,rate,map,2);
    score_compare(s,r,8,1);
    if(profile<3){
        score_retry(s,cmd,count,offset,rate);++gen;
        score_free(r);r=score_ref(p,rom,rn,rate,map,2);score_compare(s,r,8,1);
    }
    SsaNativeGame *g=ssa_coop_session_game(s);
    place(g,1,offset+1880,offset+512,49152);
    unsigned activated=0,changed=0,dead=0,authored=profile==3 || profile==4;
    while(tick<5400 && !dead){
        replenish(g,1);damage_progress(g,1,tick);
        cmd[1].weapon=!tick?7:0;cmd[1].fire_held=cmd[1].fire_pressed=tick==80;
        if(authored && activated && !changed)place(g,0,850,850,0);
        CHECK(ssa_coop_session_step(s,gen,tick++,cmd,count)==1);
        SsaCoopMusicInfo v=score_info(s);
        if(!activated && g->spawn.game.boss){
            activated=1;
            CHECK(v.original_command==(profile==3?0u:19u));
            if(profile!=3)CHECK(ssa_audio_music(&r->mixer,19,map)==1);
            score_compare(s,r,8,1);
            if(profile!=3){
                CHECK(score_info(s).original_song==131 && score_info(s).using_replacement==(profile!=0));
            }
        }
        if(authored && v.selection && !changed){
            CHECK(activated && v.changed_tick==tick && !v.original_command && !v.original_song);
            CHECK(v.selection==(profile==3?65535u:1u));
            changed=1;score_custom(r,&p->campaign,map,v.selection);score_compare(s,r,8,profile==4);
            CHECK(ssa_coop_session_music_stop(s,gen,tick)==1);score_attach(s,rate);
            /* Reattachment resets the output clock, including the headroom filter. */
            score_free(r);r=score_ref(p,rom,rn,rate,map,2);
            score_custom(r,&p->campaign,map,v.selection);score_compare(s,r,8,profile==4);
        }
        if(g->spawn.actors[g->custom.first_slot].activation.state==7){
            CHECK(activated && g->custom.boss_armed==3 && changed==authored);
            dead=1;CHECK(v.original_command==(authored?0u:20u));
            if(!authored)CHECK(ssa_audio_music(&r->mixer,20,map)==1);
        }
    }
    CHECK(activated && dead);
    if(authored)score_compare(s,r,8,profile==4);
    else{
        score_compare(s,r,2,-1);
        CHECK(score_info(s).original_song==(map==5?120u:127u));
        CHECK(score_info(s).using_replacement==(profile>=2));
        for(unsigned i=0;i<180 && r->mixer.music_command==20;++i)score_compare(s,r,rate/1024+1,-1);
        CHECK(score_info(s).original_command==2);
        score_compare(s,r,8,1);
        CHECK(ssa_coop_session_music_stop(s,gen,tick)==1);score_attach(s,rate);
        CHECK(score_info(s).original_command==2);
        score_free(r);r=score_ref(p,rom,rn,rate,map,2);score_compare(s,r,8,1);
    }
    place(g,1,offset+3500,offset+512,0);
    CHECK(ssa_coop_session_step(s,gen,tick++,cmd,count)==1 && ssa_coop_session_at_exit(s));
    score_cancel(s,1);score_compare(s,r,4,-1);
    CHECK(ssa_coop_session_advance(s,gen,tick,NULL)==1);
    ++gen;++map;
    CHECK(!score_info(s).frames && score_info(s).sample_rate==rate && !score_info(s).selection);
    score_free(r);r=score_ref(p,rom,rn,rate,map,2);
    score_compare(s,r,8,1);score_free(r);
    if(map+1==p->campaign.count){
        place(ssa_coop_session_game(s),1,offset+3500,offset+512,0);
        CHECK(ssa_coop_session_step(s,gen,0,cmd,count)==1 && ssa_coop_session_advance(s,gen,1,NULL)==2);
        score_compare(s,NULL,1,0);
    }
}
static int score_test(PathChar **argv){
    size_t n,rn,en;uint8_t *data=readfile(argv[2],&n),*expected=readfile(argv[3],&en);
    SsaCoopPreview *p=calloc(1,sizeof *p);CHECK(p);
    unsigned profile=expected[0];
    if(profile==255){
        CHECK(ssa_coop_preview_load(p,data,n)==-1 && !p->loaded && !p->campaign.storage &&
              !p->music_replacements.storage && !p->sound_replacements.storage);
        free(data);free(p);free(expected);puts("PASS invalid music package");return 0;
    }
    BossCancel count={0,1000};SsaLoadControl control={cancel_boss,&count};
    CHECK(en==33 && profile<=5 && ssa_coop_preview_load_controlled(p,data,n,&control)==1);
    CHECK(!memcmp(p->identity,expected+1,32) && !!p->music_replacements.storage==(profile!=0) &&
          !!p->sound_replacements.storage==(profile>=2));
    uint8_t *rom=readfile(argv[1],&rn);
    if(profile==5)score_levels(p,data,n,rom,rn);
    if(profile==1 || profile==2){
        SsaCoopPreview *out=calloc(1,sizeof *out);CHECK(out);
        for(unsigned stop=1;stop<=count.calls;++stop){
            BossCancel b={0,stop};SsaLoadControl cancel={cancel_boss,&b};
            CHECK(ssa_coop_preview_load_controlled(out,data,n,&cancel)==-1 && b.calls==stop);
            CHECK(!out->loaded && !out->campaign.storage && !out->music_replacements.storage && !out->sound_replacements.storage);
            ++score_cancels;
        }
        free(out);
    }
    unsigned map=profile==5?5:0,rate=p->player_count==2?8000:p->player_count==4?44100:48000;
    SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,map,p->player_count-1,rom,rn,NULL)==1);
    memset(data,0,n);free(data);
    SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(s,&info)==1 && !memcmp(info.identity,expected+1,32));
    score_fight(s,p,rom,rn,profile,map,rate);
    CHECK(ssa_coop_session_close(&s)==1);
    ssa_coop_preview_free(p);free(p);free(rom);free(expected);
    printf("PASS gameplay music %u frames %u digests %u cancellations\n",score_frames,score_digests,score_cancels);
    return 0;
}
