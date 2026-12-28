#define SSA_PROJECTILE_TEST_MAIN projectile_legacy_main
#include "test_projectile_runtime.c"
#include "ssa/native_game.h"

static void contact_bounds(Fixture *f,ProjectileCase *t,unsigned slot) {
    SsaEntity *shot=t->runtime.projectiles[slot].entity,target={0};
    int32_t x=shot->body.x,y=shot->body.y,z=shot->body.z;
    target.type=0xcd;target.radius=8*65536;target.body.height=32*65536;
    target.body.x=x;target.body.y=y;target.body.z=z;
    CHECK(ssa_world_insert(&f->world,&target)==1);
    CHECK(ssa_world_try_move_projectile(&f->world,shot,x,y)==0 && f->world.blocking_entity==&target);
    target.body.z=z+shot->body.height;
    CHECK(ssa_world_try_move_projectile(&f->world,shot,x,y)==1);
    /* Ordinary recovered contact remains unchanged outside the new query. */
    CHECK(ssa_entity_contact(shot,&target,x,y)==0);
    --target.body.z;
    CHECK(ssa_world_try_move_projectile(&f->world,shot,x,y)==0);
    target.body.z=z-target.body.height;
    CHECK(ssa_world_try_move_projectile(&f->world,shot,x,y)==1);
    ++target.body.z;
    CHECK(ssa_world_try_move_projectile(&f->world,shot,x,y)==0);
    CHECK(ssa_world_remove(&f->world,&target)==1);
    target.body.z=z;target.body.x=x+shot->radius+target.radius;
    CHECK(ssa_world_insert(&f->world,&target)==1);
    CHECK(ssa_world_try_move_projectile(&f->world,shot,x,y)==1);
    CHECK(ssa_world_remove(&f->world,&target)==1);--target.body.x;
    CHECK(ssa_world_insert(&f->world,&target)==1);
    CHECK(ssa_world_try_move_projectile(&f->world,shot,x,y)==0);
    CHECK(ssa_world_remove(&f->world,&target)==1);
    CHECK(shot->body.x==x && shot->body.y==y && shot->body.z==z);
}

int main(int argc,char **argv) {
    static const unsigned weapons[3]={6,10,7};
    static const int bounds[3][3]={{34,32,-18},{16,32,-2},{30,56,-26}};
    uint8_t *rom=malloc(0x800000);FILE *file;
    SsaMathTables math;SsaSpawnDefinitions defs;SsaInventoryRules inventory;
    SsaWeaponRules rules;SsaWeaponAnimations animations;SsaActorAssets *assets=calloc(1,sizeof *assets);
    CHECK(argc==2 && rom && assets);file=fopen(argv[1],"rb");CHECK(file);
    CHECK(fread(rom,1,0x800000,file)==0x800000 && !fclose(file));
    CHECK(ssa_math_tables_load(&math,rom,0x800000)==1);
    CHECK(ssa_spawn_definitions_load(&defs,rom,0x800000)==1);
    CHECK(ssa_inventory_rules_load(&inventory,rom,0x800000)==0);
    CHECK(ssa_weapon_rules_load(&rules,rom,0x800000)==1);
    CHECK(ssa_weapon_animations_load(&animations,rom,0x800000)==1);
    CHECK(ssa_actor_assets_load(assets,rom,0x800000)==1);
    for(unsigned w=0;w<3;++w){
        Fixture *f=calloc(1,sizeof *f);ProjectileCase *t=calloc(1,sizeof *t);unsigned slot;int32_t anchor;
        CHECK(f && t);setup(f,rom,0x800000,0,&math,&defs,100);
        projectile_init(t,f,&inventory,&rules,&animations,&math);
        unsigned count=assets->resources[0x5f].count;assets->resources[0x5f].count=0;
        CHECK(ssa_projectile_runtime_bind_sprites(&t->runtime,assets)==-1);
        CHECK(!t->runtime.weapon_bounds[0].height);assets->resources[0x5f].count=(uint16_t)count;
        CHECK(ssa_projectile_runtime_bind_sprites(&t->runtime,assets)==0);
        CHECK(ssa_projectile_runtime_bind_sprites(&t->runtime,assets)==-1);
        for(unsigned i=0;i<3;++i){
            CHECK(t->runtime.weapon_bounds[i].radius==bounds[i][0]*65536);
            CHECK(t->runtime.weapon_bounds[i].height==bounds[i][1]*65536);
            CHECK(t->runtime.weapon_bounds[i].bottom==bounds[i][2]*65536);
        }
        t->runtime.ballistic_player_rockets=t->runtime.ballistic_player_cannon=t->runtime.ballistic_player_prion=1;
        slot=projectile_fire(t,weapons[w]);SsaEntity *e=t->runtime.projectiles[slot].entity;
        CHECK(e->radius==bounds[w][0]*65536 && e->body.height==bounds[w][1]*65536);
        CHECK(ssa_projectile_runtime_render_z(&t->runtime,slot,&anchor)==1);
        CHECK(anchor-e->body.z==-bounds[w][2]*65536);
        /* The rendered launch anchor still comes from the common view muzzle. */
        CHECK(anchor==f->player.camera.eye_z-32*65536);
        contact_bounds(f,t,slot);
        if(w==1){
            /* Isolate the natural fuse from travel/contact, without holding or
             * changing its age. Range extension must not make it immortal. */
            t->runtime.unlimited_player_range=1;
            e->body.velocity_x=e->body.velocity_y=e->body.velocity_z=0;
            for(unsigned tick=1;tick<=480;++tick){CHECK(projectile_tick(t,slot,1)==0);
                CHECK(t->runtime.active[slot] && t->runtime.projectiles[slot].timer==tick);}
            CHECK(projectile_tick(t,slot,1)==1 && !t->runtime.active[slot]);
        }else CHECK(ssa_projectile_runtime_release(&t->runtime,slot)==0);
        /* The right offset follows view yaw, never a fixed world axis. Use
         * cardinal and diagonal headings through the normal weapon path. */
        for(unsigned direction=0;direction<8;++direction){
            int32_t sn,cs;int64_t dx,dy,forward,right;
            uint16_t heading=(uint16_t)(direction*8192);
            f->players[0].motion.movement.heading=heading;
            f->players[0].motion.facing=(uint8_t)(heading>>8);
            slot=projectile_fire(t,weapons[w]);e=t->runtime.projectiles[slot].entity;
            ssa_sincos(&math,heading,&sn,&cs);
            dx=(int64_t)e->body.x-f->players[0].entity.body.x;
            dy=(int64_t)e->body.y-f->players[0].entity.body.y;
            forward=(dx*sn+dy*cs)/65536;right=(dx*cs-dy*sn)/65536;
            CHECK(forward>=0 && forward<=80*65536+32);
            CHECK(right>=0 && right<=8*65536+32);
            CHECK(llabs(right*10-forward)<64);
            CHECK(ssa_projectile_runtime_render_z(&t->runtime,slot,&anchor)==1);
            CHECK(anchor==f->player.camera.eye_z-32*65536);
            CHECK(ssa_projectile_runtime_release(&t->runtime,slot)==0);
        }
        projectile_cleanup(t);cleanup(f);free(t);free(f);
    }
    /* Real launcher initialization and view preparation bind the same immutable
     * geometry regardless of renderer; cosmetic pixel edits cannot resize it. */
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g && ssa_native_game_init(g,rom,0x800000,0)==1);
    for(unsigned i=0;i<3;++i){CHECK(g->projectiles.weapon_bounds[i].radius==bounds[i][0]*65536);
        CHECK(g->projectiles.weapon_bounds[i].height==bounds[i][1]*65536);}
    CHECK(ssa_native_game_prepare_view(g)==1);
    ssa_native_game_free(g);free(g);ssa_actor_assets_free(assets);free(assets);free(rom);
    printf("PASS projectile sprite bounds: %u assertions, three weapon envelopes, muzzle anchors and actor edge contacts\n",checks);
    return 0;
}

