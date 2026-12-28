#include "ssa/coop_session.h"
#include "ssa/runtime_mod.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"catalog line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");CHECK(f && !fseek(f,0,SEEK_END));long n=ftell(f);CHECK(n>0 && !fseek(f,0,SEEK_SET));
    uint8_t *p=malloc((size_t)n);CHECK(p && fread(p,1,(size_t)n,f)==(size_t)n && !fclose(f));*size=(size_t)n;return p;}
static int cancel(void *context){unsigned *calls=context;return ++*calls<2;}
static void subset(const void *bytes,size_t size){
    SsaCoopPreview *old=calloc(1,sizeof *old),*next=calloc(1,sizeof *next);CHECK(old && next && ssa_coop_preview_load(old,bytes,size)==1);
    uint8_t id[32],second[32],*launch=NULL,*full=NULL;size_t length=777,full_size=0;
    CHECK(ssa_coop_preview_roster(old,0,id,&launch,&length)==-1 && !launch && length==777);
    CHECK(ssa_coop_preview_roster(old,2,id,&launch,&length)==-1 && !launch && length==777);
    CHECK(ssa_coop_preview_roster(old,1u<<old->player_count|1,id,&launch,&length)==-1 && !launch && length==777);
    CHECK(ssa_coop_preview_roster(old,1,id,&launch,&length)==1);
    CHECK(ssa_coop_preview_load(next,launch,length)==1 && next->player_count==1 && !memcmp(id,next->identity,32));
    CHECK(next->campaign.size==old->campaign.size && !memcmp(next->campaign.storage,old->campaign.storage,old->campaign.size));
    for(unsigned map=0;map<old->campaign.count;++map)CHECK(!memcmp(&next->starts[map][0],&old->starts[map][0],sizeof(SsaSpawnMarker)));
    free(launch);launch=NULL;ssa_coop_preview_free(next);
    if(old->player_count==1){ssa_coop_preview_free(old);free(old);free(next);return;}
    CHECK(ssa_coop_preview_roster(old,(1u<<old->player_count)-1,id,&launch,&length)==1);
    CHECK(ssa_coop_preview_launch(old,old->start_map,second,&full,&full_size)==1 && full_size==length && !memcmp(full,launch,length));
    free(full);free(launch);launch=NULL;
    unsigned last=old->player_count-1,roster=1|(1u<<last);
    CHECK(ssa_coop_preview_roster(old,roster,id,NULL,NULL)==1);
    CHECK(ssa_coop_preview_roster(old,roster,second,&launch,&length)==1 && !memcmp(id,second,32));
    CHECK(ssa_coop_preview_load(next,launch,length)==1 && next->player_count==2 && next->start_map==old->start_map && next->rules==old->rules);
    CHECK(!memcmp(id,next->identity,32) && next->campaign.size==old->campaign.size && !memcmp(next->campaign.storage,old->campaign.storage,old->campaign.size));
    CHECK(next->sound_replacements.size==old->sound_replacements.size && next->music_replacements.size==old->music_replacements.size);
    for(unsigned map=0;map<old->campaign.count;++map){
        CHECK(!memcmp(&next->starts[map][0],&old->starts[map][0],sizeof(SsaSpawnMarker)));
        CHECK(!memcmp(&next->starts[map][1],&old->starts[map][last],sizeof(SsaSpawnMarker)));
    }
    ssa_coop_preview_free(old);ssa_coop_preview_free(next);free(old);free(next);free(launch);
}
int main(int argc,char **argv){
    CHECK(argc==3 || argc==4);size_t size,rom_size;uint8_t *bytes=read_file(argv[2],&size),*rom=read_file(argv[1],&rom_size);
    SsaCoopPreview *old=calloc(1,sizeof *old),*next=calloc(1,sizeof *next);CHECK(old && next);
    CHECK(ssa_coop_preview_load(old,bytes,size)==1 && old->campaign.count>1 && old->player_count==2 && !old->start_map);
    subset(bytes,size);
    for(unsigned map=0;map<old->campaign.count;++map){uint8_t identity[32],second[32],*launch=NULL;size_t length=0;
        CHECK(ssa_coop_preview_launch(old,map,identity,NULL,NULL)==1);
        CHECK(ssa_coop_preview_launch(old,map,second,&launch,&length)==1 && !memcmp(identity,second,32));
        CHECK(ssa_coop_preview_load(next,launch,length)==1 && !memcmp(next->identity,identity,32) && next->start_map==map);
        CHECK(!memcmp(old->starts,next->starts,sizeof old->starts) && old->campaign.size==next->campaign.size &&
            !memcmp(old->campaign.storage,next->campaign.storage,old->campaign.size));
        CHECK(old->sound_replacements.size==next->sound_replacements.size && old->music_replacements.size==next->music_replacements.size);
        for(unsigned observer=0;observer<2;++observer){SsaCoopSession *session=NULL;SsaCoopSessionInfo info;
            CHECK(ssa_coop_session_open(&session,launch,length,map,observer,rom,rom_size,NULL)==1);
            CHECK(ssa_coop_session_info(session,&info)==1 && info.map==map && info.observer==observer && !info.tick);
            ssa_coop_session_close(&session);CHECK(!session);}
        ssa_coop_preview_free(next);free(launch);
    }
    uint8_t *generated=NULL;size_t generated_size=123;
    CHECK(ssa_coop_preview_prepare(&old->campaign,&old->sound_replacements,&old->music_replacements,2,1,&generated,&generated_size,NULL)==1);
    CHECK(ssa_coop_preview_load(next,generated,generated_size)==1 && next->start_map==1 && next->player_count==2);
    CHECK(old->campaign.size==next->campaign.size && !memcmp(old->campaign.storage,next->campaign.storage,old->campaign.size));
    for(unsigned map=0;map<next->campaign.count;++map){CHECK(next->starts[map][0].x==old->starts[map][0].x && next->starts[map][0].y==old->starts[map][0].y);
        CHECK(abs(next->starts[map][0].x-next->starts[map][1].x)>=96 || abs(next->starts[map][0].y-next->starts[map][1].y)>=96);}
    uint8_t *duplicate=NULL;size_t duplicate_size=0;
    CHECK(ssa_coop_preview_prepare(&old->campaign,&old->sound_replacements,&old->music_replacements,2,1,&duplicate,&duplicate_size,NULL)==1);
    CHECK(duplicate_size==generated_size && !memcmp(duplicate,generated,generated_size));free(duplicate);duplicate=NULL;duplicate_size=123;
    unsigned calls=0;SsaLoadControl stop={cancel,&calls};
    CHECK(ssa_coop_preview_prepare(&old->campaign,NULL,NULL,2,1,&duplicate,&duplicate_size,&stop)==-1 && !duplicate && duplicate_size==123);
    CHECK(ssa_coop_preview_prepare(&old->campaign,NULL,NULL,17,0,&duplicate,&duplicate_size,NULL)==-1 && !duplicate && duplicate_size==123);
    CHECK(ssa_coop_preview_prepare(&old->campaign,NULL,NULL,2,old->campaign.count,&duplicate,&duplicate_size,NULL)==-1 && !duplicate);
    if(argc==4){size_t package_size;uint8_t *package=read_file(argv[3],&package_size);SsaRuntimeMod *mod=calloc(1,sizeof *mod);CHECK(mod);
        CHECK(ssa_runtime_mod_load(mod,package,package_size,rom,rom_size)==1 && mod->kind==SSA_MOD_CAMPAIGN);
        for(unsigned players=1;players<=16;players*=2){uint8_t *launch=NULL;size_t length=0;
            int result=ssa_coop_preview_prepare(&mod->campaign,&mod->sound_replacements,&mod->music_replacements,players,0,&launch,&length,NULL);
            printf("Loaded campaign roster %u: %d\n",players,result);CHECK(result==1);
            subset(launch,length);
            for(unsigned map=0;map<mod->campaign.count;++map){SsaCoopSession *session=NULL;
                CHECK(ssa_coop_session_open(&session,launch,length,map,0,rom,rom_size,NULL)==1);
                SsaCoopMoveCommand commands[16]={0};for(unsigned i=0;i<players;++i)commands[i].controls_enabled=1;
                for(unsigned tick=0;tick<120;++tick)CHECK(ssa_coop_session_step(session,1,tick,commands,players)==1);
                CHECK(ssa_coop_session_close(&session)==1 && !session);}
            free(launch);
        }
        ssa_runtime_mod_free(mod);free(mod);free(package);
    }
    ssa_coop_preview_free(old);ssa_coop_preview_free(next);free(old);free(next);free(generated);free(bytes);free(rom);
    printf("PASS co-op catalogue package: %u checks, all starting maps/observers, immutable campaign, deterministic spawn and launch bytes\n",checks);return 0;
}
