#define main rescue_difficulty_baseline
#include "test_coop_difficulty.c"
#undef main
#include "../src/native_ledge_rescue.h"
#include "../src/coop_internal.h"
#include "../src/coop_digest_internal.h"
#undef CHECK
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"rescue line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static const unsigned doors[]={86,4,8,20,25};
static unsigned mover(const SsaNativeGame *g,unsigned sector){
    for(unsigned i=0;i<g->level_runtime.movers.count;++i)if(r16(g->level_runtime.movers.records[i])==sector)return i;
    CHECK(0);return 0;
}
static void step(SsaNativeGame *g,unsigned move,unsigned jump){
    int result;
    if(g->coop_entry){SsaCoopMoveCommand cmd[16]={0};
        if(g->coop_effect_sounds)memset(g->coop_effect_sounds,0,sizeof *g->coop_effect_sounds);
        for(unsigned i=0;i<g->player_count;++i)cmd[i].controls_enabled=1;
        cmd[0].keys=move?0x40:0;cmd[0].jump_down=jump;
        result=ssa_coop_preview_traverse(g,g->frame_game.counter,cmd,g->player_count);
    }else{
        CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',move,0)==1);
        CHECK(ssa_pc_input_runtime_key(&g->input_runtime,' ',jump,0)==1);result=ssa_native_game_tick(g);
    }
    if(result!=1)fprintf(stderr,"tick%u result%d error%u active%u pending%u\n",g->frame_game.counter,result,g->error_line,g->slave_rescue_actor,g->slave_rescue_pending);
    CHECK(result==1);
}
static void jump_route(SsaNativeGame *g,int x){
    place(g,0,x,-740);g->players[0].motion.movement.heading=0;g->players[0].motion.facing=0;
    CHECK(g->players[0].entity.sector==49);
    step(g,0,0); /* A repeated jump needs a fresh press, not a held prior jump. */
    for(unsigned i=0;i<130;++i){step(g,1,i<40);if(g->players[0].entity.sector==47)break;}
    if(g->players[0].entity.sector!=47)fprintf(stderr,"jump tick%u sector%d xyz(%d,%d,%d)\n",g->frame_game.counter,g->players[0].entity.sector,g->players[0].entity.body.x/65536,g->players[0].entity.body.y/65536,g->players[0].entity.body.z/65536);
    CHECK(g->players[0].entity.sector==47);
}
static unsigned rescue_count(const SsaNativeGame *g){unsigned n=0;
    for(unsigned i=0;i<100;++i)n+=g->spawn.actors[i].owned && g->spawn.actors[i].entity.type==0xd6 &&
        g->spawn.actors[i].script.trigger==0x1fe && !g->spawn.actors[i].group_released;return n;
}
static void close_doors(SsaNativeGame *g,unsigned open_mask){
    for(unsigned i=0;i<5;++i){unsigned id=mover(g,doors[i]);
        CHECK(ssa_sector_movers_command(&g->level_runtime.movers,id,(open_mask&(1u<<i))?SSA_SECTOR_MOVER_OPEN:SSA_SECTOR_MOVER_CLOSE,NULL)==1);
        CHECK(ssa_sector_movers_command(&g->level_runtime.movers,id,SSA_SECTOR_MOVER_LOCK,NULL)==1);
    }
}
static void death_opens(SsaNativeGame *g){
    CHECK(g->slave_rescue_actor && rescue_count(g)==1);
    unsigned slot=g->slave_rescue_actor-1;
    for(unsigned i=0;i<125;++i)step(g,0,0);
    SsaScriptActor *a=&g->spawn.actors[slot];
    CHECK(a->owned && a->activation.state && a->activation.health>0 && a->entity.radius==90*65536 && a->entity.body.height==138*65536);
    CHECK(g->slave_rescue_actor==slot+1);
    uint8_t records[25][20],alive[256];memcpy(records,g->level_runtime.movers.records,sizeof records);memcpy(alive,g->level_runtime.script.alive,sizeof alive);
    CHECK(ssa_combat_runtime_damage(&g->combat,&a->entity,&g->players[0].entity,NULL,10000,&g->combat_ops)==0);
    CHECK(a->activation.health<=0);step(g,0,0);
    CHECK(!g->slave_rescue_actor && !g->slave_rescue_pending && !memcmp(alive,g->level_runtime.script.alive,sizeof alive));
    for(unsigned i=0;i<g->level_runtime.movers.count;++i){unsigned selected=0;
        for(unsigned j=0;j<5;++j)selected|=r16(records[i])==doors[j];
        if(selected && !(r16(records[i]+14)&1))CHECK((r16(g->level_runtime.movers.records[i]+14)&5)==1);
        else CHECK(!memcmp(records[i],g->level_runtime.movers.records[i],20));
    }
    for(unsigned i=0;i<65;++i)step(g,0,0);
    for(unsigned i=0;i<5;++i){const uint8_t *s=g->map.data+g->map.sectors+20*doors[i];CHECK((int16_t)r16(s+2)-(int16_t)r16(s)==224);}
}
static SsaNativeGame *entry(const SsaCoopPreview *base,const uint8_t *rom,size_t rn,unsigned solo,unsigned revision,unsigned d,unsigned observer){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    if(solo){CHECK(ssa_native_game_init_campaign(g,rom,rn,3,ssa_balance_base(revision,d),NULL)==1);
        SsaSettings settings=SSA_SETTINGS_DEFAULT;settings.jump_enabled=1;CHECK(ssa_native_game_apply_settings(g,&settings)==1);
        CHECK(ssa_native_game_balance(g,revision,d,0)==1);
        ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
    }else{SsaCoopPreview *c=calloc(1,sizeof *c);uint8_t *bytes=NULL,id[32];size_t n=0;CHECK(c);
        CHECK((revision?ssa_coop_preview_launch_revision(base,3,6|SSA_COOP_ALTERNATE_BALANCE,d,revision,id,&bytes,&n):
            ssa_coop_preview_launch_settings(base,3,6,d,id,&bytes,&n))==1);
        CHECK(ssa_coop_preview_load(c,bytes,n)==1 && c->original_rescue==base->original_rescue);
        CHECK(ssa_coop_preview_build_entry(c,3,observer,g,rom,rn)==1);
        ssa_coop_preview_free(c);free(c);free(bytes);
    }
    g->damage.god_mode=1;return g;
}
typedef struct RescueAudio {unsigned active,starts,stops,ends,unowned;} RescueAudio;
static void rescue_play(void *context,unsigned song){if(song==0x67 || song==0x68)++((RescueAudio *)context)->unowned;}
static void rescue_stop(void *context,unsigned song){(void)context;(void)song;}
static void rescue_audio(void *context,SsaAudioSourceCommand command,unsigned song,uint64_t source,const SsaAudioPoint *point){
    RescueAudio *a=context;
    if(song!=0x67 && song!=0x68)return;
    if(source<2 || source>=27){++a->unowned;return;}
    unsigned bit=1u<<(unsigned)(source-2);
    if(command==SSA_AUDIO_SOURCE_LOOP){CHECK(song==0x67 && point);if(!(a->active&bit))++a->starts;a->active|=bit;}
    else if(command==SSA_AUDIO_SOURCE_STOP){CHECK(song==0x67);if(a->active&bit)++a->stops;a->active&=~bit;}
    else if(command==SSA_AUDIO_SOURCE_PLAY){CHECK(song==0x68 && point);++a->ends;}
}
static void sound_regression(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    SsaNativeGame *g=entry(base,rom,rn,1,0,1,0);close_doors(g,0);jump_route(g,1024);
    RescueAudio audio={0};SsaNativeAudioOps ops={0};ops.context=&audio;ops.source=rescue_audio;ops.play=rescue_play;ops.stop=rescue_stop;
    CHECK(ssa_native_game_bind_audio(g,&ops)==1);death_opens(g);
    printf("rescue audio starts%u stops%u ends%u unowned%u active%u\n",audio.starts,audio.stops,audio.ends,audio.unowned,audio.active);
    CHECK(!audio.unowned && audio.starts>=5 && audio.starts==audio.stops && audio.starts==audio.ends && !audio.active);
    CHECK(ssa_native_game_bind_audio(g,NULL)==1);ssa_native_game_free(g);free(g);
}
static void fight_door(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    for(unsigned mode=0;mode<3;++mode){SsaNativeGame *g=entry(base,rom,rn,!mode,0,1,mode?mode-1:0);
        close_doors(g,1);unsigned opposite=mover(g,89);
        CHECK(ssa_sector_movers_command(&g->level_runtime.movers,opposite,SSA_SECTOR_MOVER_OPEN,NULL)==1);
        for(unsigned i=0;i<65;++i)step(g,0,0);
        SsaCoopEffectSounds effects={0};if(mode){g->coop_effect_sounds=&effects;g->coop_visuals.enabled=1;}
        unsigned door=mover(g,86);uint8_t *record=g->level_runtime.movers.records[door];
        const uint8_t *sector=g->map.data+g->map.sectors+86*20;
        CHECK((int16_t)r16(sector+2)-(int16_t)r16(sector)==224);
        CHECK(ssa_sector_movers_command(&g->level_runtime.movers,door,SSA_SECTOR_MOVER_UNLOCK,NULL)==1);
        jump_route(g,1024);CHECK(g->slave_rescue_actor && (r16(record+14)&5)==4);
        CHECK((r16(g->level_runtime.movers.records[opposite]+14)&5)==4);
        const SsaEntity *enemy=&g->spawn.actors[g->slave_rescue_actor-1].entity;unsigned particles=0,sounds=0;
        if(mode){
            CHECK(!effects.error);
            for(unsigned i=0;i<effects.particle_count;++i){const SsaCoopParticleCue *p=&effects.particles[i];
                particles+=p->id==5 && p->point.x==enemy->body.x && p->point.y==enemy->body.y && p->point.z==enemy->body.z;}
            for(unsigned i=0;i<effects.count;++i){const SsaCoopEffectCue *p=&effects.cues[i];
                sounds+=p->song==0x64 && p->point.x==enemy->body.x && p->point.y==enemy->body.y && p->point.z==enemy->body.z;}
            CHECK(sounds==1);
        }else for(unsigned i=0;i<SSA_ENTITY_POOL_CAPACITY;++i){const SsaScriptActor *p=&g->spawn.actors[i];
            particles+=p->owned && p->entity.type==g->particle_rules.type[5] && p->animation==g->particle_rules.animation[5] &&
                p->entity.body.x==enemy->body.x && p->entity.body.y==enemy->body.y && p->entity.body.z==enemy->body.z;}
        CHECK(particles==1);
        step(g,0,0);if(mode)CHECK(!effects.particle_count && !effects.count && !effects.error);
        /* The encounter lock prevents an ordinary Use from reopening it. */
        for(unsigned i=0;i<g->map.line_count;++i){const uint8_t *line=g->map.data+g->map.lines+40*i;
            if(r16(line+12)==86 || r16(line+14)==86)CHECK(ssa_sector_movers_activate_line(&g->level_runtime.movers,i,NULL)==1);}
        CHECK((r16(record+14)&5)==4);
        for(unsigned i=0;i<65;++i)step(g,0,0);
        CHECK(r16(sector)==r16(sector+2) && !(r16(record+14)&8));
        CHECK(ssa_sector_movers_hazard_contains(&g->level_runtime.movers,86)==0);
        death_opens(g);CHECK((r16(record+14)&13)==1);
        const uint8_t *far=g->map.data+g->map.sectors+89*20;
        CHECK((r16(g->level_runtime.movers.records[opposite]+14)&13)==4 && r16(far)==r16(far+2));
        g->coop_effect_sounds=NULL;
        ssa_native_game_free(g);free(g);
    }
}
static void cases(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    for(unsigned rev=0;rev<=SSA_ENEMY_BALANCE_SE1;rev+=SSA_ENEMY_BALANCE_SE1)
    for(unsigned d=0;d<ssa_balance_count(rev);++d){SsaCoopDigest reference={0};
        for(unsigned mode=0;mode<3;++mode){SsaNativeGame *g=entry(base,rom,rn,!mode,rev,d,mode?mode-1:0);
            close_doors(g,(d*3+rev)&30);jump_route(g,1024);CHECK(rescue_count(g)==1 && g->slave_rescue_actor);
            /* Visiting again while the same enemy lives must not queue another. */
            jump_route(g,1280);CHECK(rescue_count(g)==1 && !g->slave_rescue_pending);
            death_opens(g);
            /* Re-locking later and repeating the shortcut creates a fresh rescue. */
            close_doors(g,0);jump_route(g,1536);CHECK(rescue_count(g)==1 && g->slave_rescue_actor);death_opens(g);
            /* No blocked door means no redundant encounter. */
            jump_route(g,1792);CHECK(!g->slave_rescue_actor && !g->slave_rescue_pending);
            if(mode){SsaCoopDigest digest;CHECK(ssa_coop_native_digest(g,&digest)==1);
                if(mode==1)reference=digest;else CHECK(!memcmp(&reference,&digest,sizeof digest));}
            printf("rescue rev%u difficulty%u mode%u tick%u\n",rev,d,mode,g->frame_game.counter);fflush(stdout);
            ssa_native_game_free(g);free(g);
        }
    }
}
static void descriptor(const uint8_t *bytes,size_t n){
    CHECK(!memcmp(bytes,"SSACOR16",8));
    SsaCoopPreview *p=calloc(1,sizeof *p);uint8_t *copy=malloc(n);CHECK(p && copy);memcpy(copy,bytes,n);
    /* Current implicit Original descriptor can be represented by legacy COR01.
     * Loading and relaunching it must keep rescue disabled and byte identity. */
    memcpy(copy,"SSACOR01",8);CHECK(ssa_coop_preview_load(p,copy,n)==1 && !p->original_rescue);
    uint8_t *again=NULL,id[32];size_t size=0;
    CHECK(ssa_coop_preview_launch(p,0,id,&again,&size)==1 && size==n && !memcmp(copy,again,n));
    free(again);ssa_coop_preview_free(p);
    for(unsigned version=1;version<=13;++version){
        memcpy(copy,bytes,n);copy[6]=(uint8_t)('0'+version/10);copy[7]=(uint8_t)('0'+version%10);
        w32(copy+12,version==1?6:6|(version>=3?SSA_COOP_ALTERNATE_BALANCE:0)|(1u<<16));
        CHECK(ssa_coop_preview_load(p,copy,n)==1 && !p->original_rescue);
        CHECK(p->balance_revision==(version>=3?version-2:0));
        again=NULL;CHECK(ssa_coop_preview_launch(p,0,id,&again,&size)==1 && size==n && !memcmp(copy,again,n));
        free(again);ssa_coop_preview_free(p);
    }
    for(unsigned version=14;version<=15;++version){
        memcpy(copy,bytes,n);copy[7]=(uint8_t)('0'+version%10);
        CHECK(ssa_coop_preview_load(p,copy,n)==1 && p->original_rescue==version-13);
        again=NULL;CHECK(ssa_coop_preview_launch(p,0,id,&again,&size)==1 && size==n && !memcmp(copy,again,n));
        free(again);ssa_coop_preview_free(p);
    }
    memcpy(copy,bytes,n);copy[15]=127;CHECK(ssa_coop_preview_load(p,copy,n)==-1);
    memcpy(copy,bytes,n);copy[14]=1;CHECK(ssa_coop_preview_load(p,copy,n)==-1);
    free(copy);free(p);
}
static void edges(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    /* Every combination of already-open/closed doors, including all open. */
    for(unsigned mask=0;mask<32;++mask){SsaNativeGame *g=entry(base,rom,rn,1,0,1,0);
        close_doors(g,mask);jump_route(g,1024);
        if(mask==31)CHECK(!g->slave_rescue_actor && !g->slave_rescue_pending);
        else death_opens(g);
        ssa_native_game_free(g);free(g);
    }
    SsaNativeGame *g=entry(base,rom,rn,1,0,1,0);close_doors(g,0);
    size_t capacity=g->world.capacity;g->world.capacity=g->world.entity_count;
    jump_route(g,1024);CHECK(g->slave_rescue_pending && !g->slave_rescue_actor);
    g->world.capacity=capacity;step(g,0,0);CHECK(g->slave_rescue_actor && !g->slave_rescue_pending);death_opens(g);
    ssa_native_game_free(g);free(g);
    /* A peer occupying the preferred point forces a safe alternative. */
    g=entry(base,rom,rn,0,0,1,0);place(g,1,768,256);close_doors(g,0);jump_route(g,1024);
    CHECK(g->slave_rescue_actor);
    const SsaEntity *e=&g->spawn.actors[g->slave_rescue_actor-1].entity;
    CHECK(e->sector==47 && (e->body.x!=768*65536 || e->body.y!=256*65536));
    SsaCoopDigest before,after;CHECK(ssa_coop_native_digest(g,&before)==1);
    g->slave_rescue_routes^=2;CHECK(ssa_coop_native_digest(g,&after)==1 && memcmp(&before,&after,sizeof before));g->slave_rescue_routes^=2;
    ssa_native_game_free(g);free(g);
    /* A removed/reused actor slot is not proof of death. */
    g=entry(base,rom,rn,1,0,1,0);close_doors(g,0);jump_route(g,1024);
    unsigned old=g->slave_rescue_actor;CHECK(old && ssa_script_spawn_release(&g->spawn,old-1)==0);
    step(g,0,0);CHECK(g->slave_rescue_actor && rescue_count(g)==1);
    for(unsigned i=0;i<5;++i)CHECK(!(r16(g->level_runtime.movers.records[mover(g,doors[i])]+14)&1));
    ssa_native_game_free(g);free(g);
    /* Old descriptors accept the same movement without silently adding repair. */
    SsaCoopPreview *legacy=calloc(1,sizeof *legacy);uint8_t *bytes=malloc(base->campaign.size);CHECK(legacy && bytes);
    memcpy(bytes,base->campaign.storage,base->campaign.size);memcpy(bytes,"SSACOR01",8);
    CHECK(ssa_coop_preview_load(legacy,bytes,base->campaign.size)==1);
    g=entry(legacy,rom,rn,0,0,1,0);close_doors(g,0);jump_route(g,1024);
    CHECK(!g->slave_rescue_actor && !g->slave_rescue_pending && !g->slave_rescue_routes);
    ssa_native_game_free(g);free(g);ssa_coop_preview_free(legacy);free(legacy);free(bytes);
    /* COR14/15 keep their old door behavior and omit the arrival effect. */
    for(unsigned version=14;version<=15;++version){
    legacy=calloc(1,sizeof *legacy);bytes=malloc(base->campaign.size);CHECK(legacy && bytes);
    memcpy(bytes,base->campaign.storage,base->campaign.size);bytes[7]=(uint8_t)('0'+version%10);
    CHECK(ssa_coop_preview_load(legacy,bytes,base->campaign.size)==1 && legacy->original_rescue==version-13);
    SsaCoopEffectSounds effects={0};
    g=entry(legacy,rom,rn,0,0,1,0);g->coop_effect_sounds=&effects;g->coop_visuals.enabled=1;
    close_doors(g,1);unsigned opposite=mover(g,89);
    CHECK(ssa_sector_movers_command(&g->level_runtime.movers,opposite,SSA_SECTOR_MOVER_OPEN,NULL)==1);
    jump_route(g,1024);
    CHECK(g->slave_rescue_actor && (r16(g->level_runtime.movers.records[mover(g,86)]+14)&1)==(version==14));
    CHECK((r16(g->level_runtime.movers.records[opposite]+14)&1) && !effects.particle_count && !effects.error);
    death_opens(g);g->coop_effect_sounds=NULL;
    ssa_native_game_free(g);free(g);ssa_coop_preview_free(legacy);free(legacy);free(bytes);
    }
    /* Two actual simultaneous jumps share one encounter, whichever observer
     * renders the world. Pause must not advance either the route or the actor. */
    SsaCoopDigest shared={0};
    for(unsigned observer=0;observer<2;++observer){
        g=entry(base,rom,rn,0,0,1,observer);close_doors(g,0);
        for(unsigned i=0;i<2;++i){place(g,i,1024+(int)i*512,-740);g->players[i].motion.movement.heading=0;g->players[i].motion.facing=0;}
        SsaCoopMoveCommand commands[2]={0};
        for(unsigned tick=0;tick<130;++tick){
            for(unsigned i=0;i<2;++i){commands[i].controls_enabled=1;commands[i].keys=0x40;commands[i].jump_down=tick<40;}
            CHECK(ssa_coop_preview_traverse(g,g->frame_game.counter,commands,2)==1);
            if(g->players[0].entity.sector==47 && g->players[1].entity.sector==47)break;
        }
        CHECK(g->players[0].entity.sector==47 && g->players[1].entity.sector==47);
        CHECK(g->slave_rescue_actor && rescue_count(g)==1 && !g->slave_rescue_pending);
        CHECK(ssa_coop_native_digest(g,&before)==1);g->frame_game.flags|=1;
        CHECK(ssa_coop_preview_traverse(g,g->frame_game.counter,commands,2)==0);
        g->frame_game.flags&=~1u;CHECK(ssa_coop_native_digest(g,&after)==1 && !memcmp(&before,&after,sizeof before));
        death_opens(g);CHECK(ssa_coop_native_digest(g,&after)==1);
        if(observer)CHECK(!memcmp(&shared,&after,sizeof shared));else shared=after;
        ssa_native_game_free(g);free(g);
    }
}
static void teams(const uint8_t *rom,size_t rn){
    const unsigned sizes[]={1,4,16};
    for(unsigned n=0;n<3;++n){uint8_t *bytes=NULL;size_t size=0;SsaCoopPreview *base=calloc(1,sizeof *base);CHECK(base);
        CHECK(ssa_coop_preview_original(rom,rn,sizes[n],&bytes,&size,NULL)==1 && ssa_coop_preview_load(base,bytes,size)==1);
        SsaCoopDigest reference={0};
        for(unsigned observer=0;observer<(sizes[n]>1?2u:1u);++observer){
            SsaNativeGame *g=entry(base,rom,rn,0,SSA_ENEMY_BALANCE_SE1,2,observer?sizes[n]-1:0);
            close_doors(g,0);jump_route(g,1024);CHECK(g->slave_rescue_actor && rescue_count(g)==1);death_opens(g);
            SsaCoopDigest digest;CHECK(ssa_coop_native_digest(g,&digest)==1);
            if(observer)CHECK(!memcmp(&reference,&digest,sizeof digest));else reference=digest;
            ssa_native_game_free(g);free(g);
        }
        ssa_coop_preview_free(base);free(base);free(bytes);
    }
}
int main(int argc,char **argv){
    CHECK(argc==2);size_t rn,n=0;uint8_t *rom=read_file(argv[1],&rn),*bytes=NULL;
    CHECK(ssa_coop_preview_original(rom,rn,2,&bytes,&n,NULL)==1);descriptor(bytes,n);
    SsaCoopPreview *base=calloc(1,sizeof *base);CHECK(base && ssa_coop_preview_load(base,bytes,n)==1);
    sound_regression(base,rom,rn);fight_door(base,rom,rn);cases(base,rom,rn);edges(base,rom,rn);teams(rom,rn);ssa_coop_preview_free(base);free(base);free(bytes);free(rom);
    printf("PASS Slave Compound rescue: %u checks; real route, activation/combat, selective doors, repeat, SP/co-op and legacy descriptor\n",checks);return 0;
}
