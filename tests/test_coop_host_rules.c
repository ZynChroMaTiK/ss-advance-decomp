#include "ssa/coop_session.h"
#include "ssa/coop_commands.h"
#include "ssa/coop_digest.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"host rules line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");CHECK(f && !fseek(f,0,SEEK_END));long n=ftell(f);CHECK(n>0 && !fseek(f,0,SEEK_SET));
    uint8_t *p=malloc((size_t)n);CHECK(p && fread(p,1,(size_t)n,f)==(size_t)n && !fclose(f));*size=(size_t)n;return p;}
static void transfer(SsaCoopCommands *from,SsaCoopCommands *to,unsigned source,unsigned target){
    uint8_t bytes[SSA_COOP_COMMAND_MESSAGE];size_t n=0;CHECK(ssa_coop_commands_outgoing(from,target,bytes,sizeof bytes,&n)==1);
    CHECK(ssa_coop_commands_row_size(bytes,n)==12 && ssa_coop_commands_sent(from,target)==1 && ssa_coop_commands_receive(to,source,bytes,n)==1);
}
static void codec(void){
    SsaCoopCommands *h=ssa_coop_commands_open(2,0,1,0),*g=ssa_coop_commands_open(2,1,1,0);CHECK(h && g);
    SsaCoopMoveCommand input[2]={{0}},out[2];input[0].controls_enabled=input[1].controls_enabled=1;
    input[0].free_aim=input[1].free_aim=1;input[0].pitch_delta=-32768;input[1].pitch_delta=32767;
    input[1].reload_pressed=input[1].variant=1;input[1].weapon=2;
    CHECK(ssa_coop_commands_submit(h,&input[0])==1 && ssa_coop_commands_submit(g,&input[1])==1);
    transfer(g,h,1,0);transfer(h,g,0,1);
    CHECK(ssa_coop_commands_take(h,out,2)==1 && !memcmp(input,out,sizeof out));
    CHECK(ssa_coop_commands_take(g,out,2)==1 && !memcmp(input,out,sizeof out));
    ssa_coop_commands_close(h);ssa_coop_commands_close(g);
    for(unsigned bad=0;bad<4;++bad){h=ssa_coop_commands_open(2,0,1,0);g=ssa_coop_commands_open(2,1,1,0);CHECK(h && g);
        uint8_t bytes[SSA_COOP_COMMAND_MESSAGE];size_t n=0;CHECK(ssa_coop_commands_submit(g,&input[1])==1 && ssa_coop_commands_outgoing(g,0,bytes,sizeof bytes,&n)==1);
        if(bad==0)bytes[31]=1;else if(bad==1)bytes[30]|=8;else if(bad==2)bytes[30]&=~1u;else --n;
        CHECK(ssa_coop_commands_receive(h,1,bytes,n)==-1);ssa_coop_commands_close(h);ssa_coop_commands_close(g);
    }
    for(unsigned count=4;count<=16;count*=2){
        SsaCoopCommands *peers[16]={0};SsaCoopMoveCommand commands[16]={{0}},received[16];
        for(unsigned slot=0;slot<count;++slot){
            peers[slot]=ssa_coop_commands_open(count,slot,1,0);CHECK(peers[slot]);
            commands[slot].controls_enabled=1;commands[slot].free_aim=slot%2;
            commands[slot].pitch_delta=slot%2?(int32_t)slot*123:0;
            commands[slot].weapon=2;commands[slot].variant=slot%2;
            CHECK(ssa_coop_commands_submit(peers[slot],&commands[slot])==1);
        }
        for(unsigned slot=1;slot<count;++slot){uint8_t bytes[SSA_COOP_COMMAND_MESSAGE];size_t n=0;
            CHECK(ssa_coop_commands_outgoing(peers[slot],0,bytes,sizeof bytes,&n)==1);
            CHECK(ssa_coop_commands_row_size(bytes,n)==(slot%2?12u:8u));
            CHECK(ssa_coop_commands_sent(peers[slot],0)==1 && ssa_coop_commands_receive(peers[0],slot,bytes,n)==1);
        }
        for(unsigned slot=1;slot<count;++slot)transfer(peers[0],peers[slot],0,slot);
        for(unsigned slot=0;slot<count;++slot){CHECK(ssa_coop_commands_take(peers[slot],received,count)==1);
            CHECK(!memcmp(commands,received,count*sizeof *commands));ssa_coop_commands_close(peers[slot]);}
    }
}
static void place(SsaNativeGame *g,unsigned slot,int x,int y){SsaPlayerSpawn *p=&g->players[slot];
    CHECK(ssa_world_remove(&g->world,&p->entity)==1);p->entity.body.x=x*65536;p->entity.body.y=y*65536;
    p->entity.body.velocity_x=p->entity.body.velocity_y=p->entity.body.velocity_z=0;
    CHECK(ssa_world_insert(&g->world,&p->entity)==1);p->entity.body.z=p->entity.body.floor*65536;
    p->motion.x=p->entity.body.x;p->motion.y=p->entity.body.y;p->motion.z=p->entity.body.z;p->motion.velocity_z=0;
}
static SsaAlternateWeapons *alt0(SsaNativeGame *g){return g->local_player?&g->remote_alternates[0]:&g->alternates;}
static void lifecycle(const char *path,const uint8_t *rom,size_t rn){
    size_t n;uint8_t *data=read_file(path,&n);SsaCoopPreview *preview=calloc(1,sizeof *preview);CHECK(preview);
    CHECK(ssa_coop_preview_load(preview,data,n)==1 && preview->campaign.inventory_carry);
    uint8_t *package=NULL,identity[32];size_t size=0;CHECK(ssa_coop_preview_launch_rules(preview,0,15,identity,&package,&size)==1);
    for(unsigned observer=0;observer<2;++observer){SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,package,size,0,observer,rom,rn,NULL)==1);
        CHECK(ssa_coop_session_lifecycle_start(s,1,0)==1);SsaNativeGame *g=ssa_coop_session_game(s);unsigned colt=0;
        g->players[0].inventory.weapons|=2;g->players[0].inventory.ammo[1]=999;
        for(unsigned i=0;i<g->custom.count;++i)if(g->definitions.thing[g->custom.actors[i].type].animation==0x20){
            place(g,0,g->custom.actors[i].x,g->custom.actors[i].y);colt=1;break;}
        CHECK(colt);SsaCoopMoveCommand cmd[2]={{0}};cmd[0].controls_enabled=cmd[1].controls_enabled=1;
        for(unsigned tick=0;tick<100;++tick){cmd[0].keys=tick<2?0x40:0;CHECK(ssa_coop_session_step(s,2,tick,cmd,2)==1);}
        CHECK(alt0(g)->dual_colts && alt0(g)->variant && alt0(g)->requested_variant);
        place(g,0,3500,512);CHECK(ssa_coop_session_step(s,2,100,cmd,2)==1 && ssa_coop_session_at_exit(s));
        CHECK(ssa_coop_session_advance(s,2,101,NULL)==1);g=ssa_coop_session_game(s);
        CHECK(g->coop_rules==15 && alt0(g)->dual_colts && alt0(g)->variant);
        g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
        CHECK(ssa_coop_session_step(s,3,0,cmd,2)==SSA_COOP_TRAVERSE_FATAL);
        CHECK(ssa_coop_session_retry(s,3,1,NULL)==1);g=ssa_coop_session_game(s);
        CHECK(g->coop_rules==15 && alt0(g)->dual_colts && alt0(g)->variant);
        place(g,1,2500,900);g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
        CHECK(ssa_coop_session_step(s,4,0,cmd,2)==1 && !g->players[0].inventory.health && g->players[1].inventory.health>0);
        g->map.data[g->map.sectors+10]=8;
        for(unsigned tick=1;tick<303;++tick)CHECK(ssa_coop_session_step(s,4,tick,cmd,2)==1);
        CHECK(ssa_coop_session_respawn(s,4,303,0)==1 && g->players[0].inventory.health==100 && alt0(g)->dual_colts);
        CHECK(ssa_coop_session_step(s,5,303,cmd,2)==1 && ssa_coop_session_close(&s)==1);
    }
    free(package);ssa_coop_preview_free(preview);free(preview);free(data);
    puts("PASS enhanced second-Colt pickup, inventory carry, wipe/retry and individual respawn with retained host rules");
}
int main(int argc,char **argv){CHECK(argc==3 || argc==4);codec();size_t rn,n;uint8_t *rom=read_file(argv[1],&rn),*bytes=read_file(argv[2],&n);
    SsaCoopPreview *base=calloc(1,sizeof *base),*preview=calloc(1,sizeof *preview);CHECK(base && preview && ssa_coop_preview_load(base,bytes,n)==1 && base->player_count==2);
    for(unsigned rules=0;rules<16;++rules){uint8_t identity[32],*package=NULL;size_t size=0;
        CHECK(ssa_coop_preview_launch_rules(base,0,rules,identity,&package,&size)==1);
        CHECK(ssa_coop_preview_load(preview,package,size)==1 && preview->rules_set && preview->rules==rules && !memcmp(identity,preview->identity,32));
        SsaCoopSession *sessions[2]={0};SsaNativeGame *world[2];
        for(unsigned observer=0;observer<2;++observer){CHECK(ssa_coop_session_open(&sessions[observer],package,size,0,observer,rom,rn,NULL)==1);world[observer]=ssa_coop_session_game(sessions[observer]);
            SsaNativeGame *g=world[observer];CHECK(g->coop_rules==rules);
            for(unsigned player=0;player<2;++player){SsaWeaponRuntime *w=player==observer?&g->weapon:&g->remote_weapons[player];
                SsaWeaponProgress initial={0};initial.current=initial.requested=2;initial.weapons=7;initial.ammo[0]=initial.ammo[1]=999;initial.ammo[2]=200;
                CHECK(ssa_weapon_progress_restore(&g->players[player].inventory,&w->player->weapon,&w->object,&initial)==1);
                g->players[player].motion.movement.weapon_flags=w->player->weapon.flags;
                if(rules&SSA_ARENA_ENHANCED_WEAPONS)(player==observer?&g->alternates:&g->remote_alternates[player])->dual_colts=1;
            }
        }
        for(unsigned tick=0;tick<420;++tick){SsaCoopMoveCommand cmd[2]={{0}};SsaCoopDigest digests[2];
            for(unsigned player=0;player<2;++player){cmd[player].controls_enabled=1;cmd[player].jump_down=tick==0;
                cmd[player].free_aim=1;cmd[player].pitch_delta=tick<20?(player?-32:32):0;
                cmd[player].weapon=tick==0?2:tick==210?3:0;cmd[player].variant=tick==0;
                cmd[player].reload_pressed=tick==150;cmd[player].fire_held=tick>=40;cmd[player].fire_pressed=tick==40;}
            for(unsigned observer=0;observer<2;++observer){int result=ssa_coop_session_step(sessions[observer],1,tick,cmd,2);
                if(result!=1)fprintf(stderr,"rules %u observer %u tick %u result %d native %d\n",rules,observer,tick,result,world[observer]->error_line);
                CHECK(result==1);CHECK(ssa_coop_session_digest(sessions[observer],1,tick+1,&digests[observer])==1);
                if(tick==0){const SsaPlayerRuntime *r=observer?&world[observer]->remote_players[0]:&world[observer]->player;
                    CHECK(!!r->pitch==!!(rules&SSA_ARENA_VERTICAL_AIM));
                    CHECK((world[observer]->players[0].entity.body.z>world[observer]->players[0].entity.body.floor*65536)==!!(rules&SSA_ARENA_JUMP));}
                if(tick==100 || tick==419){CHECK(ssa_native_game_draw(world[observer])==1);SsaCoopDigest after;
                    CHECK(ssa_coop_session_digest(sessions[observer],1,tick+1,&after)==1 && !memcmp(after.value,digests[observer].value,32));}
            }
            CHECK(!memcmp(digests[0].value,digests[1].value,32));
        }
        CHECK(world[0]->weapon_game.shots[1]>0 && world[0]->weapon_game.shots[2]>0);
        for(unsigned observer=0;observer<2;++observer)CHECK(ssa_coop_session_close(&sessions[observer])==1);
        ssa_coop_preview_free(preview);free(package);printf("PASS host rules %u\n",rules);fflush(stdout);
    }
    if(argc==4)lifecycle(argv[3],rom,rn);
    ssa_coop_preview_free(base);free(base);free(preview);free(bytes);free(rom);
    printf("PASS co-op host rules: %u checks, 16 policies, two observers, synchronized pitch/jump, enhanced Colt/shotgun, detached drawing and versioned command validation\n",checks);return 0;
}
