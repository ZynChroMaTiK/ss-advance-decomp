/* Controlled checked-owner loopback. Render a committed snapshot twice, with
 * and without the detached layer, and exercise all three output paths. */
#include "ssa/settings.h"
#include "../src/coop_internal.h"
#include "../src/coop_visuals.inc"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"visual line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned visual_ticks,visual_frames,visual_pixels[3],visual_teams,visual_slots;
static unsigned visual_hud_cases;
static const SsaActorSource *visual_player(const SsaNativeGame *g,unsigned slot){
    for(unsigned i=0;i<g->spawn.pool.active_count;++i)
        if(g->sources[i].entity==&g->players[slot].entity)return &g->sources[i];
    return NULL;
}
static void visual_badges(const SsaNativeGame *g){
    static const unsigned pickups[]={0,SSA_ACTOR_CHAINSAW_BADGE,32,33,34,37,35,41,39,40,38};
    for(unsigned slot=0;slot<g->player_count;++slot){
        const SsaActorSource *s=visual_player(g,slot);
        const SsaPlayerSpawn *p=&g->players[slot];
        SsaActorSource badge;SsaEntity body;
        CHECK(s && s->owner==g->player_colors[slot]);
        if(slot==g->local_player || p->inventory.health<=0 || (p->motion.movement.flags&0x10)){
            CHECK(!s->overhead_animation && !ssa_actor_overhead(s,&badge,&body));
            continue;
        }
        unsigned weapon=g->remote_gameplay[slot].weapon.current;
        CHECK(weapon>=1 && weapon<=10 && s->overhead_animation==pickups[weapon]);
        CHECK(ssa_actor_overhead(s,&badge,&body)==1 && badge.half_size &&
              body.body.z==p->entity.body.z+p->entity.body.height+24*65536 &&
              ssa_actor_assets_image(&g->actor_assets,badge.animation,badge.frame+1));
    }
}
/* Observer 0 faces teammate 1. Change only the equipped weapon, leaving the
 * pending selection untouched. Zero provides the same scene without an icon. */
static void visual_weapon_icons(SsaNativeGame *g,SsaPcRenderer *r,SsaVulkanRenderer *vk){
    SsaWeaponControl *w=&g->remote_gameplay[1].weapon;
    SsaPlayerSpawn *p=&g->players[1];
    uint32_t saved=w->current,game=state(g),plain[3]={0};
    int16_t health=p->inventory.health;
    CHECK(!g->local_player && g->player_count==2 && health>0);
    for(unsigned weapon=0;weapon<=10;++weapon){
        w->current=weapon;
        CHECK(ssa_native_game_draw(g)==1);
        if(weapon)visual_badges(g);
        else CHECK(visual_player(g,1) && !visual_player(g,1)->overhead_animation);
        for(unsigned mode=0;mode<3;++mode){
            uint32_t h=2166136261u;
            if(!mode)bytes(&h,g->rgb555,sizeof g->rgb555);
            else{
                r->hardware=mode==2?ssa_vulkan_backend(vk):NULL;
                CHECK(ssa_pc_renderer_draw(r,g)==1);
                bytes(&h,r->pixels,r->width*r->height*sizeof *r->pixels);r->hardware=NULL;
            }
            if(!weapon)plain[mode]=h;
            else CHECK(h!=plain[mode]);
        }
    }
    w->current=saved;p->inventory.health=0;
    CHECK(ssa_native_game_prepare_view(g)==1);visual_badges(g);
    p->inventory.health=health;
    CHECK(ssa_native_game_prepare_view(g)==1);visual_badges(g);
    CHECK(state(g)==game);
}
/* Exercise the actual 32-projection collector even on a sector-tree fixture.
 * Fifteen visible players leave two spare slots for pickup icons. */
static void visual_crowd(const SsaNativeGame *g){
    SsaWorldVisibility v={0};SsaActorQueue q={0};SsaRenderCamera camera={0};
    SsaActorProjector projector={&g->actor_assets,&g->math,&camera,&q};
    SsaEntity bodies[15],*head=NULL;SsaActorSource sources[15];SsaWorld world={0};
    SsaMapAssets map=g->map;uint16_t visited=1;
    map.sector_count=1;world.collision.map=&map;world.sectors=&head;world.entity_count=15;
    v.map=&map;v.sector_visited=&visited;v.sector_words=1;v.head=v.tail=UINT16_MAX;
    camera.cosine=65536;camera.z=80*65536;
    for(unsigned i=0;i<15;++i){
        sources[i]=*visual_player(g,i+1);bodies[i]=*sources[i].entity;
        bodies[i].body.x=((int)i-7)*32*65536;bodies[i].body.y=512*65536;bodies[i].body.z=0;
        bodies[i].sector=0;bodies[i].owner=&world;bodies[i].sector_next=head;head=&bodies[i];
        sources[i].entity=head;
    }
    CHECK(ssa_actor_queue_begin(&q,&v)==1 && ssa_actor_collect(&projector,&world,sources,15)==1);
    CHECK(q.projection_count==32);
    for(unsigned i=0;i<30;i+=2)CHECK(q.projections[i].animation==sources[14-i/2].animation);
    CHECK(q.projections[30].animation==sources[14].overhead_animation);
}
static void visual_original_hud(SsaNativeGame *g,SsaPcRenderer *r,SsaVulkanRenderer *vk){
    uint32_t gameplay=state(g);SsaWeaponObject weapon=g->weapon.object;
    SsaInventory inventory=g->players[g->local_player].inventory;
    unsigned style=g->hud_style,third=g->player.pose.third_person;
    g->hud_style=SSA_HUD_ORIGINAL;g->player.pose.third_person=0;
    /* Cache residency can settle over multiple draws without a game tick. */
    for(unsigned n=0;n<4;++n)CHECK(ssa_native_game_draw(g)==1);
    CHECK(g->original_hud_oam[0].count>0 && g->original_hud_oam[1].count>0 &&
          !g->original_hud_oam[2].count && g->original_hud_oam[3].count>0 &&
          g->original_hud_oam[4].count>0 && g->original_hud_oam[5].count>0);
    unsigned first=g->original_hud_oam[0].count;
    SsaSpriteOam stats=g->original_hud_oam[3];
    g->player.pose.third_person=1;CHECK(ssa_native_game_prepare_view(g)==1);
    visual_badges(g);
    CHECK(g->original_hud_oam[0].count<first && g->original_hud_oam[3].count==stats.count);
    g->player.pose.third_person=0;
    for(unsigned mode=0;mode<3;++mode){
        uint32_t pixels[2];
        for(unsigned hidden=0;hidden<2;++hidden){
            g->hud_suppressed=hidden;CHECK(ssa_native_game_draw(g)==1);
            uint32_t h=2166136261u;
            if(!mode)bytes(&h,g->rgb555,sizeof g->rgb555);
            else{r->hardware=mode==2?ssa_vulkan_backend(vk):NULL;
                CHECK(ssa_pc_renderer_draw(r,g)==1);bytes(&h,r->pixels,r->width*r->height*sizeof *r->pixels);r->hardware=NULL;}
            pixels[hidden]=h;
            if(hidden)for(unsigned group=0;group<6;++group)CHECK(!g->original_hud_oam[group].count);
        }
        CHECK(pixels[0]!=pixels[1]);++visual_hud_cases;
    }
    g->hud_suppressed=0;g->hud_style=style;g->player.pose.third_person=third;
    CHECK(state(g)==gameplay && !memcmp(&weapon,&g->weapon.object,sizeof weapon) &&
          !memcmp(&inventory,&g->players[g->local_player].inventory,sizeof inventory));
}
static void visual_draw(SsaNativeGame *g,SsaPcRenderer *r,SsaVulkanRenderer *vk,unsigned check_weapon){
    uint32_t hash[2][3];unsigned count=g->coop_visuals.count;
    uint32_t gameplay=state(g);
    SsaEntityPool pool=g->spawn.pool;
    SsaWeaponObject weapon=g->weapon.object;
    for(unsigned pass=0;pass<2;++pass){
        g->coop_visuals.count=pass?count:0;
        CHECK(ssa_native_game_draw(g)==1);
        visual_badges(g);
        if(check_weapon && !g->oam.count)fprintf(stderr,"weapon slot %u tick%u hp%d type%u flags%x owner%u anim%u frame%u index%u x%d y%d third%u\n",
            g->local_player,g->frame_game.counter,g->hud.health,weapon.type,weapon.flags,weapon.owner,weapon.animation,weapon.frame,weapon.frame_index,weapon.x,weapon.y,g->player.pose.third_person);
        if(check_weapon)CHECK(g->oam.count && g->hud.health==g->players[g->local_player].inventory.health);
        for(unsigned mode=0;mode<3;++mode){
            uint32_t h=2166136261u;
            if(!mode)bytes(&h,g->rgb555,sizeof g->rgb555);
            else{
                r->hardware=mode==2?ssa_vulkan_backend(vk):NULL;
                CHECK(ssa_pc_renderer_draw(r,g)==1);
                bytes(&h,r->pixels,r->width*r->height*sizeof *r->pixels);r->hardware=NULL;
            }
            hash[pass][mode]=h;++visual_frames;
        }
        CHECK(state(g)==gameplay && !memcmp(&weapon,&g->weapon.object,sizeof weapon) &&
              !memcmp(&pool,&g->spawn.pool,sizeof pool));
    }
    for(unsigned mode=0;mode<3;++mode){
        if(hash[0][mode]!=hash[1][mode])++visual_pixels[mode];
        else if(check_weapon==2){fprintf(stderr,"unchanged mode %u tick %u\n",mode,g->frame_game.counter);CHECK(0);}
    }
}
static void visual_team(SsaCoopConnectionConfig cfg,unsigned count,SsaPcRenderer *r,SsaVulkanRenderer *vk){
    SsaCoopChecked *peer[16]={0};unsigned seen[16]={0},observed[16]={0},gen=2+cfg.friendly_fire;
    unsigned done=0,held=0;
    for(unsigned i=0;i<count;++i){
        cfg.observer=i;
        CHECK(ssa_coop_checked_open(&peer[i],&cfg,i?"127.0.0.1":NULL,i?ssa_coop_checked_port(peer[0]):0,0,NULL)==1);
        SsaNativeGame *g=ssa_coop_checked_game(peer[i]);
        CHECK(g->coop_visuals.enabled && !g->coop_visuals.count && !g->hud_suppressed && g->hud_style==SSA_HUD_CLASSIC);
        int x=g->plan.player_starts[0].x-128;
        g->damage.god_mode=1;
        for(unsigned j=0;j<count;++j)place(g,j,x+128+(int)(j%4)*128,x+128+(int)(j/4)*128,0);
        place(g,0,x+1408,x+200,0);place(g,1,x+1536,x+600,0);
        ++visual_slots;
    }
    for(unsigned now=0;now<90000 && done<count;now+=2){
        done=0;
        for(unsigned k=count;k;--k){
            unsigned i=k-1;SsaCoopChecked *c=peer[i];
            CHECK(ssa_coop_checked_poll(c,now)==0);
            SsaCoopCheckedInfo a=info(c);if(a.state!=SSA_CHECKED_INPUT)continue;
            unsigned t=a.current.tick;
            CHECK(a.current.generation==gen && a.verification.state==SSA_COOP_VERIFY_MATCHED);
            SsaNativeGame *g=ssa_coop_checked_game(c);
            if(t==350){
                if(!(seen[i]&1) || !(seen[i]&16))fprintf(stderr,"missing burst slot%u mask%x shots%u/%u\n",i,seen[i],g->weapon_game.shots[2],g->weapon_game.shots[5]);
                CHECK((seen[i]&17)==17 && (seen[i]&(3u<<11))==(i==1?3u<<11:0));
                CHECK(!g->coop_visuals.count && !g->coop_visuals.dropped && !g->coop_visuals.flash);
                CHECK(g->spawn.pool.active_count==count);
                CHECK(!!observed[i]==(i==1));++done;continue;
            }
            if(!a.submitted){
                unsigned mask=0;
                for(unsigned j=0;j<g->coop_visuals.count;++j){
                    const SsaCoopParticle *p=&g->coop_visuals.particles[j];
                    CHECK(!p->entity.owner && p->entity.type==0x96 && p->id<16 &&
                          p->animation.animation==g->particle_rules.animation[p->id]);
                    if(p->entity.body.flags&0x2000)CHECK(i==1 && (p->id==11 || p->id==12));
                    mask|=1u<<p->id;
                }
                if(t==36){
                    CHECK(!g->coop_weapon_controls && !g->coop_weapon_attacks && g->weapon.object.y==0xa000);
                    visual_draw(g,r,vk,1);
                    visual_original_hud(g,r,vk);
                    if(!i && count==2 && !cfg.friendly_fire)visual_weapon_icons(g,r,vk);
                    if(!i && count==16 && !cfg.friendly_fire)visual_crowd(g);
                }
                if(mask&~seen[i]){
                    unsigned muzzle=(mask&~seen[i])&((1u<<11)|(1u<<12));
                    visual_draw(g,r,vk,muzzle?2:0);
                    if(muzzle){
                        g->player.pose.third_person=1;
                        CHECK(ssa_native_game_prepare_view(g)==1 && !g->oam.count);
                        unsigned start=g->spawn.pool.active_count+g->static_prop_count+g->corpse_count;
                        for(unsigned j=0;j<g->coop_visuals.count;++j)CHECK(!(g->sources[start+j].flags&0x2000));
                        g->player.pose.third_person=0;
                    }
                }
                if(g->coop_visuals.flash){CHECK(i==1);++observed[i];}
                seen[i]|=mask;
                SsaCoopMoveCommand cmd={0};cmd.controls_enabled=1;
                if(i==1){
                    cmd.weapon=t==100?6:t==205?8:0;
                    cmd.fire_pressed=t==40 || t==165 || t==270;
                    cmd.fire_held=cmd.fire_pressed || (t>40 && t<55);
                }
                CHECK(ssa_coop_checked_submit(c,gen,t,&cmd,now)==1);
            }
            if(!i && t==41 && held++<12)continue;
            int rc=ssa_coop_checked_step(c,gen,t,now);CHECK(rc==0 || rc==1);
            if(rc)++visual_ticks;
        }
    }
    CHECK(done==count);
    for(unsigned i=0;i<count;++i)CHECK(ssa_coop_checked_close(&peer[i])==1);
    ++visual_teams;
}
/* Inject a burst through the native creator, then retire it through normal
 * session steps. Exercise both the per-tick and live presentation bounds. */
static void visual_capacity(SsaCoopConnectionConfig cfg,SsaPcRenderer *r,SsaVulkanRenderer *vk){
    SsaCoopSession *s=NULL;SsaCoopDigest before,after;
    CHECK(ssa_coop_session_open(&s,cfg.package,cfg.package_size,0,0,cfg.rom,cfg.rom_size,NULL)==1);
    SsaNativeGame *g=ssa_coop_session_game(s);
    CHECK(visuals_open(g)==1 && ssa_coop_session_digest(s,1,0,&before)==1);
    SsaCoopMoveCommand cmd[2]={{0}};
    SsaCoopEffectSounds batch={0};SsaCoopDamageSounds damage={0};
    const SsaBody *body=&g->players[1].entity.body;
    g->coop_effect_sounds=&batch;
    for(unsigned i=0;i<101;++i)ssa_coop_effect_particle(g,i<16?i:0,body->x,body->y,body->z);
    g->coop_effect_sounds=NULL;
    CHECK(batch.particle_count==100 && batch.dropped==1 && batch.count==93 && !batch.error);
    visuals_tick(g,&batch,&damage,cmd,g->gameplay.weapon.requested,g->weapon.shot_serial);
    CHECK(g->coop_visuals.count==100 && g->coop_visuals.dropped==1);
    for(unsigned i=0;i<16;++i){
        const SsaCoopParticle *p=&g->coop_visuals.particles[i];
        CHECK(p->id==i && p->animation.animation==g->particle_rules.animation[i] &&
              !!(p->entity.body.flags&0x2000)==(i>=8 && i<=12));
    }
    visuals_emit(g,&batch);
    CHECK(g->coop_visuals.count==100 && g->coop_visuals.dropped==102);
    SsaCoopVisuals frozen=g->coop_visuals;
    g->frame_game.flags|=1;
    CHECK(ssa_coop_session_step(s,1,0,cmd,2)==0);
    g->frame_game.flags&=~1u;
    CHECK(ssa_coop_session_step(s,1,1,cmd,2)==-1);
    visual_draw(g,r,vk,0);
    CHECK(!memcmp(&frozen,&g->coop_visuals,sizeof frozen) &&
          ssa_coop_session_digest(s,1,0,&after)==1 && !memcmp(&before,&after,sizeof before));
    for(unsigned t=0;t<180 && g->coop_visuals.count;++t)CHECK(ssa_coop_session_step(s,1,t,cmd,2)==1);
    CHECK(!g->coop_visuals.count && g->coop_visuals.dropped==102 && ssa_coop_session_close(&s)==1);
    puts("PASS 16 particle types 100 live 102 dropped 93 sound cues");
}
static int visual_gate(PathChar **argv){
    size_t rn,n;uint8_t *rom=readfile(argv[1],&rn);
    SsaPcRenderer r={0};CHECK(ssa_pc_renderer_resize(&r,320,240)==1);
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
    for(unsigned k=0;k<3;++k){
        unsigned count=k==0?2:k==1?4:16;
        uint8_t *data=readfile(argv[k+2],&n);
        for(unsigned ff=0;ff<2;++ff){
            SsaCoopConnectionConfig cfg={data,n,rom,rn,0,0,ff};
            if(!k && !ff)visual_capacity(cfg,&r,vk);
            visual_team(cfg,count,&r,vk);
        }
        free(data);
    }
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
    ssa_pc_renderer_free(&r);free(rom);
    printf("PASS checked visuals %u teams %u observers %u steps %u draws %u original %u software %u Vulkan differences\n",
           visual_teams,visual_slots,visual_ticks,visual_frames,visual_pixels[0],visual_pixels[1],visual_pixels[2]);
    printf("PASS Original co-op HUD: %u renderer/observer cases, isolated stats and first-person weapon layers\n",visual_hud_cases);
    return 0;
}
