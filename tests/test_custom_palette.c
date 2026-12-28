#include "ssa/runtime_mod.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"custom palette line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);CHECK(p);
    CHECK(fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
static void palette_sequences(const uint8_t *rom,size_t size){unsigned family,e,t,start;
    const uint32_t effects[]={9,0x80000009u,0x40000009u,0x2000001fu};
    for(family=0;family<2;++family)for(e=0;e<4;++e)for(start=0;start<4;++start){
        SsaPaletteEffect original,visible;SsaCustomPaletteEffect custom;uint32_t r=effects[e],expected=r;
        CHECK(ssa_palette_effect_init(&original,rom,size,family?6:0)==1);
        CHECK(ssa_palette_effect_custom_init(&custom,&visible,rom,size,original.colors)==1);
        original.counter=visible.counter=(uint8_t)start;
        for(t=0;t<200;++t){unsigned flags=t>=100 && t<112?8:0;
            if(t==90)r=expected=1; /* End the original sustained special effect. */
            CHECK(ssa_palette_effect_step(&original,&expected,(uint16_t)flags)==1);
            CHECK(ssa_palette_effect_custom_step(&custom,&visible,&r,(uint16_t)flags)==1);
            CHECK(r==expected && visible.counter==original.counter);
            CHECK(!memcmp(visible.colors,original.colors,sizeof original.colors));
        }
    }
    {SsaCustomPaletteEffect c,before;SsaPaletteEffect p,saved;uint16_t base[256];uint32_t r;unsigned i;
     CHECK(ssa_palette_effect_init(&p,rom,size,0)==1);memcpy(base,p.colors,sizeof base);
     for(i=0;i<256;++i)base[i]=(uint16_t)(((i*17u)&31)|(((i*11u)&31)<<5)|(((i*3u)&31)<<10));
     CHECK(ssa_palette_effect_custom_init(&c,&p,rom,size,base)==1);
     for(e=0;e<4;++e){uint16_t first[256];r=effects[e];p.counter=0;
        CHECK(ssa_palette_effect_custom_step(&c,&p,&r,0)==1);memcpy(first,p.colors,sizeof first);
        CHECK(memcmp(first,base,sizeof base));
        r=effects[e];p.counter=0;CHECK(ssa_palette_effect_custom_step(&c,&p,&r,0)==1);
        CHECK(!memcmp(first,p.colors,sizeof first)); /* No cumulative tint drift. */
        r=1;CHECK(ssa_palette_effect_custom_step(&c,&p,&r,0)==1);CHECK(!memcmp(p.colors,base,sizeof base));}
     before=c;saved=p;r=0x20000020u;
     CHECK(ssa_palette_effect_custom_step(&c,&p,&r,0)==-1);
     CHECK(!memcmp(&c,&before,sizeof c) && !memcmp(&p,&saved,sizeof p) && r==0x20000020u);
    }
}
static void native_effects(const uint8_t *rom,size_t size,const SsaCampaignPreview *campaign,unsigned map){
    SsaNativeGame *g=calloc(1,sizeof *g);SsaPaletteEffect expected;unsigned t;uint32_t r;SsaEntity source={0};
    CHECK(g && ssa_native_game_init_room(g,rom,size,campaign->maps[map],campaign->map_sizes[map])==1);
    CHECK(g->palette_effect.level==(map<3?0u:6u));
    ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
    CHECK(ssa_native_game_tick(g)==1);
    source.type=0xcd;
    CHECK(ssa_combat_runtime_damage(&g->combat,&g->players[0].entity,&source,NULL,20,&g->combat_ops)==0);
    CHECK(g->damage.hurt_flash==9);
    g->damage.god_mode=1; /* Isolate effect decay from later enemy attacks. */
    expected=g->preview_effect.original;expected.counter=g->palette_effect.counter;r=9;
    CHECK(ssa_palette_effect_step(&expected,&r,g->players[0].motion.movement.flags)==1);
    CHECK(ssa_native_game_tick(g)==1);
    CHECK(g->damage.hurt_flash==r && !memcmp(g->palette_effect.colors,expected.colors,sizeof expected.colors));
    for(t=0;t<40;++t){g->players[0].inventory.health=200;CHECK(ssa_native_game_tick(g)==1);}
    CHECK(!g->damage.hurt_flash);CHECK(!memcmp(g->palette_effect.colors+1,g->preview_palette+1,255*sizeof(uint16_t)));
    /* Fire UMT through the actual selection/input/controller path. */
    g->players[0].inventory.weapons|=1u<<7;g->players[0].inventory.ammo[7]=3;
    CHECK(ssa_native_game_select_weapon(g,8)==1);
    for(t=0;t<180;++t){g->players[0].inventory.health=200;CHECK(ssa_native_game_tick(g)==1);}
    CHECK(ssa_pc_input_runtime_button(&g->input_runtime,SSA_PC_MOUSE_LEFT,1)==1);
    CHECK(ssa_pc_input_runtime_button(&g->input_runtime,SSA_PC_MOUSE_LEFT,0)==1);
    for(t=0;t<180 && !(g->damage.hurt_flash&0x80000000u);++t){g->players[0].inventory.health=200;CHECK(ssa_native_game_tick(g)==1);}
    CHECK(t<180 && g->players[0].inventory.ammo[7]==2);
    CHECK(memcmp(g->palette_effect.colors+1,g->preview_palette+1,255*sizeof(uint16_t)));
    for(t=0;t<48;++t){g->players[0].inventory.health=200;CHECK(ssa_native_game_tick(g)==1);}
    CHECK(!g->damage.hurt_flash);CHECK(!memcmp(g->palette_effect.colors+1,g->preview_palette+1,255*sizeof(uint16_t)));
    {uint8_t counter=g->palette_effect.counter;
     CHECK(ssa_native_game_automap(g,1)==1 && g->palette_effect.counter==counter);
     CHECK(memcmp(g->palette_effect.colors+1,g->preview_palette+1,255*sizeof(uint16_t)));
     CHECK(ssa_native_game_automap(g,0)==1 && g->palette_effect.counter==counter);
     CHECK(!memcmp(g->palette_effect.colors,g->preview_palette,sizeof g->preview_palette));}
    ssa_native_game_free(g);free(g);
}
int main(int argc,char **argv){SsaRuntimeMod *m=calloc(1,sizeof *m);uint8_t *rom,*zip;size_t rn,zn;unsigned i;
    CHECK(argc==3 && m);rom=read_file(argv[1],&rn);zip=read_file(argv[2],&zn);palette_sequences(rom,rn);
    CHECK(ssa_runtime_mod_load(m,zip,zn,rom,rn)==1 && m->campaign.count==6);
    for(i=0;i<6;++i)native_effects(rom,rn,&m->campaign,i);
    printf("PASS custom palettes: %u checks; exact Egypt/Rome effects/timing, authored colors, real hurt/UMT, automap restore, six maps\n",checks);
    ssa_runtime_mod_free(m);free(m);free(zip);free(rom);return 0;
}
