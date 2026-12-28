/* Reuse the existing package/lifecycle fixtures and their unchanged assertions. */
#define main original_difficulty_main
#include "test_coop_difficulty.c"
#undef main
#undef CHECK
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"enemy balance line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
#include "ssa/enemy_balance.h"
#include "ssa/settings.h"

static void balance_packages(const SsaCoopPreview *base){
    SsaCoopPreview *p=calloc(1,sizeof *p),*next=calloc(1,sizeof *next);CHECK(p && next);
    for(unsigned d=0;d<6;++d){uint8_t id[32],old[32],*bytes=NULL;size_t n=0;
        CHECK(ssa_coop_preview_launch_settings(base,0,31,d,id,&bytes,&n)==1);
        CHECK(ssa_coop_preview_launch_settings(base,0,15,ssa_balance_base(SSA_ENEMY_BALANCE_SE1,d),old,NULL,NULL)==1 && memcmp(id,old,32));
        CHECK(ssa_coop_preview_load(p,bytes,n)==1 && p->rules==31 && p->difficulty==d && p->difficulty_set && p->balance_revision==SSA_ENEMY_BALANCE_SE1);
        for(unsigned op=0;op<3;++op){uint8_t *copy=NULL;size_t length=0;
            CHECK((op==0?ssa_coop_preview_launch(p,1,id,&copy,&length):op==1?
                ssa_coop_preview_launch_rules(p,0,16,id,&copy,&length):ssa_coop_preview_roster(p,1,id,&copy,&length))==1);
            CHECK(ssa_coop_preview_load(next,copy,length)==1 && (next->rules&16) && next->difficulty==d && next->balance_revision==SSA_ENEMY_BALANCE_SE1);
            CHECK(next->player_count==(op==2?1:base->player_count));ssa_coop_preview_free(next);free(copy);
        }
        for(unsigned bad=0;bad<2;++bad){uint8_t *copy=malloc(n);CHECK(copy);memcpy(copy,bytes,n);
            /* Older descriptors must reject the newly assigned rule bit. */
            if(!bad)corrupt(copy,n,base->original,6,'0');
            corrupt(copy,n,base->original,bad?(base->original?12:14):7,bad?32:base->original?'2':'4');
            CHECK(ssa_coop_preview_load(next,copy,n)==-1 && !next->loaded);free(copy);
        }
        CHECK(ssa_coop_preview_launch_settings(p,0,32,d,id,NULL,NULL)==-1);
        ssa_coop_preview_free(p);free(bytes);
    }
    free(p);free(next);
}
static void balance_damage(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    static const int incoming[2][6]={{15,23,38},{8,15,30,45,60,45}};SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    SsaCoopPreview *p=calloc(1,sizeof *p);CHECK(p);
    for(unsigned d=0;d<ssa_balance_count(base->balance_revision?base->balance_revision:SSA_ENEMY_BALANCE_SE1);++d){uint8_t id[32],*bytes=NULL;size_t n=0;
        CHECK(ssa_coop_preview_launch_settings(base,0,22,d,id,&bytes,&n)==1 && ssa_coop_preview_load(p,bytes,n)==1);
        for(unsigned observer=0;observer<2;++observer){CHECK(ssa_coop_preview_build_entry(p,0,observer,g,rom,rn)==1);
            SsaSettings prefs=SSA_SETTINGS_DEFAULT;
            CHECK(g->damage.alternate_balance && ssa_native_game_apply_view_settings(g,&prefs)==1 && g->damage.alternate_balance);
            CHECK(ssa_native_game_apply_settings(g,&prefs)==1 && g->damage.alternate_balance);
            SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];
            for(unsigned type=0xcd;type<=0xd8;++type){a->entity.type=a->script.type=(uint16_t)type;a->entity.body.flags=0;a->activation.health=100;
                for(unsigned slot=0;slot<2;++slot){SsaPlayerSpawn *player=&g->players[slot];
                    player->inventory.health=player->entity_health=100;player->inventory.stat_c4=player->inventory.stat_c6=0;
                    player->entity.body.flags=0x10;ssa_native_player_runtime(g,slot)->frame.timer=0;
                    CHECK(ssa_combat_runtime_damage(&g->combat,&player->entity,&a->entity,NULL,30,&g->combat_ops)==0);
                    CHECK(player->inventory.health==100-incoming[ssa_balance_classic(g->damage.alternate_balance)?1:0][d]);
                }
                CHECK(ssa_combat_runtime_damage(&g->combat,&a->entity,&g->players[0].entity,NULL,30,&g->combat_ops)==0);
                CHECK(a->activation.health==(g->damage.alternate_balance==SSA_ENEMY_BALANCE_SE1 && d==0?40:70));
                if(g->damage.alternate_balance==SSA_ENEMY_BALANCE_SE1){
                    a->entity.body.flags=0;a->activation.health=30000;
                    CHECK(ssa_combat_runtime_damage(&g->combat,&a->entity,&g->players[0].entity,NULL,UINT32_MAX,&g->combat_ops)==0);
                    CHECK(a->activation.health==0);
                }
            }
            ssa_native_game_free(g);
        }
        free(bytes);ssa_coop_preview_free(p);
    }
    free(p);free(g);
}
static void legacy_balance(const SsaCoopPreview *base,const uint8_t *rom,size_t rn,unsigned damage){
    SsaCoopPreview *old=calloc(1,sizeof *old),*next=calloc(1,sizeof *next);
    CHECK(old && next);
    for(unsigned d=0;d<3;++d){uint8_t id[32],modern[32],again[32],*bytes=NULL;size_t n=0;
        CHECK(ssa_coop_preview_launch_revision(base,0,31,d,SSA_ENEMY_BALANCE_LEGACY,id,&bytes,&n)==1);
        CHECK(ssa_coop_preview_launch_settings(base,0,31,d,modern,NULL,NULL)==1 && memcmp(id,modern,32));
        CHECK(ssa_coop_preview_load(old,bytes,n)==1 && old->balance_revision==SSA_ENEMY_BALANCE_LEGACY);
        CHECK(ssa_coop_preview_launch_settings(old,0,31,d,again,NULL,NULL)==1 && !memcmp(id,again,32));
        CHECK(ssa_coop_preview_launch_revision(base,0,31,d,SSA_ENEMY_BALANCE_SE1,again,NULL,NULL)==1 && !memcmp(modern,again,32));
        CHECK(ssa_coop_preview_launch_revision(base,0,15,d,SSA_ENEMY_BALANCE_LEGACY,again,NULL,NULL)==-1);
        CHECK(ssa_coop_preview_launch_revision(base,0,31,d,0,again,NULL,NULL)==-1);
        CHECK(ssa_coop_preview_launch_revision(base,0,31,d,SSA_ENEMY_BALANCE_SE1+1,again,NULL,NULL)==-1);
        for(unsigned op=0;op<3;++op){uint8_t *copy=NULL;size_t length=0;
            CHECK((op==0?ssa_coop_preview_launch(old,1,again,&copy,&length):op==1?
                ssa_coop_preview_launch_rules(old,0,16,again,&copy,&length):ssa_coop_preview_roster(old,1,again,&copy,&length))==1);
            CHECK(ssa_coop_preview_load(next,copy,length)==1 && next->balance_revision==SSA_ENEMY_BALANCE_LEGACY && next->difficulty==d);
            ssa_coop_preview_free(next);free(copy);
        }
        if(damage && d==1){balance_damage(old,rom,rn);lifecycle(old,rom,rn);}
        ssa_coop_preview_free(old);free(bytes);
    }
    free(old);free(next);
}
static void profiles(void){
    static const SsaEnemyBalance expected[6]={{25,100,100,50,200},{50,100,100,50,100},{100,100,100,50,100},{150,125,80,50,100},{200,125,80,50,100},{150,125,80,50,100}};
    static const SsaEnemyBalance legacy[3]={{50,85,125,75,100},{75,100,100,50,100},{125,115,80,40,100}};
    for(unsigned d=0;d<6;++d){SsaEnemyBalance p=ssa_enemy_balance(SSA_ENEMY_BALANCE_SE1,d);
        CHECK(!memcmp(&p,&expected[d],sizeof p));
        if(d<3){SsaEnemyBalance q=ssa_enemy_balance(SSA_ENEMY_BALANCE_LEGACY,d);CHECK(!memcmp(&q,&legacy[d],sizeof q));}
        for(unsigned type=0xcd;type<=0xd8;++type)for(unsigned weapon=1;weapon<=10;++weapon){
            unsigned armored=type>=0xd7 && (weapon==4 || weapon==5);
            CHECK(ssa_enemy_balance_boss_hit(SSA_ENEMY_BALANCE_SE1,d,type,weapon,100)==(armored?50u:100u));
            if(d<3)CHECK(ssa_enemy_balance_boss_hit(SSA_ENEMY_BALANCE_LEGACY,d,type,weapon,100)==(armored?legacy[d].boss_bullets:100u));
            CHECK(ssa_enemy_balance_boss_hit(SSA_ENEMY_BALANCE_ORIGINAL,d,type,weapon,100)==100);
        }
    }
}
static void rotation(void){
    SsaEntity e={0};int32_t delta;
    SsaEnemyMotion m={&e,0,0,100,0};
    for(unsigned tick=1;tick<=4;++tick)CHECK(ssa_enemy_turn_scaled(&m,1,tick,125,&delta)==0);
    CHECK(m.facing==5 && delta==97*256);
    m.facing=255;m.desired_facing=1;CHECK(ssa_enemy_turn_scaled(&m,1,3,125,&delta)==0 && m.facing==0);
    CHECK(ssa_enemy_turn_scaled(&m,1,4,125,&delta)==0 && m.facing==1);
    CHECK(ssa_enemy_turn_scaled(&m,1,5,125,&delta)==0 && m.facing==1 && !delta);
    m.facing=128;m.desired_facing=0;CHECK(ssa_enemy_turn_scaled(&m,1,1,100,&delta)==0 && m.facing==127 && delta==-32768);
    m.facing=0;m.desired_facing=128;CHECK(ssa_enemy_turn_scaled(&m,1,1,100,&delta)==0 && m.facing==1 && delta==32768);
    CHECK(ssa_enemy_turn_scaled(&m,256,1,125,&delta)==-1);
    CHECK(ssa_enemy_turn_scaled(&m,1,1,115,&delta)==-1);
    CHECK(ssa_enemy_turn_scaled(NULL,1,1,125,&delta)==-1);
    CHECK(ssa_enemy_turn_scaled(&m,1,1,125,NULL)==-1);
    static const uint32_t ends[]={0,1,4,5,UINT32_MAX};
    for(unsigned face=0;face<256;++face)for(unsigned target=0;target<256;target+=17){
        SsaEnemyMotion a={&e,0,(uint8_t)face,(uint8_t)target,0},b=a;int32_t da,db;
        CHECK(ssa_enemy_turn(&a,3,&da)==0 && ssa_enemy_turn_scaled(&b,3,7,0,&db)==0 && a.facing==b.facing && da==db);
        for(unsigned clock=0;clock<5;++clock)for(unsigned speed=100;speed<=125;speed+=25){
            a.facing=b.facing=(uint8_t)face;
            CHECK(ssa_enemy_turn_scaled(&a,8,ends[clock],speed,&da)==0);
            for(unsigned step=0;step<8;++step)CHECK(ssa_enemy_turn_scaled(&b,1,ends[clock]-7+step,speed,&db)==0);
            CHECK(a.facing==b.facing);
        }
    }
}
static void boss_hitscan(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    for(unsigned type=0xd7;type<=0xd8;++type)for(unsigned weapon=2;weapon<=5;++weapon)for(unsigned d=0;d<6;++d){
        unsigned ammo[2],shots[2],hits[2],lost[2];
        for(unsigned mode=0;mode<2;++mode){
            CHECK(ssa_native_game_init_room(g,rom,rn,base->campaign.maps[0],base->campaign.map_sizes[0])==1);
            SsaSettings prefs=SSA_SETTINGS_DEFAULT;prefs.alternate_balance=mode;
            CHECK(ssa_native_game_apply_settings(g,&prefs)==1 && g->damage.alternate_balance==mode*SSA_ENEMY_BALANCE_SE1);CHECK(ssa_native_game_balance(g,mode*SSA_ENEMY_BALANCE_SE1,mode?d:ssa_balance_base(SSA_ENEMY_BALANCE_SE1,d),0)==1);
            SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];CHECK(a->owned);
            CHECK(ssa_world_remove(&g->world,&a->entity)==1);a->entity.type=a->script.type=(uint16_t)type;
            a->entity.body.x=1536*65536;a->entity.body.y=512*65536;
            a->entity.radius=48*65536;a->entity.body.height=160*65536;
            CHECK(ssa_world_insert(&g->world,&a->entity)==1);a->entity.body.z=a->entity.body.floor*65536;
            a->entity.body.flags=2;a->activation.health=16000;a->activation.state=1;
            place(g,0,1536,256);g->players[0].motion.facing=0;g->players[0].motion.movement.heading=0;
            g->players[0].inventory.weapons=1023;for(unsigned w=0;w<10;++w)g->players[0].inventory.ammo[w]=1000;
            CHECK(ssa_native_game_select_weapon(g,weapon)==1);
            /* Exercise the real weapon trace, cadence and combat path against a
             * controlled stationary boss body, without AI altering its pose. */
            for(unsigned tick=0;tick<360;++tick){a->entity.body.flags&=(uint16_t)~1u;
                g->weapon_game.players=1;g->weapon_game.ticks=1;g->damage.frame_counter=tick;
                CHECK(ssa_weapon_runtime_step(&g->weapon,&g->weapon_game,tick>=60,tick==60,&g->weapon_ops)==0);
                CHECK(ssa_weapon_runtime_animate(&g->weapon,0,1)==0);
            }
            ammo[mode]=(unsigned)g->players[0].inventory.ammo[weapon-1];shots[mode]=g->weapon.shot_serial;
            hits[mode]=g->weapon.hits[weapon-1];lost[mode]=16000-a->activation.health;
            if(!shots[mode] || !hits[mode] || !lost[mode])fprintf(stderr,"shot fixture boss%x w%u d%u mode%u shots%u hits%u loss%u current%u flags%x keys%x y%d pose %d,%d eye%d target %d,%d,%d flags%x\n",
                type,weapon,d,mode,shots[mode],hits[mode],lost[mode],g->gameplay.weapon.current,g->gameplay.weapon.flags,g->gameplay.weapon.keys,g->weapon.object.y,
                g->players[0].entity.body.x/65536,g->players[0].entity.body.y/65536,g->player.camera.eye_z/65536,a->entity.body.x/65536,a->entity.body.y/65536,a->entity.body.height/65536,a->entity.body.flags);
            CHECK(shots[mode] && hits[mode] && lost[mode] && a->activation.health>0);
            ssa_native_game_free(g);
        }
        CHECK(ammo[0]==ammo[1] && shots[0]==shots[1] && hits[0]==hits[1]);
        if(weapon>=4)CHECK(lost[1]<lost[0]);
        if(weapon<4 && d==2)CHECK(lost[1]==lost[0]);
        printf("boss %x weapon%u difficulty%u: damage %u -> %u, shots %u, hits %u\n",type,weapon,d,lost[0],lost[1],shots[0],hits[0]);
    }
    CHECK(ssa_native_game_init_arena(g,rom,rn,12,2,0,20)==1);SsaSettings prefs=SSA_SETTINGS_DEFAULT;prefs.alternate_balance=1;
    CHECK(ssa_native_game_apply_settings(g,&prefs)==1 && !g->damage.alternate_balance);ssa_native_game_free(g);free(g);
}
static void live_balance(const SsaCoopPreview *base,const uint8_t *rom,size_t rn,unsigned boss){
    SsaCoopPreview *p=calloc(1,sizeof *p);CHECK(p);unsigned summons[6]={0};
    for(unsigned d=0;d<6;++d){uint8_t id[32],*bytes=NULL;size_t n=0;SsaCoopDigest expected[100];unsigned first_summon=0;
        CHECK(ssa_coop_preview_launch_settings(base,0,22,d,id,&bytes,&n)==1 && ssa_coop_preview_load(p,bytes,n)==1);
        for(unsigned observer=0;observer<2;++observer){SsaCoopSession *s=NULL;
            CHECK(ssa_coop_session_open(&s,bytes,n,0,observer,rom,rn,NULL)==1);SsaNativeGame *g=ssa_coop_session_game(s);
            SsaCoopMoveCommand cmd[2]={{0}};cmd[0].controls_enabled=cmd[1].controls_enabled=1;
            unsigned revision=g->damage.alternate_balance;
            g->damage.alternate_balance=0;CHECK(ssa_coop_session_step(s,1,0,cmd,2)==-1 && !g->frame_game.counter);
            g->damage.alternate_balance=revision==1?2:1;CHECK(ssa_coop_session_step(s,1,0,cmd,2)==-1 && !g->frame_game.counter);
            g->damage.alternate_balance=revision;
            g->coop_balance_revision=0;CHECK(ssa_coop_session_step(s,1,0,cmd,2)==-1 && !g->frame_game.counter);g->coop_balance_revision=revision;
            g->damage.god_mode=1;place(g,1,1880,512);unsigned moved=0,previous_x=0,contact=0;
            for(unsigned tick=0;tick<(boss?5400u:360u);++tick){
                if(boss)for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
                    if(!a->owned || !a->activation.state || a->activation.health<=0 || (a->entity.body.flags&1))continue;
                    if(i+1==g->custom.boss_actor){if(tick<4600 || g->custom.boss_armed!=3)continue;}
                    else if(!g->custom.armed_at[i] || g->custom.ticks-g->custom.armed_at[i]<32)continue;
                    g->damage.credit_player=2;
                    CHECK(ssa_combat_runtime_damage(&g->combat,&a->entity,&g->players[1].entity,NULL,32000,&g->combat_ops)==0);
                    g->damage.credit_player=0;
                }
                CHECK(ssa_coop_session_step(s,1,tick,cmd,2)==1);
                unsigned x=(unsigned)g->spawn.actors[g->custom.first_slot].entity.body.x;if(tick && x!=previous_x)++moved;previous_x=x;
                if(boss && !first_summon && g->custom.boss_armed)first_summon=tick;
                if(!boss && !contact && g->damage.enemy_hits[0])contact=tick;
                if(!(tick%60)){SsaCoopDigest digest;CHECK(ssa_coop_session_digest(s,1,tick+1,&digest)==1);
                    if(observer)CHECK(!memcmp(digest.value,expected[tick/60].value,32));else expected[tick/60]=digest;}
            }
            if(boss)CHECK(g->custom.boss_armed==3 && g->custom.defeated[g->custom.boss_actor-1] && !g->spawn.game.boss);
            else {CHECK(moved>0 && contact>0 && contact<360);printf("CD difficulty%u observer%u: moved %u ticks, first contact %u\n",d,observer,moved,contact);}
            CHECK(ssa_coop_session_close(&s)==1);
        }
        printf("live difficulty%u boss%u: both observers match; first summon %u\n",d,boss,first_summon);
        summons[d]=first_summon;ssa_coop_preview_free(p);free(bytes);
    }
    if(boss)CHECK(summons[0]==summons[1] && summons[1]==summons[2] && summons[2]>summons[3] && summons[3]==summons[4] && summons[4]==summons[5] && summons[5]>0);
    free(p);
}
static void original_balance(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    for(unsigned d=0;d<6;++d)for(unsigned map=0;map<12;++map){uint8_t id[32],*bytes=NULL;size_t n=0;SsaCoopDigest expected;
        CHECK(ssa_coop_preview_launch_settings(base,map,22,d,id,&bytes,&n)==1);
        for(unsigned observer=0;observer<2;++observer){SsaCoopSession *s=NULL;
            CHECK(ssa_coop_session_open(&s,bytes,n,map,observer,rom,rn,NULL)==1);
            SsaNativeGame *g=ssa_coop_session_game(s);CHECK(g->level==map && g->damage.difficulty==ssa_balance_base(SSA_ENEMY_BALANCE_SE1,d) && g->damage.balance_difficulty==d && g->damage.alternate_balance);
            g->damage.god_mode=1;SsaCoopMoveCommand cmd[2]={{0}};cmd[0].controls_enabled=cmd[1].controls_enabled=1;
            for(unsigned tick=0;tick<120;++tick)CHECK(ssa_coop_session_step(s,1,tick,cmd,2)==1);
            SsaCoopDigest digest;CHECK(ssa_coop_session_digest(s,1,120,&digest)==1);
            if(observer)CHECK(!memcmp(digest.value,expected.value,32));else expected=digest;
            CHECK(ssa_coop_session_close(&s)==1);
        }
        free(bytes);
    }
}
#include "test_se1_rules.inc"
int main(int argc,char **argv){CHECK(argc==6);size_t rn,n;uint8_t *rom=read_file(argv[1],&rn);
    profiles();progress_rules();
    rotation();
    CHECK(ssa_enemy_balance_damage(0,125)==0 && ssa_enemy_balance_damage(UINT32_MAX,125)==UINT32_MAX);
    CHECK(ssa_enemy_balance_speed(INT32_MAX,115)==INT32_MAX && ssa_enemy_balance_speed(INT32_MIN,115)==INT32_MIN);
    CHECK(ssa_enemy_balance_period(1,80)==1 && ssa_enemy_balance_period(65535,125)==65535);
    uint8_t *original_bytes=NULL;size_t original_size=0;SsaCoopPreview *p=calloc(1,sizeof *p);CHECK(p);
    CHECK(ssa_coop_preview_original(rom,rn,2,&original_bytes,&original_size,NULL)==1);
    CHECK(ssa_coop_preview_load(p,original_bytes,original_size)==1);balance_packages(p);legacy_balance(p,rom,rn,0);original_balance(p,rom,rn);ssa_coop_preview_free(p);free(original_bytes);
    for(unsigned file=2;file<6;++file){uint8_t *bytes=read_file(argv[file],&n);CHECK(ssa_coop_preview_load(p,bytes,n)==1);
        balance_packages(p);
        if(file==2){p->rules|=16;lifecycle(p,rom,rn);}
        if(file==3){player_rules(p,rom,rn);balance_damage(p,rom,rn);legacy_balance(p,rom,rn,1);boss_hitscan(p,rom,rn);live_balance(p,rom,rn,0);}
        if(file>=4)live_balance(p,rom,rn,1);
        ssa_coop_preview_free(p);free(bytes);
    }
    free(p);free(rom);printf("PASS alternate enemy balance: %u checks; legacy/new descriptors, real hitscan cadence/damage, both bosses/phases/deaths,6 difficulties, observer agreement, host isolation and lifecycle\n",checks);return 0;
}
