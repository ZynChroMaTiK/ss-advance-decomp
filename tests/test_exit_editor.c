#include "ssa/campaign_preview.h"
#include "ssa/pc_renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"exit editor line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void place(SsaNativeGame *g,int x){SsaPlayerSpawn *p=&g->players[0];int floor=x==384?16:0;CHECK(ssa_world_remove(&g->world,&p->entity));
    p->entity.body.x=p->motion.x=x*65536;p->entity.body.y=p->motion.y=128*65536;p->entity.body.z=p->motion.z=floor*65536;
    p->entity.body.floor=(int16_t)floor;p->entity.body.ceiling=x==384?160:192;
    p->motion.velocity_z=p->motion.movement.velocity_x=p->motion.movement.velocity_y=0;CHECK(ssa_world_insert(&g->world,&p->entity));}
int main(int argc,char **argv){size_t rn,n;uint8_t *rom,*zip;SsaCampaignPreview c={0};SsaNativeGame *g=calloc(1,sizeof(*g)),*next=calloc(1,sizeof(*next));SsaPcRenderer renderer={0};unsigned ankh;
    CHECK(argc==4 && g && next);ankh=!strcmp(argv[3],"ankh");rom=readfile(argv[1],&rn);zip=readfile(argv[2],&n);
    CHECK(ssa_campaign_preview_load(&c,zip,n)==1 && c.count==2 && c.exits[0]==1 && c.exits[1]==2);free(zip);
    CHECK(!strcmp(c.map_ids[0],"campaign:map/first") && !strcmp(c.map_ids[1],"campaign:map/second"));
    CHECK(ssa_campaign_preview_begin(&c,g,rom,rn)==1 && g->custom.exit_ankh==ankh);
    CHECK(!ssa_campaign_preview_at_exit(&c,g));place(g,384);CHECK(!ssa_campaign_preview_at_exit(&c,g));
    CHECK(ssa_native_game_tick(g)==1);CHECK(ssa_campaign_preview_at_exit(&c,g)==!ankh);
    place(g,640);CHECK(ssa_native_game_tick(g)==1);
    if(ankh){
        /* Recovered pickup contacts require movement, not a stationary teleport. */
        place(g,576);ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
        CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',1,0)==1);
        for(unsigned i=0;i<120 && !g->custom.ankh_collected;++i)CHECK(ssa_native_game_tick(g)==1);
        CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',0,0)==1);
        CHECK(g->custom.ankh_collected && ssa_campaign_preview_at_exit(&c,g));
    }
    else{CHECK(!ssa_campaign_preview_at_exit(&c,g));place(g,384);CHECK(ssa_native_game_tick(g)==1 && ssa_campaign_preview_at_exit(&c,g));}
    g->players[0].inventory.health=0;CHECK(!ssa_campaign_preview_at_exit(&c,g));g->players[0].inventory.health=100;g->score=1234;
    CHECK(ssa_pc_renderer_resize(&renderer,480,320)==1 && ssa_native_game_draw(g)==1 && ssa_pc_renderer_draw(&renderer,g)==1);
    CHECK(ssa_campaign_preview_advance(&c,g,next)==1 && c.index==1 && next->score==1234 && !ssa_campaign_preview_at_exit(&c,next));
    CHECK(ssa_native_game_tick(next)==1 && !ssa_campaign_preview_at_exit(&c,next));place(next,640);CHECK(ssa_native_game_tick(next)==1 && ssa_campaign_preview_at_exit(&c,next));
    CHECK(ssa_campaign_preview_advance(&c,next,NULL)==2 && c.complete && ssa_campaign_preview_advance(&c,next,NULL)==0);
    ssa_pc_renderer_free(&renderer);ssa_campaign_preview_free(&c);ssa_native_game_free(g);ssa_native_game_free(next);free(g);free(next);free(rom);
    printf("PASS: edited %s exit, old-sector/entry/death guards, native next-map handoff, score carry, final completion and Original/Software draw\n",ankh?"original Ankh pickup":"sector");return 0;
}
