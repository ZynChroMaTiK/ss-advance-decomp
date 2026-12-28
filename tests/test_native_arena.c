#include "ssa/native_game.h"
#include "ssa/settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"arena line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
typedef struct AudioSpy {unsigned loops,stops,active,mover_loops,mover_stops,mover_ends,strike_cues;} AudioSpy;
static void audio_noop(void *p,unsigned song){(void)p;(void)song;}
static void exhausted_projectiles(SsaNativeGame **g,const uint8_t *rom){
    static const unsigned weapons[]={6,7,10};unsigned wi,v,t,i;
    for(wi=0;wi<sizeof weapons/sizeof weapons[0];++wi){unsigned w=weapons[wi];
        for(v=0;v<2;++v){
            CHECK(ssa_native_game_init_arena(g[v],rom,0x800000,12,16,v?15:0,100)==1);
            for(i=0;i<16;++i){g[v]->players[i].inventory.health=30000;
                g[v]->players[i].inventory.weapons|=(uint16_t)(1u<<(w-1));
                g[v]->players[i].inventory.ammo[w-1]=10;
                g[v]->arena_weapon[i]=(uint8_t)w;g[v]->arena_input[i].enabled=1;}
            for(t=0;t<120;++t)CHECK(ssa_native_game_tick(g[v])==1);
            /* Hold the actor pool full with inert projectiles. These are
             * test-only pressure fixtures, never added to arena content. */
            while(g[v]->spawn.pool.active_count<100){unsigned slot=g[v]->spawn.pool.free_slots[g[v]->spawn.pool.active_count];
                SsaBody *body=&g[v]->players[0].entity.body;SsaScriptActor *a;
                CHECK(ssa_projectile_runtime_particle(&g[v]->projectiles,5,body->x,body->y,body->z,&g[v]->combat_ops)==0);
                CHECK(g[v]->projectiles.active[slot]);a=&g[v]->spawn.actors[slot];
                a->entity.type=0x65;a->entity.body.flags=0x20;a->activation.state=2;
                g[v]->projectiles.projectiles[slot].source=&g[v]->players[0].entity;
                g[v]->projectiles.effects[slot].type=0x65;
            }
        }
        for(t=0;t<180;++t){for(v=0;v<2;++v){
            for(i=0;i<16;++i)g[v]->arena_input[i].held=g[v]->arena_input[i].pressed=t==0;
            CHECK(ssa_native_game_tick(g[v])==1);
            CHECK(g[v]->spawn.pool.active_count==100);
            for(i=0;i<16;++i){CHECK(g[v]->players[i].inventory.ammo[w-1]==10);
                CHECK(!g[v]->weapon_game.shots[w-1]);
                if(t>1)CHECK(!g[v]->game.weapons[i]->fire_pending_weapon);}
        }CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
        for(v=0;v<2;++v)for(i=0;i<100;++i)if(g[v]->projectiles.active[i])
            CHECK(ssa_projectile_runtime_release(&g[v]->projectiles,i)==0);
        /* A released rejected click must not fire later when space returns. */
        for(t=0;t<30;++t)for(v=0;v<2;++v){CHECK(ssa_native_game_tick(g[v])==1);
            for(i=0;i<16;++i)CHECK(g[v]->players[i].inventory.ammo[w-1]==10);}
        for(t=0;t<180;++t){for(v=0;v<2;++v){
            for(i=0;i<16;++i)g[v]->arena_input[i].held=g[v]->arena_input[i].pressed=t==0;
            CHECK(ssa_native_game_tick(g[v])==1);
        }CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
        for(v=0;v<2;++v){for(i=0;i<16;++i){CHECK(g[v]->players[i].inventory.ammo[w-1]==9);
                CHECK(g[v]->weapon_game.shots[w-1]==16);}
            ssa_native_game_free(g[v]);}
    }
}
static void checksum_coverage(SsaNativeGame **g,const uint8_t *rom){unsigned v,i,slot=100;uint32_t baseline;
    for(v=0;v<2;++v){const SsaBody *body;
        CHECK(ssa_native_game_init_arena(g[v],rom,0x800000,12,2,v,20)==1);
        body=&g[v]->players[0].entity.body;
        CHECK(ssa_projectile_runtime_particle(&g[v]->projectiles,5,body->x,body->y,body->z,&g[v]->combat_ops)==0);
    }
    baseline=ssa_native_game_arena_checksum(g[0]);CHECK(baseline==ssa_native_game_arena_checksum(g[1]));
    for(i=0;i<100;++i)if(g[0]->projectiles.active[i]){slot=i;break;}CHECK(slot<100);
#define CHANGE(field,mask) do{field^=(mask);CHECK(ssa_native_game_arena_checksum(g[0])!=baseline);field^=(mask);CHECK(ssa_native_game_arena_checksum(g[0])==baseline);}while(0)
    CHANGE(g[0]->projectiles.projectiles[slot].speed,1);
    CHANGE(g[0]->projectiles.projectiles[slot].owner,1);
    CHANGE(g[0]->projectiles.projectiles[slot].weapon,1);
    CHANGE(g[0]->projectiles.time_strike_phase[slot],UINT64_C(1)<<40);
    CHANGE(g[0]->projectiles.time_strike_tick_phase[slot],1);
    {SsaEntity *source=g[0]->projectiles.projectiles[slot].source;
        g[0]->projectiles.projectiles[slot].source=&g[0]->players[1].entity;
        CHECK(ssa_native_game_arena_checksum(g[0])!=baseline);
        g[0]->projectiles.projectiles[slot].source=source;CHECK(ssa_native_game_arena_checksum(g[0])==baseline);}
    CHANGE(g[0]->game.weapons[1]->automatic_phase,UINT64_C(1)<<40);
    CHANGE(g[0]->game.weapons[1]->automatic_damage_phase,1);
    CHANGE(g[0]->game.weapons[1]->switch_wait,1);
    CHANGE(g[0]->player.arena_mode,1);
    CHANGE(g[0]->pickup_respawn.state.elapsed,1);
    CHANGE(g[0]->pickup_respawn.state.sequence,1);
    CHANGE(g[0]->pickup_respawn.state.marker,1);
    CHANGE(g[0]->players[1].entity.body.flags,0x80);
    CHANGE(g[0]->spawn.actors[slot].activation.facing,1);
    CHANGE(g[0]->spawn.actors[slot].parameter34,1);
    CHANGE(g[0]->map.data[g[0]->map.sectors],1);
    CHANGE(g[0]->level_runtime.script.visited[0],1);
    CHANGE(g[0]->level_runtime.script.alive[0],1);
    if(g[0]->level_runtime.switches.count)CHANGE(g[0]->level_runtime.switches.entries[0].flags,1);
    {SsaEntityPool *pool=&g[0]->spawn.pool;unsigned at=pool->active_count;uint16_t first=pool->free_slots[at];
        CHECK(at+1<100);pool->free_slots[at]=pool->free_slots[at+1];pool->free_slots[at+1]=first;
        CHECK(ssa_native_game_arena_checksum(g[0])!=baseline);
        pool->free_slots[at+1]=pool->free_slots[at];pool->free_slots[at]=first;CHECK(ssa_native_game_arena_checksum(g[0])==baseline);}
#undef CHANGE
    g[0]->combat.arena_hurt_flash[1]=9;g[0]->damage.hurt_flash=9;g[0]->hud_health_flash=40;
    g[0]->weapon.shot_serial=123; /* Presentation notifications never gate gameplay. */
    g[0]->player_colors[1]=15;strcpy(g[0]->player_names[1],"Cosmetic change");
    g[0]->spawn.pool.free_slots[0]^=1; /* Stale prefix is not allocation state. */
    g[0]->projectiles.time_strike_phase[g[0]->spawn.pool.free_slots[g[0]->spawn.pool.active_count]]=UINT64_C(1)<<40;
    CHECK(ssa_native_game_arena_checksum(g[0])==baseline);
    for(v=0;v<2;++v)ssa_native_game_free(g[v]);
}
typedef struct HurtAudio {SsaNativeGame *game;unsigned cues[SSA_MAX_PLAYERS];} HurtAudio;
static void hurt_source(void *context,SsaAudioSourceCommand command,unsigned song,uint64_t source,const SsaAudioPoint *point){
    HurtAudio *a=context;unsigned id;
    if(song!=15 && song!=16)return;
    if(command!=SSA_AUDIO_SOURCE_PLAY && command!=SSA_AUDIO_SOURCE_ENEMY_PLAY)return;
    if(source==1){id=a->game->local_player;CHECK(command==SSA_AUDIO_SOURCE_PLAY && !point);}
    else{CHECK(source>=32 && source<32+a->game->player_count);id=(unsigned)source-32;
        CHECK(id!=a->game->local_player && command==SSA_AUDIO_SOURCE_ENEMY_PLAY && point);
        CHECK(point->x==a->game->players[id].entity.body.x && point->y==a->game->players[id].entity.body.y &&
              point->z==a->game->players[id].entity.body.z);}
    ++a->cues[id];
}
static int hurt_failure(void *context,const SsaCombatRuntime *r,const SsaCombatDamageTarget *target,
    SsaCombatDamageEvent kind,uint32_t a,uint32_t b){
    unsigned *calls=context;(void)r;(void)b;CHECK(kind==SSA_COMBAT_DAMAGE_SOUND && target->entity->player_index==1 && (a==15 || a==16));
    ++*calls;return -1;
}
static void hurt_audio(SsaNativeGame **g,const uint8_t *rom){HurtAudio audio[2]={0};unsigned v,t,i;
    static const unsigned victims[]={0,1,15};
    for(v=0;v<2;++v){SsaNativeAudioOps ops={0};
        CHECK(ssa_native_game_init_arena(g[v],rom,0x800000,12,16,v?15:0,20)==1);
        audio[v].game=g[v];ops.play=ops.stop=audio_noop;ops.source=hurt_source;ops.context=&audio[v];
        CHECK(ssa_native_game_bind_audio(g[v],&ops)==1);
    }
    for(t=0;t<100;++t){for(v=0;v<2;++v){
        if(t==60 || t==61 || t==80)for(i=0;i<3;++i){unsigned id=victims[i];uint32_t flash=g[v]->damage.hurt_flash;
            CHECK(ssa_combat_runtime_damage(&g[v]->combat,&g[v]->players[id].entity,
                &g[v]->players[2].entity,NULL,10,&g[v]->combat_ops)==0);
            CHECK(g[v]->damage.local_player==g[v]->local_player);
            if(id!=g[v]->local_player)CHECK(g[v]->damage.hurt_flash==flash);
        }
        CHECK(ssa_native_game_tick(g[v])==1);
        if(t>=60)for(i=0;i<16;++i){unsigned expected=(i==0 || i==1 || i==15)?(t>=80?2:1):0;
            if(audio[v].cues[i]!=expected)fprintf(stderr,"hurt tick%u view%u player%u cues%u expected%u\n",t,v,i,audio[v].cues[i],expected);
            CHECK(audio[v].cues[i]==expected);}
    }CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));
        CHECK(g[0]->combat.arena_hurt_flash[15]==g[1]->damage.hurt_flash);
        CHECK(g[1]->combat.arena_hurt_flash[0]==g[0]->damage.hurt_flash);
    }
    for(v=0;v<2;++v){unsigned calls=0;SsaCombatRuntimeOps fail={hurt_failure,&calls};SsaCombatDamage saved=g[v]->damage;
        for(i=0;i<3;++i)CHECK(g[v]->players[victims[i]].inventory.health==70);
        CHECK(ssa_combat_runtime_damage(&g[v]->combat,&g[v]->players[1].entity,&g[v]->players[2].entity,NULL,0,&g[v]->combat_ops)==0);
        g[v]->players[1].entity.body.flags|=1;
        CHECK(ssa_combat_runtime_damage(&g[v]->combat,&g[v]->players[1].entity,&g[v]->players[2].entity,NULL,10,&g[v]->combat_ops)==0);
        CHECK(g[v]->players[1].inventory.health==70 && audio[v].cues[1]==2);
        g[v]->players[1].entity.body.flags&=(uint16_t)~1u;
        CHECK(ssa_combat_runtime_damage(&g[v]->combat,&g[v]->players[1].entity,&g[v]->players[2].entity,NULL,10,&fail)==-1);
        CHECK(calls==1 && g[v]->players[1].inventory.health==70);
        CHECK(g[v]->damage.local_player==saved.local_player && g[v]->damage.local_flags==saved.local_flags &&
              g[v]->damage.hurt_flash==saved.hurt_flash && g[v]->damage.source==saved.source && g[v]->damage.source_owner==saved.source_owner);
        CHECK(g[v]->combat.arena_hurt_flash[1]==9);
        CHECK(ssa_combat_runtime_hurt_step(&g[v]->combat,256)==-1);
        ssa_native_game_free(g[v]);
    }
}
static void audio_source(void *p,SsaAudioSourceCommand command,unsigned song,uint64_t source,const SsaAudioPoint *point){
    AudioSpy *spy=p;unsigned bit;
    if(song==0x1e && (command==SSA_AUDIO_SOURCE_PLAY || command==SSA_AUDIO_SOURCE_ENEMY_PLAY))++spy->strike_cues;
    if(source>=2 && source<27){
        if(command==SSA_AUDIO_SOURCE_LOOP && song==0x67)++spy->mover_loops;
        if(command==SSA_AUDIO_SOURCE_STOP && song==0x67)++spy->mover_stops;
        if(command==SSA_AUDIO_SOURCE_PLAY && song==0x68)++spy->mover_ends;
    }
    if(source<32 || source>=36)return;
    bit=1u<<(unsigned)(source-32);
    if(command==SSA_AUDIO_SOURCE_ENEMY_LOOP){CHECK(point!=NULL);spy->loops|=bit;spy->active|=bit;}
    if(command==SSA_AUDIO_SOURCE_STOP && song!=SSA_AUDIO_SONGS){spy->stops|=bit;spy->active&=~bit;}
}
typedef struct MotionAudio {SsaNativeGame *game;unsigned cues[SSA_MAX_PLAYERS][2],steps[SSA_MAX_PLAYERS];} MotionAudio;
static void motion_source(void *context,SsaAudioSourceCommand command,unsigned song,uint64_t source,const SsaAudioPoint *point){
    MotionAudio *a=context;unsigned id;
    if(song!=13 && song!=14)return;
    if(command!=SSA_AUDIO_SOURCE_PLAY && command!=SSA_AUDIO_SOURCE_ENEMY_PLAY)return;
    if(source==1){id=a->game->local_player;CHECK(command==SSA_AUDIO_SOURCE_PLAY && !point);}
    else{CHECK(source>=32 && source<32+a->game->player_count);id=(unsigned)source-32;
        CHECK(id!=a->game->local_player && command==SSA_AUDIO_SOURCE_ENEMY_PLAY && point);
        CHECK(point->x==a->game->players[id].entity.body.x && point->y==a->game->players[id].entity.body.y &&
              point->z==a->game->players[id].entity.body.z);}
    {const SsaBody *before=&a->game->audio_player_before[id],*body=&a->game->players[id].entity.body;
        const SsaPlayerRuntime *player=id==a->game->local_player?&a->game->player:&a->game->remote_players[id];
        CHECK(a->game->players[id].inventory.health>0);
        if(song==14 && !a->game->audio_jump_held[id] && player->jump.was_down && body->z>before->z){
            CHECK(before->z==(int32_t)before->floor*65536);++a->cues[id][1];
        }else if(before->z>(int32_t)before->floor*65536){
            CHECK(song==13 && before->velocity_z<0 && body->z==(int32_t)body->floor*65536);++a->cues[id][0];
        }else{int64_t dx=(int64_t)body->x-before->x,dy=(int64_t)body->y-before->y;
            CHECK(body->z==(int32_t)body->floor*65536 && (a->game->players[id].motion.movement.keys&0x3c0));
            CHECK(dx<=-4096 || dx>=4096 || dy<=-4096 || dy>=4096);++a->steps[id];
        }
    }
}
static void motion_audio(SsaNativeGame **g,const uint8_t *rom){unsigned count,v,t,i;
    for(count=2;count<=16;count+=14){MotionAudio audio[2]={0};unsigned moved[2][SSA_MAX_PLAYERS]={0};
        for(v=0;v<2;++v){SsaNativeAudioOps ops={0};
            CHECK(ssa_native_game_init_arena(g[v],rom,0x800000,12,count,v?count-1:0,20)==1);
            CHECK(ssa_native_game_arena_rules(g[v],SSA_ARENA_RULES_ALL)==1);
            audio[v].game=g[v];ops.play=ops.stop=audio_noop;ops.source=motion_source;ops.context=&audio[v];
            CHECK(ssa_native_game_bind_audio(g[v],&ops)==1);
        }
        for(t=0;t<800;++t){for(v=0;v<2;++v){
            if(t==60)memset(audio[v].cues,0,sizeof audio[v].cues);
            for(i=0;i<count;++i){g[v]->arena_input[i].enabled=1;
                g[v]->arena_input[i].jump_down=(i==0 || i==count-1) && ((t>=120 && t<130) || t==650);
                g[v]->arena_input[i].keys=((t>=60 && t<110 && (i==0 || i==count-1)) || t>=600)?(t/45%2?0x40:0x80):0;
                g[v]->arena_input[i].yaw_delta=((t>=60 && t<110) || t>=600)?511:0;}
            if(t==240)g[v]->players[count-1].inventory.health=0;
            CHECK(ssa_native_game_tick(g[v])==1);
            if(t>=600)for(i=0;i<count;++i){const SsaBody *before=&g[v]->audio_player_before[i],*body=&g[v]->players[i].entity.body;
                if(before->x!=body->x || before->y!=body->y)++moved[v][i];}
            if(t==220 || t==599)for(i=0;i<count;++i){unsigned expected=i==0 || i==count-1;
                CHECK(audio[v].cues[i][0]==expected && audio[v].cues[i][1]==expected);}
        }CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));
            CHECK(!memcmp(audio[0].cues,audio[1].cues,sizeof audio[0].cues));
            CHECK(!memcmp(audio[0].steps,audio[1].steps,sizeof audio[0].steps));
        }
        for(v=0;v<2;++v){CHECK(g[v]->players[count-1].inventory.health==100);
            for(i=0;i<count;++i)CHECK(moved[v][i]>0);
            if(!audio[v].steps[0] || !audio[v].steps[count-1])fprintf(stderr,"motion count%u view%u steps%u/%u\n",count,v,audio[v].steps[0],audio[v].steps[count-1]);
            CHECK(audio[v].steps[0] && audio[v].steps[count-1]);ssa_native_game_free(g[v]);}
    }
}
static void duel(SsaNativeGame *g,const uint8_t *rom,unsigned local){unsigned i;SsaPlayerSpawn *target;SsaWeaponRuntime *gun;
    HurtAudio audio={0};SsaNativeAudioOps ops={0};
    CHECK(ssa_native_game_init_arena(g,rom,0x800000,12,2,local,2)==1);
    audio.game=g;ops.play=ops.stop=audio_noop;ops.source=hurt_source;ops.context=&audio;
    CHECK(ssa_native_game_bind_audio(g,&ops)==1);
    target=&g->players[1];CHECK(ssa_world_remove(&g->world,&target->entity));
    target->entity.body.x=target->motion.x=g->players[0].entity.body.x;
    target->entity.body.y=target->motion.y=g->players[0].entity.body.y+128*65536;
    CHECK(ssa_world_insert(&g->world,&target->entity));target->entity.body.z=target->motion.z=(int32_t)target->entity.body.floor*65536;
    g->players[0].motion.movement.heading=0;g->players[0].motion.facing=0;
    gun=g->game.weapons[0];g->players[0].inventory.weapons=3;g->players[0].inventory.ammo[1]=999;g->arena_weapon[0]=2;
    for(i=0;i<1200 && !g->frags[0];++i){g->arena_input[0].enabled=1;g->arena_input[1].enabled=1;
        g->arena_input[0].held=1;g->arena_input[0].pressed=(uint16_t)(i==0);
        CHECK(ssa_native_game_tick(g)==1);}
    if(!g->frags[0])fprintf(stderr,"duel no kill: target health%d weapon%u hits%u heading%u\n",target->inventory.health,gun->player->weapon.current,gun->hits[1],g->players[0].motion.movement.heading);
    CHECK(g->frags[0]==1 && target->inventory.health==0);
    CHECK(audio.cues[1]==10 && !audio.cues[0]);
    g->arena_input[0].held=g->arena_input[0].pressed=0;
    for(i=0;i<310;++i)CHECK(ssa_native_game_tick(g)==1);
    CHECK(target->inventory.health==100);
    g->damage.credit_player=1;g->damage.credited_kills=&g->frags[0];
    CHECK(ssa_combat_runtime_damage(&g->combat,&target->entity,&g->players[0].entity,NULL,1000,&g->combat_ops)==0);
    g->damage.credit_player=0;g->damage.credited_kills=NULL;
    CHECK(g->damage.winner==1 && g->frags[0]==2);CHECK(ssa_native_game_tick(g)==1 && g->finished);
    CHECK(g->deaths[1]==2);
    for(i=0;i<30;++i)CHECK(ssa_native_game_tick(g)==1 && g->deaths[1]==2);
    ssa_native_game_free(g);
}
static void final_deaths(SsaNativeGame *g,const uint8_t *rom){unsigned local,i;
    for(local=0;local<16;local+=15){AudioSpy audio={0};SsaNativeAudioOps ops={0};
        CHECK(ssa_native_game_init_arena(g,rom,0x800000,12,16,local,2)==1);
        /* One corpse has already entered its death animation, two players
         * die after their last lifecycle update, and the rest stay alive. */
        g->players[0].inventory.health=0;
        CHECK(ssa_native_game_tick(g)==1 && g->deaths[0]==1);
        CHECK(g->players[0].motion.movement.flags&0x10);
        /* Controlled active door at the instant gameplay freezes: its loop
         * must stop without claiming the door reached its physical endpoint. */
        ops.play=ops.stop=audio_noop;ops.source=audio_source;ops.context=&audio;
        CHECK(ssa_native_game_bind_audio(g,&ops)==1);g->music_mode=2;
        g->level_runtime.movers.count=1;memset(g->level_runtime.movers.records[0],0,20);
        g->level_runtime.movers.records[0][14]=8;g->audio_movers[0]=1;
        g->players[1].inventory.health=g->players[15].inventory.health=0;
        g->frags[2]=2;g->damage.winner=3;
        for(i=0;i<30;++i){unsigned j;
            CHECK(ssa_native_game_tick(g)==1 && g->finished);
            for(j=0;j<16;++j)CHECK(g->deaths[j]==(j==0 || j==1 || j==15));
            CHECK(!g->audio_movers[0] && audio.mover_stops==1 && !audio.mover_loops && !audio.mover_ends);
            CHECK(g->music_mode==2);
        }
        ssa_native_game_free(g);
    }
}
static void time_strike(SsaNativeGame **g,const uint8_t *rom){unsigned aim,shooter,v,t;
    for(aim=0;aim<2;++aim)for(shooter=0;shooter<2;++shooter){
        unsigned victim=1-shooter,spawned=0;AudioSpy audio[2]={{0},{0}};
        for(v=0;v<2;++v){unsigned i;int32_t x,y;SsaNativeAudioOps ops={0};
            CHECK(ssa_native_game_init_arena(g[v],rom,0x800000,12,2,v,1)==1);
            CHECK(ssa_native_game_arena_rules(g[v],SSA_ARENA_RULES_ALL)==1);
            x=g[v]->players[0].entity.body.x;y=g[v]->players[0].entity.body.y;
            for(i=0;i<2;++i)CHECK(ssa_world_remove(&g[v]->world,&g[v]->players[i].entity));
            for(i=0;i<2;++i){SsaPlayerSpawn *p=&g[v]->players[i];
                p->entity.body.x=p->motion.x=x;
                p->entity.body.y=p->motion.y=y+(i==victim?128*65536:0);
                CHECK(ssa_world_insert(&g[v]->world,&p->entity));
                p->entity.body.z=p->motion.z=(int32_t)p->entity.body.floor*65536;
            }
            g[v]->players[victim].inventory.health=shooter?200:100;
            g[v]->players[shooter].motion.movement.heading=0x8000;g[v]->players[shooter].motion.facing=128;
            g[v]->players[shooter].inventory.weapons|=1u<<8;g[v]->players[shooter].inventory.ammo[8]=2;
            g[v]->arena_weapon[shooter]=9;g[v]->arena_free_aim[shooter]=(uint8_t)aim;
            ops.play=ops.stop=audio_noop;ops.source=audio_source;ops.context=&audio[v];
            CHECK(ssa_native_game_bind_audio(g[v],&ops)==1);
        }
        for(t=0;t<450;++t){
            for(v=0;v<2;++v){unsigned j;
                g[v]->arena_input[0].enabled=1;g[v]->arena_input[1].enabled=1;
                /* First gesture faces empty space; second aims at the opponent. */
                if(t==200){g[v]->players[shooter].motion.movement.heading=0;g[v]->players[shooter].motion.facing=0;}
                g[v]->arena_input[shooter].held=t==120 || t==240;
                g[v]->arena_input[shooter].pressed=t==120 || t==240;
                CHECK(ssa_native_game_tick(g[v])==1);
                if(t==120)CHECK(g[v]->game.weapons[shooter]->player->weapon.flags&0x400);
                if(t<240)CHECK(g[v]->players[shooter].inventory.ammo[8]==2 && !audio[v].strike_cues);
                for(j=0;j<100;++j)if(g[v]->projectiles.active[j] && g[v]->projectiles.projectiles[j].entity->type==0xe3){
                    CHECK(t>=240 && g[v]->projectiles.projectiles[j].owner==shooter+1);
                    CHECK(g[v]->projectiles.projectiles[j].source==&g[v]->players[victim].entity);++spawned;
                }
                CHECK(!(g[v]->players[victim].entity.body.flags&0x800));
            }
            CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));
        }
        CHECK(spawned && g[0]->players[shooter].inventory.ammo[8]==1);
        if(!shooter)CHECK(g[0]->frags[shooter]==1 && g[0]->damage.winner==shooter+1 && g[0]->finished && g[0]->deaths[victim]==1);
        else CHECK(g[0]->players[victim].inventory.health==100 && !g[0]->frags[shooter] && !g[0]->finished);
        for(v=0;v<2;++v){CHECK(audio[v].strike_cues==2);ssa_native_game_free(g[v]);}
    }
}
static void cannon_credit(SsaNativeGame **g,const uint8_t *rom){unsigned shooter,limit,v,t;
    for(limit=1;limit<=2;++limit)for(shooter=0;shooter<2;++shooter){unsigned victim=1-shooter,killed=0,penetrated=0;
        for(v=0;v<2;++v){unsigned i;int32_t x,y;
            CHECK(ssa_native_game_init_arena(g[v],rom,0x800000,12,2,v,limit)==1);
            x=g[v]->players[0].entity.body.x;y=g[v]->players[0].entity.body.y;
            for(i=0;i<2;++i)CHECK(ssa_world_remove(&g[v]->world,&g[v]->players[i].entity));
            for(i=0;i<2;++i){SsaPlayerSpawn *p=&g[v]->players[i];
                p->entity.body.x=p->motion.x=x;p->entity.body.y=p->motion.y=y+(i==victim?128*65536:0);
                CHECK(ssa_world_insert(&g[v]->world,&p->entity));
                p->entity.body.z=p->motion.z=(int32_t)p->entity.body.floor*65536;
            }
            g[v]->players[shooter].inventory.health=1000;
            g[v]->players[shooter].motion.movement.heading=0;g[v]->players[shooter].motion.facing=0;
            g[v]->players[shooter].inventory.weapons|=1u<<9;g[v]->players[shooter].inventory.ammo[9]=2;
            g[v]->arena_weapon[shooter]=10;
        }
        for(t=0;t<600;++t){for(v=0;v<2;++v){unsigned i;
            g[v]->arena_input[shooter].enabled=1;
            g[v]->arena_input[shooter].held=g[v]->arena_input[shooter].pressed=t==120;
            CHECK(ssa_native_game_tick(g[v])==1);
            if(!g[v]->players[victim].inventory.health){++killed;CHECK(g[v]->frags[shooter]==1 && !g[v]->frags[victim]);}
            for(i=0;i<100;++i)if(g[v]->projectiles.active[i] && g[v]->projectiles.projectiles[i].entity->type==0x67 &&
                g[v]->projectiles.projectiles[i].health==60)++penetrated;
        }CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
        CHECK(killed && penetrated && g[0]->frags[shooter]==1 && !g[0]->frags[victim] && g[0]->deaths[victim]==1);
        CHECK(g[0]->finished==(limit==1) && g[0]->damage.winner==(limit==1?shooter+1:0));
        if(limit==2)CHECK(g[0]->players[victim].inventory.health==100);
        CHECK(g[0]->players[shooter].inventory.ammo[9]==1);
        for(v=0;v<2;++v)ssa_native_game_free(g[v]);
    }
}
static void target_labels(SsaNativeGame *g,const uint8_t *rom){
    unsigned local,style,gba,third,i;uint8_t canvas[38400],baseline[38400],background[38400];
    for(local=0;local<2;++local){SsaPlayerSpawn *target;
        CHECK(ssa_native_game_init_arena(g,rom,0x800000,12,2,local,20)==1);
        CHECK(ssa_native_game_arena_rules(g,SSA_ARENA_RULES_ALL)==1);
        target=&g->players[1-local];CHECK(ssa_world_remove(&g->world,&target->entity));
        target->entity.body.x=target->motion.x=g->players[local].entity.body.x;
        target->entity.body.y=target->motion.y=g->players[local].entity.body.y+128*65536;
        CHECK(ssa_world_insert(&g->world,&target->entity));
        target->entity.body.z=target->motion.z=(int32_t)target->entity.body.floor*65536;
        g->players[local].motion.movement.heading=0;g->players[local].motion.facing=0;
        strcpy(g->player_names[1-local],"Target Sam");
        for(third=0;third<2;++third){
            g->arena_input[local].enabled=1;g->arena_input[local].view_toggle=(uint8_t)third;
            CHECK(ssa_native_game_tick(g)==1);g->arena_input[local].view_toggle=0;
            for(style=0;style<2;++style)for(gba=0;gba<2;++gba){unsigned green=0,top=style==SSA_HUD_CLASSIC?91:36;uint32_t hash;
                g->hud_style=style;g->gba_view=gba;g->player.free_aim=!gba;
                hash=ssa_native_game_arena_checksum(g);
                CHECK(ssa_native_game_prepare_view(g)==1 && g->hud_target_player==2-local);
                CHECK(ssa_native_game_arena_checksum(g)==hash);
                if(style==SSA_HUD_CLASSIC){
                    static const int health[]={200,100,60,59,25,24,1,0};unsigned k;
                    uint8_t cursor[SSA_CLASSIC_CROSSHAIR_PIXELS];int cursor_top;
                    for(k=0;k<sizeof health/sizeof health[0];++k){unsigned color,red,green,blue;
                        target->inventory.health=(int16_t)health[k];hash=ssa_native_game_arena_checksum(g);
                        CHECK(ssa_native_game_prepare_view(g)==1);
                        CHECK(g->crosshair_health==health[k] && g->crosshair_maximum==(health[k]?100u:0u));
                        CHECK(ssa_native_game_classic_crosshair(g,cursor,&cursor_top)==1);
                        color=g->sprite_assets.palette[cursor[SSA_CLASSIC_CROSSHAIR_CENTER*(SSA_CLASSIC_CROSSHAIR_SIZE+1)]];
                        red=color&31;green=(color>>5)&31;blue=(color>>10)&31;
                        if(!health[k])CHECK(red==green && green==blue && red>0);
                        else if(health[k]>=60)CHECK(green>red && green>blue);
                        else if(health[k]>=25)CHECK(red>blue && green>blue);
                        else CHECK(red>green && red>blue);
                        CHECK(ssa_native_game_arena_checksum(g)==hash);
                    }
                    target->inventory.health=100;CHECK(ssa_native_game_prepare_view(g)==1);
                }
                {unsigned j;const SsaActorSource *remote=NULL,*self=NULL;SsaActorSource badge;SsaEntity body;
                    for(j=0;j<g->spawn.pool.active_count;++j){
                        if(g->sources[j].entity==&target->entity)remote=&g->sources[j];
                        if(g->sources[j].entity==&g->players[local].entity)self=&g->sources[j];}
                    CHECK(remote && self && remote->overhead_animation==SSA_ACTOR_CHAINSAW_BADGE);
                    CHECK(ssa_actor_overhead(remote,&badge,&body)==1);
                    CHECK(badge.animation==SSA_ACTOR_CHAINSAW_BADGE && badge.frame==0 && badge.half_size && !(badge.flags&16));
                    CHECK(body.body.z>target->entity.body.z+target->entity.body.height && !body.body.step_adjust);
                    CHECK(!self->overhead_animation && !ssa_actor_overhead(self,&badge,&body));
                    /* Reflections expose the local body, but never its badge. */
                    {SsaActorSource reflected=*self;reflected.flags&=UINT16_C(0xff7f);
                        CHECK(!ssa_actor_overhead(&reflected,&badge,&body));}
                }
                /* Both labels remain visible while a pickup message is active. */
                CHECK(ssa_hud_notice_set(&g->hud_notice,&g->hud,0x8c,0,48,0)==1);
                g->game.life_game.message_ticks=120;
                CHECK(ssa_native_game_classic_hud_layers(g,baseline,NULL,sizeof baseline)==1);
                CHECK(ssa_native_game_hud_layers(g,canvas,background,sizeof canvas)==1);
                for(i=top*240;i<(top+8)*240;++i)if(canvas[i]){
                    unsigned color=g->sprite_assets.palette[canvas[i]]&0x7fff;
                    CHECK(!(color&0x7c1f));green+=((color>>5)&31)>0;}
                CHECK(green>0);
                if(style==SSA_HUD_CLASSIC)CHECK(!memcmp(canvas+127*240,baseline+127*240,8*240));
                g->players[local].inventory.health=0;
                CHECK(ssa_native_game_hud_layers(g,canvas,NULL,sizeof canvas)==1);
                for(i=top*240;i<(top+8)*240;++i)CHECK(!canvas[i]);
                g->players[local].inventory.health=100;
            }
        }
        target->inventory.health=0;
        CHECK(ssa_native_game_prepare_view(g)==1 && !g->hud_target_player);
        CHECK(!g->crosshair_health && !g->crosshair_maximum);
        for(i=0;i<g->spawn.pool.active_count;++i)if(g->sources[i].entity==&target->entity)CHECK(!g->sources[i].overhead_animation);
        target->inventory.health=100;
        {static const unsigned pickups[10]={SSA_ACTOR_CHAINSAW_BADGE,32,33,34,37,35,41,39,40,38};unsigned weapon;
            for(weapon=1;weapon<=10;++weapon){uint32_t hash;
                g->remote_gameplay[1-local].weapon.current=(uint8_t)weapon;
                hash=ssa_native_game_arena_checksum(g);
                CHECK(ssa_native_game_draw(g)==1);
                CHECK(ssa_native_game_arena_checksum(g)==hash);
                for(i=0;i<g->spawn.pool.active_count;++i)if(g->sources[i].entity==&target->entity){
                    const SsaActorSource *s=&g->sources[i];unsigned j,found=0;
                    CHECK(s->overhead_animation==pickups[weapon-1]);
                    for(j=0;j<g->actor_scene.queue.projection_count;++j)
                        if(g->actor_scene.queue.projections[j].animation==s->overhead_animation)++found;
                    CHECK(found>0);
                }
            }
        }
        g->players[local].motion.movement.heading=0x8000;g->players[local].motion.facing=128;
        g->player.free_aim=0;
        CHECK(ssa_native_game_prepare_view(g)==1 && !g->hud_target_player);
        ssa_native_game_free(g);
    }
}
static void capacity(SsaNativeGame **g,const uint8_t *rom,unsigned count){unsigned map,v,i,t;
    for(map=12;map<16;++map){
        for(v=0;v<2;++v){int r=ssa_native_game_init_arena(g[v],rom,0x800000,map,count,v?count-1:0,20);
            if(r!=1)fprintf(stderr,"capacity count%u map%u view%u init line%u\n",count,map,v,g[v]->error_line);CHECK(r==1);
            for(i=0;i<count;++i){unsigned j;for(j=0;j<i;++j)CHECK(g[v]->players[i].entity.body.x!=g[v]->players[j].entity.body.x || g[v]->players[i].entity.body.y!=g[v]->players[j].entity.body.y);}}
        for(t=0;t<370;++t){for(v=0;v<2;++v){
            for(i=0;i<count;++i){g[v]->arena_input[i].enabled=1;g[v]->arena_input[i].yaw_delta=(int32_t)i+7;}
            if(t==10){g[v]->damage.credit_player=count>1?count:0;g[v]->damage.credited_kills=&g[v]->frags[count-1];
                CHECK(ssa_combat_runtime_damage(&g[v]->combat,&g[v]->players[0].entity,&g[v]->players[count-1].entity,NULL,1000,&g[v]->combat_ops)==0);
                g[v]->damage.credit_player=0;g[v]->damage.credited_kills=NULL;}
            if(t==15 && count>1){g[v]->damage.credit_player=1;g[v]->damage.credited_kills=&g[v]->frags[0];
                CHECK(ssa_combat_runtime_damage(&g[v]->combat,&g[v]->players[count-1].entity,&g[v]->players[0].entity,NULL,1000,&g[v]->combat_ops)==0);
                g[v]->damage.credit_player=0;g[v]->damage.credited_kills=NULL;}
            if(ssa_native_game_tick(g[v])!=1){fprintf(stderr,"capacity tick%u count%u map%u view%u line%u stage%u slot%u\n",t,count,map,v,g[v]->error_line,g[v]->error_stage,g[v]->error_slot);exit(1);}
            if(t==11){CHECK(g[v]->deaths[0]==1);if(count>1)CHECK(g[v]->frags[count-1]==1);}
            if(t==16 && count>1)CHECK(g[v]->deaths[count-1]==1 && g[v]->frags[0]==1);
            if(t==360)CHECK(g[v]->players[0].inventory.health==100 && g[v]->deaths[0]==1 && !g[v]->finished);
            if(t==360 && count>1)CHECK(g[v]->players[count-1].inventory.health==100 && g[v]->deaths[count-1]==1 && g[v]->players[count-1].entity.type==(0xc9+((count-1)&3)));
            if(t%97==v*7)CHECK(ssa_native_game_draw(g[v])==1);
        }CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
        for(v=0;v<2;++v)ssa_native_game_free(g[v]);
    }
}
static SsaAlternateWeapons *alt(SsaNativeGame *g,unsigned i){return i==g->local_player?&g->alternates:&g->remote_alternates[i];}
static SsaPlayerRuntime *runtime(SsaNativeGame *g,unsigned i){return i==g->local_player?&g->player:&g->remote_players[i];}
static void colt_pickup(SsaNativeGame *g,unsigned player){
    unsigned slot;SsaScriptActor *a;SsaEntity *p=&g->players[player].entity;
    CHECK(ssa_entity_pool_allocate(&g->spawn.pool,&slot)==1);a=&g->spawn.actors[slot];CHECK(!a->owned);
    memset(a,0,sizeof *a);a->owned=1;a->activation.entity=&a->entity;a->entity.type=0xe1;a->animation=0x20;
    a->entity.body.x=p->body.x;a->entity.body.y=p->body.y;a->entity.body.z=p->body.z;
    CHECK(ssa_world_insert(&g->world,&a->entity)==1);CHECK(ssa_world_query(&g->world,p,p->body.x,p->body.y)>=0);
    CHECK(!a->owned);
}
static void extras(SsaNativeGame **g,const uint8_t *rom){unsigned enabled,v,i,t,reloads=0,shots[2]={0},shotgun=0;
    for(enabled=0;enabled<2;++enabled){
        for(v=0;v<2;++v){CHECK(ssa_native_game_init_arena(g[v],rom,0x800000,12,2,v,100)==1);
            CHECK(ssa_native_game_arena_rules(g[v],16)==-1);
            CHECK(ssa_native_game_arena_rules(g[v],enabled?SSA_ARENA_RULES_ALL:0)==1);
            g[v]->gba_view=v; /* Renderer choice must never change remote simulation. */
            for(i=0;i<2;++i){g[v]->players[i].inventory.health=30000;
                colt_pickup(g[v],i);colt_pickup(g[v],i);
                CHECK(alt(g[v],i)->dual_colts==enabled);
                g[v]->players[i].inventory.weapons|=4;g[v]->players[i].inventory.ammo[2]=100;
            }
        }
        for(t=0;t<1450;++t){for(v=0;v<2;++v){
            for(i=0;i<2;++i){SsaPcInputSample *in=&g[v]->arena_input[i];memset(in,0,sizeof *in);in->enabled=1;
                in->held=t>=100 && t<1000;in->pressed=t==100;in->reload_pressed=t==250;
                in->pitch_delta=t<15?10:0;in->jump_down=t==1;in->view_toggle=t==1;
                g[v]->arena_free_aim[i]=(uint8_t)!i; /* Native player and GBA autoaim player. */
                g[v]->arena_weapon[i]=(uint8_t)(t==650?3:t==1050?2:0);g[v]->arena_variant[i]=(uint8_t)(enabled && t==1050);
            }
            if(t==1100)CHECK(ssa_combat_runtime_damage(&g[v]->combat,&g[v]->players[0].entity,
                &g[v]->players[1].entity,NULL,32000,&g[v]->combat_ops)==0);
            CHECK(ssa_native_game_tick(g[v])==1);
            if(t==1449)CHECK(g[v]->players[0].inventory.health==100 && !alt(g[v],0)->dual_colts);
            if(t==2)for(i=0;i<2;++i){CHECK(runtime(g[v],i)->view.third_person==enabled);
                CHECK(runtime(g[v],i)->jump.was_down==0);
                CHECK((g[v]->players[i].entity.body.z>(int32_t)g[v]->players[i].entity.body.floor*65536)==enabled);}
            if(t==20){CHECK(runtime(g[v],0)->pitch==(enabled?150:0));CHECK(!runtime(g[v],1)->pitch);}
            if(enabled){for(i=0;i<2;++i){reloads+=alt(g[v],i)->reload_phase!=0;shots[i]=alt(g[v],i)->shot_serial;
                shotgun+=g[v]->game.weapons[i]->shotgun_animating!=0;}}
            if(t%47==v*3)CHECK(ssa_native_game_draw(g[v])==1);
        }
        if(ssa_native_game_arena_checksum(g[0])!=ssa_native_game_arena_checksum(g[1])){
            fprintf(stderr,"extras diverged enabled%u tick%u\n",enabled,t);exit(1);}
        }
        CHECK(ssa_native_game_arena_rules(g[0],0)==-1);
        for(v=0;v<2;++v)ssa_native_game_free(g[v]);
    }
    CHECK(reloads && shots[0]>=12 && shots[1]>=12 && shotgun);
}
static void respawn_clock(SsaNativeGame **g,const uint8_t *rom){
    static const unsigned counts[]={1,2,16};unsigned ci,v,t,i,age[2],respawned[2];
    for(ci=0;ci<sizeof counts/sizeof counts[0];++ci){unsigned count=counts[ci];
        memset(age,0,sizeof age);memset(respawned,0,sizeof respawned);
        for(v=0;v<2;++v){CHECK(ssa_native_game_init_arena(g[v],rom,0x800000,12,count,v?count-1:0,100)==1);
            for(i=0;i<count;++i)g[v]->arena_input[i].enabled=1;
            g[v]->players[0].inventory.health=0;
        }
        for(t=0;t<370;++t){for(v=0;v<2;++v){SsaPlayerRuntime *p=g[v]->combat.players[0];
            CHECK(ssa_native_game_tick(g[v])==1);
            if(g[v]->players[0].inventory.health){
                if(respawned[v])++age[v];else respawned[v]=1;
                CHECK(g[v]->players[0].inventory.health==100 && g[v]->deaths[0]==1);
                CHECK(!!(g[v]->players[0].entity.body.flags&2)==(age[v]>=30));
                if(age[v]<30)CHECK(p->frame.timer==59-2*age[v]);
                else if(age[v]==30)CHECK(!p->frame.timer);
                CHECK(g[v]->players[0].inventory.weapons==1);
                if(age[v]==0 || age[v]==29 || age[v]==30 || age[v]==60){
                    static const int dx[4]={0,-1,0,1},dy[4]={-1,0,1,0};unsigned dir,hits=0;
                    /* Query-only shooter identities test actual hitscan
                     * eligibility without adding players to solo practice. */
                    for(dir=0;dir<4;++dir){SsaEntity source={0};SsaWeaponHit hit;
                        source.body.x=p->player->entity.body.x+dx[dir]*48*65536;
                        source.body.y=p->player->entity.body.y+dy[dir]*48*65536;
                        source.body.z=p->player->entity.body.z;
                        CHECK(ssa_weapon_hit_query_free(&g[v]->camera_trace,&source,(uint16_t)(dir*16384),
                            48*65536,96*65536,0,&hit)==1);
                        hits+=hit.target==&p->player->entity;
                    }
                    CHECK((hits!=0)==(age[v]>=30));
                }
            }
        }CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
        for(v=0;v<2;++v){CHECK(respawned[v] && age[v]>30);ssa_native_game_free(g[v]);}
    }
}
static void selector_feedback(SsaNativeGame **g,const uint8_t *rom){unsigned v,t,i;
    for(v=0;v<2;++v){CHECK(ssa_native_game_init_arena(g[v],rom,0x800000,12,16,v?15:0,100)==1);
        g[v]->hud_style=SSA_HUD_CLASSIC;
        for(i=0;i<16;++i){g[v]->players[i].inventory.health=30000;g[v]->players[i].inventory.weapons|=6;
            g[v]->players[i].inventory.ammo[1]=999;g[v]->players[i].inventory.ammo[2]=100;
            g[v]->arena_input[i].enabled=1;g[v]->arena_weapon[i]=2;}
        for(t=0;t<120;++t)CHECK(ssa_native_game_tick(g[v])==1);
        g[v]->hud_weapon_ticks=180;g[v]->hud_weapon_dismissed=0;
    }
    /* A third player's actual shot must not close either observer's wheel. */
    for(t=0;t<60;++t){for(v=0;v<2;++v){g[v]->arena_input[7].held=g[v]->arena_input[7].pressed=t==0;
        CHECK(ssa_native_game_tick(g[v])==1);
        CHECK(g[v]->hud_weapon_ticks==179-t && !g[v]->hud_weapon_dismissed);
    }CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
    CHECK(g[0]->weapon_game.shots[1]==1);
    for(t=0;t<60;++t){for(v=0;v<2;++v){g[v]->arena_input[0].held=g[v]->arena_input[0].pressed=t==0;
        CHECK(ssa_native_game_tick(g[v])==1);
        if(!v)CHECK(!g[v]->hud_weapon_ticks && g[v]->hud_weapon_dismissed);
        else CHECK(g[v]->hud_weapon_ticks==119-t && !g[v]->hud_weapon_dismissed);
    }CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
    CHECK(g[0]->weapon_game.shots[1]==2);
    /* A click during switching dismisses immediately, before the buffered
     * shot commits. A later commit must also close a newly shown selector. */
    for(v=0;v<2;++v){g[v]->arena_weapon[15]=3;g[v]->arena_input[15].held=g[v]->arena_input[15].pressed=1;
        CHECK(ssa_native_game_tick(g[v])==1);CHECK(!g[v]->weapon_game.shots[2]);
        CHECK(!g[v]->hud_weapon_ticks && g[v]->hud_weapon_dismissed);
        g[v]->arena_input[15].held=g[v]->arena_input[15].pressed=0;
        g[v]->hud_weapon_ticks=180;g[v]->hud_weapon_dismissed=0;
        g[v]->game.weapons[15]->shot_serial=UINT32_MAX; /* The notification also survives wrap. */
    }
    for(t=0;t<120;++t){for(v=0;v<2;++v){CHECK(ssa_native_game_tick(g[v])==1);
        if(!v)CHECK(g[v]->hud_weapon_ticks==179-t && !g[v]->hud_weapon_dismissed);
        else if(g[v]->weapon_game.shots[2])CHECK(!g[v]->hud_weapon_ticks && g[v]->hud_weapon_dismissed);
    }CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
    for(v=0;v<2;++v){CHECK(g[v]->weapon_game.shots[2]==1);
        for(i=0;i<16;++i)CHECK(g[v]->game.weapons[i]->shot_serial==(i==0 || i==7?1u:0u));
        ssa_native_game_free(g[v]);}
}
static void local_input_isolation(SsaNativeGame **g,const uint8_t *rom){unsigned loss,owner,v,t,i;
    for(loss=0;loss<2;++loss)for(owner=0;owner<2;++owner){unsigned player=owner?15:0;uint32_t before;
        for(v=0;v<2;++v){CHECK(ssa_native_game_init_arena(g[v],rom,0x800000,12,16,v?15:0,100)==1);
            for(i=0;i<16;++i){g[v]->players[i].inventory.health=30000;g[v]->arena_input[i].enabled=1;}
            g[v]->players[player].inventory.weapons|=2;g[v]->players[player].inventory.ammo[1]=999;
            for(t=0;t<120;++t)CHECK(ssa_native_game_tick(g[v])==1);
            /* A real tap while switching leaves an accepted, buffered shot. */
            g[v]->arena_weapon[player]=2;
            g[v]->arena_input[player].held=g[v]->arena_input[player].pressed=1;
            CHECK(ssa_native_game_tick(g[v])==1);
            CHECK(g[v]->game.weapons[player]->fire_pending_weapon==2);
        }
        before=ssa_native_game_arena_checksum(g[0]);CHECK(before==ssa_native_game_arena_checksum(g[1]));
        /* Only the affected window receives this OS/menu event. It must not
         * change shared state while an older command is still in flight. */
        if(loss)ssa_pc_input_runtime_enable(&g[owner]->input_runtime,0);
        else ssa_pc_input_runtime_focus(&g[owner]->input_runtime,0);
        CHECK(ssa_native_game_arena_checksum(g[owner])==before);
        for(v=0;v<2;++v){g[v]->arena_input[player].held=g[v]->arena_input[player].pressed=0;
            CHECK(ssa_native_game_tick(g[v])==1);
            CHECK(g[v]->game.weapons[player]->fire_pending_weapon==2);
            /* The other two cancellable buffers also belong to agreed state. */
            g[v]->game.weapons[player]->time_strike_empty_pending=1;
            g[v]->game.weapons[player]->colt_pair_pending=1;
        }
        CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));
        for(v=0;v<2;++v){CHECK(ssa_pc_input_sample(&g[owner]->input,&g[v]->arena_input[player])==1);
            CHECK(!g[v]->arena_input[player].enabled);
            CHECK(ssa_native_game_tick(g[v])==1);
            CHECK(!g[v]->game.weapons[player]->fire_pending_weapon &&
                !g[v]->game.weapons[player]->time_strike_empty_pending && !g[v]->game.weapons[player]->colt_pair_pending);
        }
        CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));
        ssa_pc_input_runtime_focus(&g[owner]->input_runtime,1);ssa_pc_input_runtime_enable(&g[owner]->input_runtime,1);
        for(t=0;t<180;++t){for(v=0;v<2;++v){g[v]->arena_input[player].enabled=1;
            CHECK(ssa_native_game_tick(g[v])==1);CHECK(!g[v]->weapon_game.shots[1]);
        }CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
        for(t=0;t<90;++t){for(v=0;v<2;++v){g[v]->arena_input[player].held=g[v]->arena_input[player].pressed=t==0;
            CHECK(ssa_native_game_tick(g[v])==1);
        }CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
        for(v=0;v<2;++v){CHECK(g[v]->weapon_game.shots[1]==1);ssa_native_game_free(g[v]);}
    }
    /* Campaign retains immediate local cancellation, without a network tick. */
    CHECK(ssa_native_game_init(g[0],rom,0x800000,0)==1);
    for(loss=0;loss<2;++loss){SsaWeaponRuntime *w=&g[0]->weapon;
        ssa_pc_input_runtime_focus(&g[0]->input_runtime,1);ssa_pc_input_runtime_enable(&g[0]->input_runtime,1);
        w->fire_pending_weapon=2;w->time_strike_empty_pending=1;w->colt_pair_pending=1;
        if(loss)ssa_pc_input_runtime_enable(&g[0]->input_runtime,0);
        else ssa_pc_input_runtime_focus(&g[0]->input_runtime,0);
        CHECK(!w->fire_pending_weapon && !w->time_strike_empty_pending && !w->colt_pair_pending);
    }
    ssa_native_game_free(g[0]);
}
static void queued_selection(SsaNativeGame **g,const uint8_t *rom){unsigned enhanced,driver,v,i,t;
    for(enhanced=0;enhanced<2;++enhanced)for(driver=0;driver<2;++driver){unsigned owner=driver?15:0;SsaNativeGame *local;
        for(v=0;v<2;++v){CHECK(ssa_native_game_init_arena(g[v],rom,0x800000,12,16,v?15:0,100)==1);
            CHECK(ssa_native_game_arena_rules(g[v],enhanced?SSA_ARENA_RULES_ALL:0)==1);
            for(i=0;i<16;++i){g[v]->players[i].inventory.health=30000;g[v]->arena_input[i].enabled=1;}
            g[v]->players[owner].inventory.weapons=0x3ff;
            for(i=0;i<10;++i)g[v]->players[owner].inventory.ammo[i]=100;
            alt(g[v],owner)->dual_colts=enhanced;
        }
        local=g[driver];
        /* Separate OS events before submission must compose exactly like a
         * multi-notch wheel event, without touching canonical weapon state. */
        CHECK(ssa_native_game_cycle_weapon(local,1)==1);
        CHECK(local->arena_requested_weapon==2 && !local->arena_requested_variant);
        CHECK(ssa_native_game_cycle_weapon(local,1)==1);
        CHECK(local->arena_requested_weapon==(enhanced?2u:3u) && local->arena_requested_variant==enhanced);
        CHECK(ssa_native_game_cycle_weapon(local,-1)==1);
        CHECK(local->arena_requested_weapon==2 && !local->arena_requested_variant);
        CHECK(ssa_native_game_select_weapon(local,2)==1);
        CHECK(local->arena_requested_variant==enhanced);
        CHECK(ssa_native_game_select_weapon(local,2)==1 && !local->arena_requested_variant);
        CHECK(ssa_native_game_cycle_weapon(local,enhanced?11:10)==0 && local->arena_requested_weapon==2);
        CHECK(ssa_native_game_select_weapon(local,1)==1);
        CHECK(ssa_native_game_cycle_weapon(local,-1)==1 && local->arena_requested_weapon==8);
        CHECK(ssa_native_game_cycle_weapon(local,-1)==1 && local->arena_requested_weapon==10);
        /* Unavailable hotkeys must not overwrite an already queued choice. */
        for(v=0;v<2;++v){g[v]->players[owner].inventory.weapons&=(uint16_t)~(1u<<6);
            g[v]->players[owner].inventory.ammo[2]=0;}
        CHECK(ssa_native_game_select_weapon(local,7)==0 && local->arena_requested_weapon==10);
        CHECK(ssa_native_game_select_weapon(local,3)==0 && local->arena_requested_weapon==10);
        /* Q can cancel an unsent change back to the last equipped weapon,
         * even when that weapon is still the canonical requested selection. */
        local->previous_weapon=1;local->alternates.previous_variant=0;
        CHECK(ssa_native_game_previous_weapon(local)==1 && local->arena_requested_weapon==1);
        CHECK(ssa_native_game_previous_weapon(local)==0);
        CHECK(ssa_native_game_cycle_weapon(local,1)==1 && local->arena_requested_weapon==2);
        CHECK(local->gameplay.weapon.current==1 && local->gameplay.weapon.requested==1 && !local->alternates.requested_variant);
        CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));
        /* Deliver the final selection as one agreed input, as the frontend
         * does. Both independent worlds must perform the same handoff. */
        for(v=0;v<2;++v){g[v]->arena_weapon[owner]=(uint8_t)local->arena_requested_weapon;
            g[v]->arena_variant[owner]=(uint8_t)local->arena_requested_variant;}
        local->arena_requested_weapon=local->arena_requested_variant=0;
        for(t=0;t<120;++t){for(v=0;v<2;++v){CHECK(ssa_native_game_tick(g[v])==1);
                g[v]->arena_weapon[owner]=g[v]->arena_variant[owner]=0;}
            CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
        for(v=0;v<2;++v){CHECK(g[v]->game.weapons[owner]->player->weapon.current==2);ssa_native_game_free(g[v]);}
    }
}
int main(int argc,char **argv){
    uint8_t *rom=malloc(0x800000);FILE *f;unsigned map,tick,i,view;
    SsaNativeGame *g[2]={calloc(1,sizeof(SsaNativeGame)),calloc(1,sizeof(SsaNativeGame))};
    CHECK(argc==2 && rom && g[0] && g[1]);f=fopen(argv[1],"rb");CHECK(f && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    queued_selection(g,rom);
    for(map=12;map<16;++map){
        AudioSpy audio[2]={{0},{0}};
        for(view=0;view<2;++view){int result=ssa_native_game_init_arena(g[view],rom,0x800000,map,4,view,20);
            SsaNativeAudioOps ops={0};
            if(result!=1)fprintf(stderr,"init map%u view%u error%u\n",map,view,g[view]->error_line);CHECK(result==1);
            ops.play=ops.stop=audio_noop;ops.source=audio_source;ops.context=&audio[view];
            CHECK(ssa_native_game_bind_audio(g[view],&ops)==1);g[view]->music_mode=2;}
        for(tick=0;tick<720;++tick){
            for(view=0;view<2;++view){
                if(tick==100){SsaNativeGame *a=g[view];a->damage.credit_player=1;a->damage.credited_kills=&a->frags[0];
                    CHECK(ssa_combat_runtime_damage(&a->combat,&a->players[1].entity,&a->players[0].entity,NULL,1000,&a->combat_ops)==0);
                    a->damage.credit_player=0;a->damage.credited_kills=NULL;
                    CHECK(a->players[1].inventory.health==0 && a->frags[0]==1);}
                if(tick==410)CHECK(g[view]->players[1].inventory.health==100 && g[view]->players[1].inventory.weapons==1);
                /* Controlled all-weapon fixture exercises runtime bindings;
                 * multiplayer startup itself grants only its ROM loadout. */
                if(tick==500)for(i=0;i<4;++i){unsigned j;g[view]->players[i].inventory.weapons=0x3ff;
                    for(j=0;j<10;++j)g[view]->players[i].inventory.ammo[j]=100;}
                for(i=0;i<4;++i){SsaPcInputSample *s=&g[view]->arena_input[i];memset(s,0,sizeof(*s));
                    s->enabled=1;s->keys=(tick/90+i)%2?0x40:0x80;s->yaw_delta=(int32_t)(i*10+11);
                    s->held=(uint16_t)(tick%180<120);s->pressed=(uint16_t)(tick%180==0);
                    g[view]->arena_weapon[i]=(uint8_t)(tick>=500?2+(tick-500)/25:0);}
                if(ssa_native_game_tick(g[view])!=1){fprintf(stderr,"tick%u map%u view%u line%u stage%u slot%u\n",tick,map,view,g[view]->error_line,g[view]->error_stage,g[view]->error_slot);exit(1);}
                if(tick%61==view*17)CHECK(ssa_native_game_draw(g[view])==1);
                if(tick==179){unsigned remote=15u^(1u<<view);
                    CHECK(audio[view].loops==remote && audio[view].stops==remote && !audio[view].active);}
            }
            CHECK(g[0]->spawn.pool.active_count==g[1]->spawn.pool.active_count);
            if(ssa_native_game_arena_checksum(g[0])!=ssa_native_game_arena_checksum(g[1])){
                fprintf(stderr,"checksum mismatch map%u tick%u\n",map,tick);exit(1);}
            for(i=0;i<4;++i){SsaPlayerSpawn *a=&g[0]->players[i],*b=&g[1]->players[i];
                if(a->entity.body.x!=b->entity.body.x || a->entity.body.y!=b->entity.body.y || a->entity.body.z!=b->entity.body.z || memcmp(&a->inventory,&b->inventory,sizeof a->inventory)){
                    unsigned j;fprintf(stderr,"diverged map%u tick%u player%u xy %d,%d / %d,%d health%d/%d weapons%x/%x pending%u/%u\n",map,tick,i,a->entity.body.x,a->entity.body.y,b->entity.body.x,b->entity.body.y,a->inventory.health,b->inventory.health,a->inventory.weapons,b->inventory.weapons,a->inventory.pending_count,b->inventory.pending_count);
                    for(j=0;j<10;++j)fprintf(stderr,"ammo%u %d/%d\n",j,a->inventory.ammo[j],b->inventory.ammo[j]);exit(1);}}
        }
        for(view=0;view<2;++view){CHECK(g[view]->oam.local_index==view);
            CHECK(g[view]->weapon.object.previous_frame==g[view]->weapon.object.frame);
            CHECK(ssa_native_game_draw(g[view])==1);ssa_native_game_free(g[view]);}
    }
    respawn_clock(g,rom);selector_feedback(g,rom);local_input_isolation(g,rom);exhausted_projectiles(g,rom);checksum_coverage(g,rom);target_labels(g[0],rom);extras(g,rom);motion_audio(g,rom);hurt_audio(g,rom);duel(g[0],rom,0);duel(g[1],rom,1);final_deaths(g[0],rom);time_strike(g,rom);cannon_credit(g,rom);capacity(g,rom,1);capacity(g,rom,16);
    free(g[0]);free(g[1]);free(rom);puts("PASS all four arenas: 1/4/16 players, separate views, clear starts, death counts/respawn, Colt PvP kills and frag-limit finish");return 0;
}
