/* Controlled integration cases; input-only play is a separate executable. */
static const unsigned original_exits[12]={3,8,8,11,7,13,9,5,8,3,7,11};
typedef struct OriginalCancel {unsigned calls,stop;} OriginalCancel;
static int original_cancel(void *v){OriginalCancel *c=v;return ++c->calls!=c->stop;}
static void package_cases(const uint8_t *rom,size_t size){
    players=4;map=tick=0;uint8_t *bytes=NULL;size_t length=0;
    for(unsigned stop=1;stop<=13;++stop){OriginalCancel c={0,stop};SsaLoadControl control={original_cancel,&c};size_t untouched=123;
        CHECK(ssa_coop_preview_original(rom,size,players,&bytes,&untouched,&control)==-1 && !bytes && untouched==123 && c.calls==stop);}
    CHECK(ssa_coop_preview_original(rom,size,players,&bytes,&length,NULL)==1);
    SsaCoopPreview *p=calloc(1,sizeof *p),*q=calloc(1,sizeof *q);CHECK(p && q);
    CHECK(ssa_coop_preview_load(p,bytes,length)==1);
    for(size_t n=0;n<length;++n)CHECK(ssa_coop_preview_load(q,bytes,n)==-1 && !q->loaded && !q->campaign.storage);
    static const unsigned offsets[]={8,10,12,53,54};static const uint8_t invalid[]={17,12,16,1,1};
    for(unsigned i=0;i<sizeof offsets/sizeof *offsets;++i){unsigned at=offsets[i];uint8_t old=bytes[at];bytes[at]=invalid[i];
        CHECK(ssa_coop_preview_load(q,bytes,length)==-1 && !q->loaded && !q->campaign.storage);bytes[at]=old;}
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);p->launch_hashes[0][0]^=1;
    CHECK(ssa_coop_preview_build_entry(p,0,0,g,rom,size)==-1 && !g->loaded);p->launch_hashes[0][0]^=1;
    ++p->starts[0][0].x;CHECK(ssa_coop_preview_build_entry(p,0,0,g,rom,size)==-1 && !g->loaded);--p->starts[0][0].x;
    for(unsigned start=0;start<12;++start)for(unsigned rules=0;rules<16;++rules){uint8_t identity[32],*next=NULL;size_t n=0;
        CHECK(ssa_coop_preview_launch_rules(p,start,rules,identity,&next,&n)==1 && ssa_coop_preview_load(q,next,n)==1);
        CHECK(q->original && q->start_map==start && q->rules==rules && !memcmp(identity,q->identity,32));
        ssa_coop_preview_free(q);free(next);}
    for(unsigned mask=1;mask<16;mask+=2){uint8_t identity[32],*next=NULL;size_t n=0;unsigned count=0;
        CHECK(ssa_coop_preview_roster(p,mask,identity,&next,&n)==1 && ssa_coop_preview_load(q,next,n)==1);
        for(unsigned i=0;i<4;++i)if(mask&(1u<<i)){for(unsigned level=0;level<12;++level)
            CHECK(!memcmp(&q->starts[level][count],&p->starts[level][i],sizeof(SsaSpawnMarker)));++count;}
        CHECK(q->player_count==count && !memcmp(identity,q->identity,32));
        CHECK(ssa_coop_preview_build_entry(q,0,count-1,g,rom,size)==1);ssa_native_game_free(g);
        ssa_coop_preview_free(q);free(next);
    }
    ssa_coop_preview_free(p);free(p);free(q);free(g);free(bytes);
    fprintf(stderr,"PACKAGES truncation, cancellation, ROM/starts, all maps/rules, eight rosters\n");
}
static void transitions(const uint8_t *rom,size_t size){
    uint8_t *bytes=NULL;size_t length=0;players=2;
    CHECK(ssa_coop_preview_original(rom,size,players,&bytes,&length,NULL)==1);
    SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,bytes,length,0,0,rom,size,NULL)==1);
    for(map=0;map<12;++map){SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(s,&info)==1 && info.map==map);
        SsaNativeGame *g=ssa_coop_session_game(s);CHECK(g->coop_original && !g->coop_original_exit);
        CHECK(ssa_coop_session_advance(s,info.generation,info.tick,NULL)==0);
        CHECK(ssa_level_runtime_enqueue(&g->level_runtime,original_exits[map])==0);
        SsaCoopMoveCommand commands[16]={0};CHECK(ssa_coop_session_step(s,info.generation,info.tick,commands,players)==1);
        CHECK(ssa_coop_session_info(s,&info)==1 && ssa_coop_session_at_exit(s)==1);
        /* A dead teammate must not allow an invalid carried entry. */
        int16_t health=g->players[1].inventory.health;g->players[1].inventory.health=0;
        CHECK(ssa_coop_session_at_exit(s)==0);g->players[1].inventory.health=health;
        uint16_t owned=g->players[0].inventory.weapons;
        CHECK(ssa_coop_session_advance(s,info.generation,info.tick,NULL)==(map==11?2:1));
        CHECK(ssa_coop_session_info(s,&info)==1);
        if(map<11){g=ssa_coop_session_game(s);CHECK(info.map==map+1 && !info.tick && g->players[0].inventory.weapons==owned);
            g->map.data[g->map.sectors+20*(unsigned)g->players[0].entity.sector+10]=255;
            CHECK(ssa_coop_session_step(s,info.generation,0,commands,players)==SSA_COOP_TRAVERSE_FATAL);
            CHECK(ssa_coop_session_info(s,&info)==1 && info.status==SSA_COOP_SESSION_FATAL);
            CHECK(ssa_coop_session_retry(s,info.generation,info.tick,NULL)==1);
            g=ssa_coop_session_game(s);CHECK(g->players[0].inventory.health==100 && !g->coop_original_exit);
        }else CHECK(info.status==SSA_COOP_SESSION_COMPLETE);
    }
    CHECK(ssa_coop_session_close(&s)==1);free(bytes);
    fprintf(stderr,"TRANSITIONS 12 native exits, 11 carry/retry boundaries\n");
}
static void queue_cases(const uint8_t *rom,size_t size){
    players=2;map=tick=0;uint8_t *bytes=NULL;size_t length=0;
    CHECK(ssa_coop_preview_original(rom,size,players,&bytes,&length,NULL)==1);
    SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,bytes,length,0,0,rom,size,NULL)==1);
    SsaNativeGame *g=ssa_coop_session_game(s);
    CHECK(!g->level_runtime.script.count);
    for(unsigned i=0;i<5;++i)CHECK(ssa_level_runtime_enqueue(&g->level_runtime,1)==0);
    for(unsigned i=0;i<256;++i)CHECK(ssa_level_runtime_enqueue(&g->level_runtime,1+i%5)==0);
    CHECK(g->level_runtime.script.count==5 && g->coop_original_pending_count==256);
    CHECK(ssa_level_runtime_enqueue(&g->level_runtime,1)==-1 && ssa_level_runtime_enqueue(&g->level_runtime,0)==-1);
    CHECK(ssa_coop_original_valid(g));
    for(unsigned i=0;i<256;++i)CHECK(g->coop_original_pending[i]==1+i%5);
    SsaCoopMoveCommand commands[16]={0};SsaNativeGame *before=malloc(sizeof *before);CHECK(before);
    g->frame_game.flags|=1;
    memcpy(before,g,sizeof *before);
    CHECK(ssa_coop_session_step(s,1,0,commands,players)==0);
    CHECK(!memcmp(before,g,sizeof *before));free(before);
    g->frame_game.flags&=~1u;
    /* Free all VM slots in this controlled fixture, then verify FIFO drain. */
    CHECK(ssa_level_script_reset(&g->level_runtime.script));
    CHECK(ssa_coop_session_step(s,1,0,commands,players)==1);
    CHECK(g->coop_original_pending_count==251);
    for(unsigned i=0;i<251;++i)CHECK(g->coop_original_pending[i]==1+(i+5)%5);
    CHECK(ssa_coop_session_close(&s)==1);free(bytes);
}
static void weapon_cases(const uint8_t *rom,size_t size){
    players=2;map=0;uint8_t *bytes=NULL;size_t length=0;
    CHECK(ssa_coop_preview_original(rom,size,players,&bytes,&length,NULL)==1);
    for(unsigned weapon=1;weapon<=10;++weapon){SsaCoopSession *s[2]={0};SsaNativeGame *g[2];
        for(unsigned j=0;j<2;++j){CHECK(ssa_coop_session_open(&s[j],bytes,length,0,j,rom,size,NULL)==1);
            g[j]=ssa_coop_session_game(s[j]);g[j]->damage.god_mode=1;
            if(weapon==7 || weapon==9){SsaSpawnMarker starts[16];CHECK(ssa_native_coop_original_starts(rom,size,0,starts,16,0)==1);
                SsaPlayerSpawn *guest=&g[j]->players[1];CHECK(ssa_world_remove(&g[j]->world,&guest->entity)==1);
                guest->entity.body.x=starts[15].x*65536;guest->entity.body.y=starts[15].y*65536;
                CHECK(ssa_world_insert(&g[j]->world,&guest->entity)==1);
                guest->motion.x=guest->entity.body.x;guest->motion.y=guest->entity.body.y;
                CHECK(ssa_level_runtime_enqueue(&g[j]->level_runtime,1)==0);
                g[j]->players[0].motion.movement.heading=ssa_direction(&g[j]->math,
                    (int16_t)(starts[1].x-starts[0].x),(int16_t)(starts[1].y-starts[0].y));
            }
            /* Explicit fixture loadout, distinct from input-only earned weapons. */
            for(unsigned p=0;p<players;++p){g[j]->players[p].inventory.weapons=1023;
                CHECK(ssa_inventory_fill_ammo(&g[j]->players[p].inventory,&g[j]->inventory_rules,players)==0);}}
        unsigned fired=0,converted=0;
        for(tick=0;tick<720;++tick){SsaCoopDigest reference;
            for(unsigned j=0;j<2;++j){SsaCoopMoveCommand cmd[16]={0};
                if((weapon==7 || weapon==9) && tick<100)for(unsigned k=0;k<100;++k){SsaScriptActor *a=&g[j]->spawn.actors[k];
                    if(!a->owned || a->entity.type<0xcd || a->entity.type>0xd6 || a->activation.health<=0)continue;
                    const SsaSpawnMarker *target=&g[j]->plan.player_starts[1];
                    CHECK(ssa_world_remove(&g[j]->world,&a->entity)==1);
                    a->entity.body.x=target->x*65536;a->entity.body.y=target->y*65536;
                    CHECK(ssa_world_insert(&g[j]->world,&a->entity)==1);a->entity.body.z=a->entity.body.floor*65536;break;}
                cmd[0].controls_enabled=1;cmd[0].weapon=tick?0:weapon;
                cmd[0].fire_held=tick>=40 && tick<100;cmd[0].fire_pressed=tick==40;
                int result=ssa_coop_session_step(s[j],1,tick,cmd,players);
                if(result!=1)fprintf(stderr,"WEAPON %u result %d error %u\n",weapon,result,g[j]->error_line);
                CHECK(result==1);SsaCoopDigest digest;CHECK(ssa_coop_session_digest(s[j],1,tick+1,&digest)==1);
                if(j)CHECK(!memcmp(&reference,&digest,sizeof digest));else reference=digest;
                fired|=g[j]->weapon_game.shots[weapon-1]!=0;
                for(unsigned k=0;k<100;++k)converted|=(g[j]->spawn.actors[k].entity.body.flags&0x400)!=0;
            }
        }
        CHECK(fired && (weapon!=7 || converted));for(unsigned j=0;j<2;++j)CHECK(ssa_coop_session_close(&s[j])==1);
        fprintf(stderr,"WEAPON %u passed 720 ticks, both observers\n",weapon);
    }
    free(bytes);
}
static void respawn_cases(const uint8_t *rom,size_t size){
    const unsigned levels[]={0,5,6,11};
    for(players=2;players<=16;players*=8){uint8_t *bytes=NULL;size_t length=0;
        CHECK(ssa_coop_preview_original(rom,size,players,&bytes,&length,NULL)==1);
        for(unsigned n=0;n<4;++n){map=levels[n];SsaCoopSession *s[2]={0};
            for(unsigned j=0;j<2;++j){CHECK(ssa_coop_session_open(&s[j],bytes,length,map,j?players-1:0,rom,size,NULL)==1);
                CHECK(ssa_coop_session_lifecycle_start(s[j],1,0)==1);SsaNativeGame *g=ssa_coop_session_game(s[j]);
                g->damage.god_mode=1;g->players[1].inventory.health=g->players[1].entity_health=0;
                CHECK(ssa_coop_session_respawn(s[j],2,0,1)==0);}
            for(tick=0;tick<301;++tick){SsaCoopDigest reference;SsaCoopMoveCommand cmd[16]={0};
                for(unsigned j=0;j<2;++j){CHECK(ssa_coop_session_step(s[j],2,tick,cmd,players)==1);SsaCoopDigest digest;
                    CHECK(ssa_coop_session_digest(s[j],2,tick+1,&digest)==1);
                    if(j)CHECK(!memcmp(&reference,&digest,sizeof digest));else reference=digest;}}
            SsaCoopDigest reference;
            for(unsigned j=0;j<2;++j){CHECK(ssa_coop_session_respawn(s[j],2,301,1)==1);
                CHECK(ssa_coop_session_game(s[j])->players[1].inventory.health==100);SsaCoopDigest digest;
                CHECK(ssa_coop_session_digest(s[j],3,301,&digest)==1);
                if(j)CHECK(!memcmp(&reference,&digest,sizeof digest));else reference=digest;
                CHECK(ssa_coop_session_close(&s[j])==1);}
        }free(bytes);
    }
    fprintf(stderr,"RESPAWN eight original level/roster cases, both observers\n");
}
