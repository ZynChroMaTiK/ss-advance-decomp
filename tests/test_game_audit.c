/* Held-fire integration trace, using the actual native simulation. */
#include "ssa/native_game.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if(!(x)){fprintf(stderr,"audit line %d: %s\n",__LINE__,#x);exit(1);} } while(0)
int main(int argc,char **argv){
    uint8_t *rom=malloc(0x800000);FILE *f;
    CHECK(argc==2 && rom);f=fopen(argv[1],"rb");CHECK(f);
    CHECK(fread(rom,1,0x800000,f)==0x800000);fclose(f);
    puts("[");
    /* Independent expected intervals from original-ROM traces (seven-refresh
     * controller model). Real ROM frame jitter is retained in the JSON oracle. */
    static const unsigned refreshes[10]={0,35,77,0,0,42,21,133,49,49};
    for(unsigned w=1;w<=10;++w){
        SsaNativeGame *g=calloc(1,sizeof(*g));unsigned last=0;
        CHECK(g && ssa_native_game_init(g,rom,0x800000,0)==1);
        ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
        CHECK(ssa_native_game_tick(g)==1);
        g->players[0].inventory.weapons=0x3ff;g->players[0].inventory.ammo[w-1]=300;
        g->players[0].inventory.health=32767;
        g->gameplay.weapon.current=g->gameplay.weapon.requested=w;
        g->gameplay.weapon.flags=g->players[0].motion.movement.weapon_flags=0;
        g->weapon.object.y=0x5000;
        CHECK(ssa_weapon_animation_idle(&g->weapon.object,&g->gameplay.weapon)==1);
        /* The ROM counts empty Time Strike gestures as shots. Enable that
         * original policy only in this cadence fixture; product target guards
         * remain covered by the special-weapons integration test. */
        if(w==9)g->weapon.time_strike_requires_target=0;
        CHECK(ssa_pc_input_runtime_button(&g->input_runtime,1,1)==1);
        printf("%s{\"weapon\":%u,\"period\":%u,\"animation_entries\":%u,\"shots_at\":[",w==1?"":",",w,g->weapon_rules.period[w-1],g->weapon_animations.lengths[w+9]-1);
        for(unsigned tick=1;tick<=600;++tick){
            CHECK(ssa_native_game_tick(g)==1);
            unsigned shots=g->weapon_game.shots[w-1];
            if(refreshes[w-1]){
                uint64_t expected=tick<2?0:1+(uint64_t)(tick-2)*16777216/((uint64_t)refreshes[w-1]*280896*60);
                CHECK(shots==expected);
            }
            for(unsigned i=0;i<4;++i)CHECK(ssa_native_game_prepare_view(g)==1 && g->weapon_game.shots[w-1]==shots);
            if(shots!=last){printf("%s%u",last?",":"",tick);last=shots;}
        }
        {uint16_t cooldown=g->weapon.controller.cooldown[w-1];uint64_t phase=g->weapon.automatic_phase;
            g->frame_game.flags|=1;
            for(unsigned i=0;i<17;++i)CHECK(ssa_native_game_tick(g)==1);
            CHECK(g->weapon_game.shots[w-1]==last && g->weapon.controller.cooldown[w-1]==cooldown && g->weapon.automatic_phase==phase);
        }
        printf("],\"shots\":%u}",last);
        ssa_native_game_free(g);free(g);
    }
    puts("]");free(rom);return 0;
}
