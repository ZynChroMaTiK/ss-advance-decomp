#include "ssa/difficulty_progress.h"
#include "ssa/sprite_fade.h"
#include "ssa/actor_raster.h"
#include "test_sprite_fade.inc"
static void progress_rules(void){
    sprite_fade_raster();
    SsaSeriousProgress p={0},q={0};uint8_t other[32]={77},bytes[SSA_SERIOUS_BYTES];
    for(unsigned d=0;d<6;++d)if(d!=4)CHECK(!ssa_serious_complete(&p,ssa_advance_progress_key,12,0,2,d) && !p.count);
    CHECK(!ssa_serious_complete(&p,ssa_advance_progress_key,12,0,1,1) && !p.count);
    CHECK(ssa_serious_difficulty(0,2) && ssa_serious_difficulty(1,2) && !ssa_serious_difficulty(0,1));
    CHECK(ssa_serious_complete(&p,ssa_advance_progress_key,12,11,2,4)==1 && !ssa_serious_unlocked(&p,ssa_advance_progress_key,12));
    for(unsigned i=0;i<11;++i){CHECK(ssa_serious_complete(&p,ssa_advance_progress_key,12,i,2,4)==1);
        CHECK(ssa_serious_unlocked(&p,ssa_advance_progress_key,12)==(i==10));}
    CHECK(!ssa_serious_unlocked(&p,other,12) && !ssa_serious_unlocked(&p,ssa_advance_progress_key,11));
    CHECK(ssa_serious_complete(&p,other,2,1,2,4)==1 && !ssa_serious_unlocked(&p,other,2));
    size_t n=ssa_serious_encode(&p,bytes,sizeof bytes);CHECK(n && ssa_serious_decode(&q,bytes,n) && !memcmp(&p,&q,sizeof p));
    for(size_t i=0;i<n;++i){bytes[i]^=1;CHECK(!ssa_serious_decode(&q,bytes,n) && !memcmp(&p,&q,sizeof p));bytes[i]^=1;}
    CHECK(!ssa_serious_decode(&q,bytes,n-1) && ssa_serious_complete(&p,other,17,0,2,4)==-1);
    CHECK(ssa_serious_complete(&p,other,2,0,2,4)==1 && ssa_serious_unlocked(&p,other,2));
    for(unsigned id=0;id<100;++id)for(unsigned tick=0;tick<270;++tick){unsigned a=ssa_balance_opacity(tick,id);
        CHECK(a<=255 && a==ssa_balance_opacity(tick+135,id));}
    CHECK(ssa_balance_opacity(0,0)==0 && ssa_balance_opacity(30,0)==255 && ssa_balance_opacity(60,0)==255 && !ssa_balance_opacity(90,0));
    unsigned previous=16;for(unsigned fade=0;fade<256;++fade){unsigned coverage=0;
        for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x)coverage+=ssa_sprite_fade_visible(fade,x,y);
        CHECK(coverage<=previous && (!fade?coverage==16:fade==255?coverage==0:1));previous=coverage;}
}
static void pickup_no_event(void *v,enum SsaPickupEvent e,unsigned a,unsigned b){(void)v;(void)e;(void)a;(void)b;}
static void pickup_no_remove(void *v,SsaPickup *p){(void)v;(void)p;}
static int damage_no_event(void *v,const SsaCombatDamageTarget *t,SsaCombatDamageEvent e,uint32_t a,uint32_t b){(void)v;(void)t;(void)e;(void)a;(void)b;return 0;}
static void player_rules(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    SsaNativeGame *g=calloc(1,sizeof *g);SsaCoopPreview *p=calloc(1,sizeof *p);CHECK(g && p);
    SsaInventoryRules original;CHECK(ssa_inventory_rules_load(&original,rom,rn)==0);
    for(unsigned d=0;d<6;++d){uint8_t id[32],*bytes=NULL;size_t n=0;
        CHECK(ssa_coop_preview_launch_settings(base,0,22,d,id,&bytes,&n)==1 && ssa_coop_preview_load(p,bytes,n)==1);
        for(unsigned observer=0;observer<2;++observer){CHECK(ssa_coop_preview_build_entry(p,0,observer,g,rom,rn)==1);
            unsigned top=d<2?200:100,factor=d<2 || d==4?2:1;
            for(unsigned i=0;i<2;++i)CHECK(g->players[i].inventory.health==(int)top && g->players[i].entity_health==(int)top);
            for(unsigned j=0;j<10;++j){unsigned cap=original.ammo_capacity[j]*factor;CHECK(g->inventory_rules.ammo_capacity[j]==(cap>999?999:cap));}
            SsaPlayerSpawn *player=&g->players[0];player->inventory.health=player->entity_health=90;
            g->frame_game.flags|=1;ssa_native_game_balance_tick(g,120);CHECK(player->inventory.health==90 && !g->balance_regen[0]);g->frame_game.flags&=~1u;
            ssa_native_game_balance_tick(g,59);CHECK(player->inventory.health==90);
            ssa_native_game_balance_tick(g,1);CHECK(player->inventory.health==(d==0?91:90) && player->entity_health==player->inventory.health);
            if(!d){player->inventory.health=player->entity_health=199;ssa_native_game_balance_tick(g,600);CHECK(player->inventory.health==200 && !g->balance_regen[0]);}
            player->inventory.health=player->entity_health=0;ssa_native_game_balance_tick(g,120);CHECK(!player->inventory.health);
            player->inventory.health=player->entity_health=250;ssa_native_game_balance_tick(g,120);CHECK(player->inventory.health==250);
            SsaSettings prefs=SSA_SETTINGS_DEFAULT;CHECK(ssa_native_game_apply_view_settings(g,&prefs)==1 && player->inventory.health==250);
            SsaInventory inv={0};inv.health=99;SsaPickupGame pickup={0};pickup.rules=&g->inventory_rules;pickup.player_count=1;
            pickup.balance_revision=2;pickup.balance_difficulty=d;pickup.ops.event=pickup_no_event;pickup.ops.remove=pickup_no_remove;
            SsaPickupPlayer view={&inv,0xc9,0,0,NULL};SsaPickup item={0x30,0,NULL};
            CHECK(ssa_pickup_touch_pc(&pickup,&view,&item,0,0,1)==1 && inv.health==(int)(top==200?124:100));
            inv.health=(int16_t)top;item.item=0x30;CHECK(!ssa_pickup_touch_pc(&pickup,&view,&item,0,0,1));
            item.item=0x32;CHECK(ssa_pickup_touch_pc(&pickup,&view,&item,0,0,1)==1 && inv.health==(int)(top+100));
            CHECK(!ssa_pickup_touch_pc(&pickup,&view,&item,0,0,1));
            item.item=0x2c;CHECK(ssa_pickup_touch_pc(&pickup,&view,&item,0,0,1)==1 && inv.stat_c6==100);
            item.item=0x2f;CHECK(ssa_pickup_touch_pc(&pickup,&view,&item,0,0,1)==(top==200) && inv.stat_c4==(top==200?100:0));
            item.item=0x3a;CHECK(ssa_pickup_touch_pc(&pickup,&view,&item,0,0,1)==1 && inv.ammo[3]==(int)(50*factor));
            SsaCombatDamage damage={0};SsaCombatDamageOps ops={damage_no_event,NULL};SsaEntity projectile={0};projectile.type=0x65;
            damage.player_count=1;damage.alternate_balance=2;damage.balance_difficulty=d;
            damage.source=&projectile;damage.source_owner=&player->entity;damage.local_player=0;
            uint16_t timer=0;player->entity.body.flags=0x10;player->inventory.health=200;player->inventory.stat_c4=player->inventory.stat_c6=0;
            SsaCombatDamageTarget target={&player->entity,&player->inventory.health,&timer,&player->inventory};
            CHECK(ssa_combat_damage(&damage,&target,30,&ops)==0 && player->inventory.health==(d<2?200:170));
            player->entity.body.flags=0x10;player->inventory.health=200;player->inventory.stat_c6=100;damage.source_owner=NULL;projectile.type=0xcd;
            static const int damage_amount[]={8,15,30,45,60,45};unsigned absorb=(unsigned)damage_amount[d]*2/3;
            CHECK(ssa_combat_damage(&damage,&target,30,&ops)==0 && player->inventory.health==200-damage_amount[d]+(int)absorb && player->inventory.stat_c6==100-(int)absorb);
            /* Mental changes view metadata, never bodies/AI; native GBA draws
             * exercise the same coverage as Software/Vulkan materials. */
            if(d==5){SsaScriptActor *enemy=&g->spawn.actors[g->custom.first_slot];CHECK(enemy->owned);
                /* This entry's scripted enemy starts dormant. Give the render
                 * fixture a living body without running its encounter. */
                enemy->activation.health=100;enemy->entity.type=0xcd;
                for(unsigned tick=0;tick<135;tick+=15){g->frame_game.counter=tick;CHECK(ssa_native_game_prepare_view(g)==1);
                    unsigned found=0;for(unsigned i=0;i<g->spawn.pool.active_count;++i)if(g->sources[i].entity==&enemy->entity){CHECK(g->sources[i].fade==255-ssa_balance_opacity(tick,g->custom.first_slot+17));found=1;}
                    CHECK(found && ssa_native_game_draw(g)==1);}
            }
            ssa_native_game_free(g);
        }
        ssa_coop_preview_free(p);free(bytes);
    }
    free(p);free(g);
}
