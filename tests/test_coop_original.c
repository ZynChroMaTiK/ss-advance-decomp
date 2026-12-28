#include "ssa/coop_session.h"
#include "ssa/coop_digest.h"
#include "../src/coop_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks,map,players,tick;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"original line %d map %u players %u tick %u: %s\n",__LINE__,map,players,tick,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");CHECK(f && !fseek(f,0,SEEK_END));long n=ftell(f);CHECK(n>0 && !fseek(f,0,SEEK_SET));
    uint8_t *p=malloc((size_t)n);CHECK(p && fread(p,1,(size_t)n,f)==(size_t)n && !fclose(f));*size=(size_t)n;return p;}
/* Controlled script integration, separately identified from input-only play.
 * Exercise every original script on fresh worlds, including delayed allocation,
 * groups, mover commands, pickup triggers and both bosses. */
static void scripts(const uint8_t *rom,size_t size){
    players=2;uint8_t *bytes=NULL;size_t length=0;unsigned runs=0;
    CHECK(ssa_coop_preview_original(rom,size,players,&bytes,&length,NULL)==1);
    SsaLevelScriptData data;CHECK(ssa_level_script_data_load(&data,rom,size)==1);
    for(map=0;map<12;++map)for(unsigned id=1;id<=data.count[map];++id){
        SsaCoopSession *sessions[2]={0};SsaNativeGame *games[2];
        for(unsigned j=0;j<2;++j){CHECK(ssa_coop_session_open(&sessions[j],bytes,length,map,j,rom,size,NULL)==1);
            games[j]=ssa_coop_session_game(sessions[j]);CHECK(games[j]);
            if(!j && (map==5 || map==11)){
                CHECK(ssa_coop_session_gameplay_music_start(sessions[j],1,0,22050,NULL)==1);
                CHECK(ssa_coop_session_enemy_sounds_set(sessions[j],1,0,1)==1);
                CHECK(ssa_coop_session_mover_sounds_set(sessions[j],1,0,1)==1);
                CHECK(ssa_coop_session_damage_sounds_set(sessions[j],1,0,1)==1);
                CHECK(ssa_coop_session_effect_sounds_set(sessions[j],1,0,1)==1);
            }
            /* Fixture invulnerability permits observing the complete script. */
            games[j]->damage.god_mode=1;
            CHECK(ssa_level_script_queue(&games[j]->level_runtime.script,&games[j]->level_runtime.data,map,id)==1);}
        fprintf(stderr,"SCRIPT map=%u id=%u\n",map,id);
        for(tick=0;tick<900;++tick){SsaCoopDigest reference={0};
            for(unsigned j=0;j<2;++j){SsaNativeGame *g=games[j];SsaCoopMoveCommand commands[16]={0};
                /* Kill activated ordinary enemies through their health input;
                 * native corpse/group release and script wait still execute. */
                if(tick%90==89)for(unsigned slot=0;slot<100;++slot){SsaScriptActor *a=&g->spawn.actors[slot];
                    if(a->owned && a->entity.type>=0xcd && a->entity.type<=0xd6 && a->activation.state && a->activation.health>0)a->activation.health=0;}
                int result=ssa_coop_session_step(sessions[j],1,tick,commands,players);
                if(result!=1)fprintf(stderr,"SCRIPT failed result=%d line=%u valid=%d actors=%d projectiles=%d\n",result,g->error_line,ssa_coop_original_valid(g),ssa_coop_original_actors_valid(g),ssa_coop_projectiles_valid(g,1));
                CHECK(result==1);SsaCoopDigest digest;CHECK(ssa_coop_session_digest(sessions[j],1,tick+1,&digest)==1);
                if(!j && (map==5 || map==11)){SsaCoopSoundInfo sounds;int16_t pcm[128];
                    CHECK(ssa_coop_session_music_render(sessions[j],1,tick+1,pcm,64)==1);
                    CHECK(ssa_coop_session_sounds_info(sessions[j],&sounds)==1);
                    if(sounds.enemy_sounds_error || sounds.mover_sounds_error || sounds.damage_sounds_error || sounds.effect_sounds_error)
                        fprintf(stderr,"AUDIO enemy=%u mover=%u damage=%u effect=%u\n",sounds.enemy_sounds_error,sounds.mover_sounds_error,sounds.damage_sounds_error,sounds.effect_sounds_error);
                    CHECK(!sounds.enemy_sounds_error && !sounds.mover_sounds_error && !sounds.damage_sounds_error && !sounds.effect_sounds_error);
                }
                if(j)CHECK(!memcmp(&reference,&digest,sizeof digest));else reference=digest;
            }
            if(games[0]->coop_original_exit || !games[0]->level_runtime.script.count)break;
        }
        for(unsigned j=0;j<2;++j)CHECK(ssa_coop_session_close(&sessions[j])==1);
        ++runs;
    }
    free(bytes);fprintf(stderr,"SCRIPTS exercised=%u\n",runs);
}
#include "coop_original_cases.inc"
int main(int argc,char **argv){
    CHECK(argc==2);size_t size;uint8_t *rom=read_file(argv[1],&size);unsigned counts[]={1,2,4,16};
    for(unsigned n=0;n<4;++n){players=counts[n];uint8_t *bytes=NULL;size_t length=0;
        CHECK(ssa_coop_preview_original(rom,size,players,&bytes,&length,NULL)==1);
        SsaCoopPreview *preview=calloc(1,sizeof *preview);CHECK(preview && ssa_coop_preview_load(preview,bytes,length)==1);
        CHECK(preview->original && preview->campaign.count==12 && preview->player_count==players);
        for(map=0;map<12;++map){SsaCoopSession *sessions[2]={0};unsigned observers=players==1?1:2;
            fprintf(stderr,"START map=%u players=%u\n",map,players);
            for(unsigned j=0;j<observers;++j){
                CHECK(ssa_coop_session_open(&sessions[j],bytes,length,map,j?players-1:0,rom,size,NULL)==1);
                SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(sessions[j],&info)==1);
                CHECK(ssa_coop_session_lifecycle_start(sessions[j],info.generation,0)==1);
            }
            for(tick=0;tick<180;++tick){SsaCoopDigest reference={0};
                for(unsigned j=0;j<observers;++j){SsaCoopSessionInfo info;SsaCoopDigest digest;SsaCoopMoveCommand cmd[16]={0};
                    CHECK(ssa_coop_session_info(sessions[j],&info)==1);
                    int result=ssa_coop_session_step(sessions[j],info.generation,tick,cmd,players);
                    if(result!=1){const SsaNativeGame *g=ssa_coop_session_game(sessions[j]);
                        fprintf(stderr,"step=%d game_error=%u valid=%d pickups=%d projectiles=%d\n",result,g?g->error_line:0,g?ssa_coop_original_valid(g):0,g?ssa_coop_pickups_valid(g,1):0,g?ssa_coop_projectiles_valid(g,1):0);}
                    CHECK(result==1);CHECK(ssa_coop_session_digest(sessions[j],info.generation,tick+1,&digest)==1);
                    if(j)CHECK(!memcmp(&reference,&digest,sizeof digest));else reference=digest;
                }
            }
            for(unsigned j=0;j<observers;++j)ssa_coop_session_close(&sessions[j]);
        }
        ssa_coop_preview_free(preview);free(preview);free(bytes);
    }
    package_cases(rom,size);queue_cases(rom,size);transitions(rom,size);weapon_cases(rom,size);respawn_cases(rom,size);scripts(rom,size);
    free(rom);printf("{\"result\":\"pass\",\"checks\":%u}\n",checks);return 0;
}
