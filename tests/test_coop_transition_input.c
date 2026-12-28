/* Controlled exit triggers, ordinary fire input. No input-only play claim. */
#include "ssa/coop_session.h"
#include "ssa/coop_digest.h"
#include "../src/coop_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAIL line%d players%u level%u slot%u flags%u observer%u\n",__LINE__,players,level,slot,flags,observer);goto done;}}while(0)
static int cancel(void *p){++*(unsigned *)p;return 0;}
int main(void){
    unsigned checks=0,players=0,level=0,slot=0,flags=0,observer=0;int result=1;
    FILE *f=fopen("orig/SSA.gba","rb");uint8_t *rom=malloc(0x800000),*bytes=NULL;size_t size=0;SsaCoopSession *s=NULL;
    const unsigned counts[]={2,4,16},levels[]={0,2,11},exits[]={3,8,11};
    CHECK(f && rom && fread(rom,1,0x800000,f)==0x800000);fclose(f);f=NULL;
    for(unsigned n=0;n<3;++n){players=counts[n];
        CHECK(ssa_coop_preview_original(rom,0x800000,players,&bytes,&size,NULL)==1);
        for(unsigned m=0;m<3;++m)for(unsigned last=0;last<2;++last)for(flags=1;flags<=3;++flags){
            level=levels[m];slot=last?players-1:0;SsaCoopDigest reference;
            for(unsigned view=0;view<2;++view){observer=view?players-1:0;SsaCoopMoveCommand cmd[16]={0};
                CHECK(ssa_coop_session_open(&s,bytes,size,level,observer,rom,0x800000,NULL)==1);
                CHECK(ssa_coop_session_lifecycle_start(s,1,0)==1);
                SsaNativeGame *g=ssa_coop_session_game(s);
                cmd[slot].controls_enabled=1;cmd[slot].fire_held=flags&1;cmd[slot].fire_pressed=(flags>>1)&1;
                CHECK(ssa_coop_session_step(s,2,0,cmd,players)==1);
                /* Explicit controlled native exit script, like the existing
                 * all-map transition fixture; no forced completion state. */
                CHECK(ssa_level_runtime_enqueue(&g->level_runtime,exits[m])==0);
                CHECK(ssa_coop_session_step(s,2,1,cmd,players)==1);
                CHECK(ssa_coop_session_at_exit(s)==1);
                CHECK(ssa_coop_weapons_valid(g,1,g->coop_weapon_attacks)==1);
                CHECK(ssa_coop_weapons_valid(g,1,0)==0);
                SsaWeaponRuntime *w=slot==observer?&g->weapon:&g->remote_weapons[slot];
                unsigned held=w->controller.held,attacks=g->coop_weapon_attacks;
                /* Admission must still reject invalid fire bits and an active
                 * slot that never received attack admission. */
                w->controller.held=2;CHECK(ssa_coop_session_advance(s,2,2,NULL)==-1);w->controller.held=held;
                g->coop_weapon_attacks=0;CHECK(ssa_coop_session_advance(s,2,2,NULL)==-1);g->coop_weapon_attacks=attacks;
                SsaCoopDigest before,after;CHECK(ssa_coop_session_digest(s,2,2,&before)==1);
                unsigned calls=0;SsaLoadControl control={cancel,&calls};
                CHECK(ssa_coop_session_advance(s,2,2,&control)==-1);
                CHECK(calls==1 && ssa_coop_session_digest(s,2,2,&after)==1 && !memcmp(&before,&after,sizeof before));
                CHECK(ssa_coop_session_advance(s,2,2,NULL)==(level==11?2:1));
                SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(s,&info)==1 && info.generation==3);
                g=ssa_coop_session_game(s);
                if(level!=11){
                    CHECK(info.map==level+1 && info.tick==0);
                    for(unsigned i=0;i<players;++i){SsaWeaponRuntime *next=i==observer?&g->weapon:&g->remote_weapons[i];
                        CHECK(!next->controller.held && !next->controller.pressed && !next->fire_pending_weapon);
                    }
                    memset(cmd,0,sizeof cmd);CHECK(ssa_coop_session_step(s,3,0,cmd,players)==1);info.tick=1;
                }else CHECK(info.status==SSA_COOP_SESSION_COMPLETE);
                CHECK(ssa_coop_session_digest(s,3,info.tick,&after)==1);
                if(view)CHECK(!memcmp(&reference,&after,sizeof after));else reference=after;
                CHECK(ssa_coop_session_close(&s)==1);
            }
        }
        free(bytes);bytes=NULL;
    }
    result=0;
done:
    if(ssa_coop_session_close(&s)!=1)result=1;
    if(f)fclose(f);free(bytes);free(rom);printf("{\"result\":\"%s\",\"checks\":%u}\n",result?"fail":"pass",checks);return result;
}
