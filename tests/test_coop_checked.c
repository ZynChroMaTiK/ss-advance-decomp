#include "net_test_relay.h"
#define SSA_COOP_SELECTION_MAIN checked_prior_selection
#include "test_coop_selection.c"
#include "ssa/coop_checked.h"
#include "../src/coop_agreement_internal.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"checked line%d: %s\n",__LINE__,#x);exit(1);}}while(0)

static unsigned teams,steps,checks,diverged,duplicates,guards,held,draws;
static SsaCoopCheckedInfo info(SsaCoopChecked *c){
    SsaCoopCheckedInfo i;CHECK(ssa_coop_checked_info(c,&i)==1);return i;
}
static SsaCoopMoveCommand input(unsigned i,unsigned t){
    SsaCoopMoveCommand cmd={0};
    cmd.controls_enabled=1;cmd.yaw_delta=(int32_t)((i+t)%101)-50;
    cmd.keys=(t+i)%2?0x10:0x100;cmd.jump_down=t%21==0;
    cmd.fire_pressed=t%13==0;cmd.fire_held=t%13<6;cmd.weapon=1+(i+t/8)%10;
    return cmd;
}
static void team(SsaCoopConnectionConfig cfg,unsigned count,unsigned bad,unsigned target,
                 SsaPcRenderer *renderer,SsaVulkanRenderer *vk){
    SsaCoopChecked *peer[16]={0};Relay wire[15];
    unsigned gen=2+cfg.friendly_fire;
    CHECK(ssa_coop_checked_open(&peer[0],&cfg,NULL,0,0,NULL)==1);
    for(unsigned i=count-1;i;--i){
        cfg.observer=i;
        uint16_t port=relay_open(&wire[i-1],ssa_coop_checked_port(peer[0]));
        CHECK(ssa_coop_checked_open(&peer[i],&cfg,"127.0.0.1",port,0,NULL)==1);
        SsaNativeGame *g=ssa_coop_checked_game(peer[i]);
        g->high_score+=i;g->hud_target_player=i;g->sound_serial+=55;g->player.view.third_person=1;
    }
    if(!target)++ssa_coop_checked_game(peer[bad])->score;
    SsaCoopSession *direct=NULL;
    CHECK(ssa_coop_session_open(&direct,cfg.package,cfg.package_size,cfg.map,0,cfg.rom,cfg.rom_size,NULL)==1);
    CHECK(ssa_coop_session_lifecycle_start(direct,1,0)==1 && ssa_coop_session_friendly_fire_set(direct,2,0,cfg.friendly_fire)==1);
    SsaCoopDigest reference[34];
    for(unsigned t=0;t<=target;++t){
        CHECK(ssa_coop_session_digest(direct,gen,t,&reference[t])==1);
        if(t<target){
            SsaCoopMoveCommand rows[16];for(unsigned i=0;i<count;++i)rows[i]=input(i,t);
            CHECK(ssa_coop_session_step(direct,gen,t,rows,count)==1);
        }
    }
    CHECK(ssa_coop_session_close(&direct)==1);
    unsigned checked[16]={0},stopped=0,loss=0;
    uint64_t hold=0,now;
    for(now=0;now<25000;now+=5){
        stopped=0;
        for(unsigned i=1;i<count;++i)relay_pump(&wire[i-1]);
        for(unsigned j=count;j;--j){
            unsigned i=j-1;SsaCoopChecked *c=peer[i];
            int result=ssa_coop_checked_poll(c,now);
            SsaCoopCheckedInfo a=info(c);
            if(result<0)fprintf(stderr,"slot%u t%u now%u state%u failure%u admission%u verify%u\n",
                i,a.current.tick,(unsigned)now,a.state,a.failure,a.admission.failure,a.verification.failure);
            CHECK(result>=0);
            unsigned t=a.current.tick;
            CHECK(t<=target && ssa_coop_checked_game(c)->frame_game.counter==t);
            if(a.state==SSA_CHECKED_DIVERGED){
                CHECK(result==1 && a.current.tick==target && bad<count);
                ++stopped;continue;
            }
            CHECK(!result);
            if(a.state!=SSA_CHECKED_INPUT){
                if(a.state==SSA_CHECKED_VERIFYING && a.verification.state==SSA_COOP_VERIFY_REPORTING &&
                   a.verification.received==(1u<<i)){
                    CHECK(ssa_coop_checked_step(c,gen,t,now)==0);
                    ++guards;
                }
                continue;
            }
            CHECK(a.verification.state==SSA_COOP_VERIFY_MATCHED && a.verification.tick==t &&
                  a.verification.generation==gen && !memcmp(a.local.value,reference[t].value,32));
            if(checked[i]==t){
                uint8_t table[16][32];CHECK(ssa_coop_checked_table(c,table,count)==1);
                for(unsigned k=0;k<count;++k)CHECK(!memcmp(table[k],reference[t].value,32));
                ++checks;++checked[i];
                SsaCoopMoveCommand invalid=input(i,t);invalid.weapon=11;
                CHECK(ssa_coop_checked_submit(c,gen,t,&invalid,now)==-1 && ssa_coop_checked_step(c,gen+1,t,now+30000)==-1);
                guards+=2;
                if(!t){
                    SsaNativeGame *g=ssa_coop_checked_game(c);
                    CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(renderer,g)==1);
                    renderer->hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(renderer,g)==1);
                    renderer->hardware=NULL;draws+=3;
                }
            }
            if(t==target){CHECK(bad>=count);++stopped;continue;}
            SsaCoopMoveCommand cmd=input(i,t);
            CHECK(ssa_coop_checked_submit(c,gen,t,&cmd,now)==(int)!a.submitted);
            CHECK(ssa_coop_checked_submit(c,gen,t,&cmd,now)==0);
            if(!i && !t){if(!hold)hold=now+250;if(now<hold)continue;}
            result=ssa_coop_checked_step(c,gen,t,now);
            CHECK(result==0 || result==1);
            if(result){
                CHECK(info(c).state==SSA_CHECKED_VERIFYING && info(c).current.tick==t+1);
                ++steps;
                if(i==bad && t+1==target)++ssa_coop_checked_game(c)->score;
                if(i && !t && !info(peer[0]).current.tick)++held;
            }
        }
        if(!loss && info(peer[0]).current.tick==1){
            for(unsigned i=1;i<count;++i)wire[i-1].dropped&=~((1u<<4)|(1u<<5));
            loss=1;
        }
        if(stopped==count)break;
    }
    CHECK(now<25000 && (loss || !target));
    uint8_t expected[16][32];
    CHECK(ssa_coop_checked_table(peer[0],expected,count)==1);
    for(unsigned i=0;i<count;++i){
        if(bad<count){
            SsaCoopCheckedInfo a=info(peer[i]);uint8_t table[16][32];
            unsigned mask=bad?1u<<bad:(1u<<count)-2;
            CHECK(a.verification.mismatches==mask && a.verification.first_mismatch==(bad?bad:1));
            CHECK(ssa_coop_checked_table(peer[i],table,count)==1 && !memcmp(expected,table,count*32));
            CHECK(!memcmp(a.verification.expected,expected[0],32) &&
                  !memcmp(a.verification.actual,expected[bad?bad:1],32));
            SsaCoopMoveCommand cmd=input(i,target);
            CHECK(ssa_coop_checked_submit(peer[i],gen,target,&cmd,now)==-1 &&
                  ssa_coop_checked_step(peer[i],gen,target,now)==-1 &&
                  ssa_coop_checked_poll(peer[i],now+40000)==1 && info(peer[i]).state==SSA_CHECKED_DIVERGED &&
                  ssa_coop_checked_game(peer[i])->frame_game.counter==target);
            ++diverged;
        }
        CHECK(ssa_coop_checked_close(&peer[i])==1);
        if(i){CHECK(wire[i-1].duplicates);duplicates+=wire[i-1].duplicates;CLOSE(wire[i-1].socket);}
    }
    ++teams;
}
static void faults(SsaCoopConnectionConfig cfg){
    for(unsigned kind=0;kind<5;++kind){
        SsaCoopChecked *a=NULL,*b=NULL;cfg.observer=0;
        CHECK(ssa_coop_checked_open(&a,&cfg,NULL,0,10,NULL)==1);
        if(kind==0){CHECK(ssa_coop_checked_poll(a,9)==-1 && info(a).failure==SSA_CHECKED_CLOCK);}
        else if(kind==1){CHECK(ssa_coop_checked_poll(a,30010)==-1 && info(a).failure==SSA_CHECKED_TIMEOUT);}
        else{
            cfg.observer=1;
            CHECK(ssa_coop_checked_open(&b,&cfg,"127.0.0.1",ssa_coop_checked_port(a),10,NULL)==1);
            uint64_t now=10;
            for(;now<5000 && (info(a).state!=SSA_CHECKED_INPUT || info(b).state!=SSA_CHECKED_INPUT);now+=5){
                CHECK(!ssa_coop_checked_poll(a,now) && !ssa_coop_checked_poll(b,now));
            }
            CHECK(now<5000);
            if(kind==2){
                CHECK(ssa_coop_checked_close(&b)==1);
                while(now<16000 && !ssa_coop_checked_poll(a,now))now+=10;
                CHECK(info(a).failure==SSA_CHECKED_NETWORK);
            }else if(kind==3){
                CHECK(ssa_coop_checked_poll(a,now+30000)==-1 && info(a).failure==SSA_CHECKED_TIMEOUT);
            }else{
                SsaCoopMoveCommand cmd=input(0,0);
                CHECK(ssa_coop_checked_submit(a,2,0,&cmd,now)==1 && ssa_coop_checked_submit(b,2,0,&cmd,now)==1);
                ++ssa_coop_checked_game(a)->score;
                for(;now<9000;now+=5){
                    CHECK(!ssa_coop_checked_poll(b,now));
                    if(ssa_coop_checked_step(a,2,0,now)<0)break;
                }
                CHECK(info(a).failure==SSA_CHECKED_DRIFT && !info(a).current.tick);
            }
        }
        unsigned reason=info(a).failure;
        CHECK(reason && ssa_coop_checked_poll(a,50000)==-1 && info(a).failure==reason);
        SsaNativeGame *g=ssa_coop_checked_game(a);g->world.query_active=1;
        CHECK(ssa_coop_checked_close(&a)==-1 && info(a).failure==reason);
        g->world.query_active=0;
        CHECK(ssa_coop_checked_close(&a)==1 && ssa_coop_checked_close(&b)==1);++guards;
    }
}
static unsigned frames,samples,scheduled_steps,waits,draw_failures;
static int drawing(void *context,SsaNativeGame *g){
    SsaCoopChecked *c=context;SsaCoopFrame nested;
    CHECK(ssa_coop_checked_frame(c,0,NULL,NULL,&nested)==-1 && !ssa_coop_checked_game(c));
    CHECK(ssa_coop_checked_close(&c)==-1 && ssa_coop_checked_key(c,'W',1,0)==-1);
    ++frames;
    return ssa_native_game_draw(g)==1 && frames%17!=0;
}
static void schedule(SsaCoopConnectionConfig cfg,unsigned count){
    SsaCoopChecked *p[16]={0};unsigned seen[16]={0},commits[16]={0};
    uint64_t last[16]={0};unsigned gen=2+cfg.friendly_fire;
    SsaCoopSession *direct=NULL;
    CHECK(ssa_coop_session_open(&direct,cfg.package,cfg.package_size,cfg.map,0,cfg.rom,cfg.rom_size,NULL)==1);
    CHECK(ssa_coop_session_lifecycle_start(direct,1,0)==1 && ssa_coop_session_friendly_fire_set(direct,2,0,cfg.friendly_fire)==1);
    SsaCoopMoveCommand rows[6][16]={0};
    for(unsigned i=0;i<count;++i){
        cfg.observer=i;
        CHECK(ssa_coop_checked_open(&p[i],&cfg,i?"127.0.0.1":NULL,i?ssa_coop_checked_port(p[0]):0,0,NULL)==1);
        CHECK(ssa_coop_checked_controls(p[i],64)==1 && ssa_coop_checked_controls(p[i],2)==-1);
        CHECK(ssa_coop_checked_key(p[i],'W',1,0)==1 && ssa_coop_checked_key(p[i],'H',1,0)==1);
        CHECK(ssa_coop_checked_key(p[i],'0',1,0)==1 && ssa_coop_checked_relative(p[i],512+(int)i)==1);
        CHECK(ssa_coop_checked_button(p[i],1,1)==1 && ssa_coop_checked_button(p[i],1,0)==1);
        CHECK(ssa_coop_checked_step(p[i],gen,0,0)==-1);
        SsaInventory *inventory=&ssa_coop_checked_game(p[i])->players[i].inventory;
        unsigned selected=(inventory->weapons&128) && inventory->ammo[7]?8:0;
        rows[0][i]=(SsaCoopMoveCommand){0x40,-32768+(int32_t)i*64,0,1,selected,1,1};
        rows[1][i]=(SsaCoopMoveCommand){0x10040,-128,1,1,2,1,1};
        rows[3][i]=(SsaCoopMoveCommand){0,0,0,1,0,0,0};
        rows[5][i]=(SsaCoopMoveCommand){0,64,0,1,0,0,0};
    }
    unsigned done=0;uint64_t held_until=0;
    for(uint64_t now=0;now<5000 && done<count;++now){
        done=0;
        for(unsigned i=0;i<count;++i){
            if(i==count-1 && held_until && now<held_until)continue;
            SsaCoopCheckedInfo before=info(p[i]);
            if(before.current.tick==6){
                CHECK(ssa_coop_checked_poll(p[i],now)==0);
                if(info(p[i]).state==SSA_CHECKED_INPUT)++done;
                continue;
            }
            SsaCoopFrame f;
            CHECK(ssa_coop_checked_frame(p[i],now,i==0?drawing:NULL,p[i],&f)==1);
            if(f.draw_failed)++draw_failures;
            if(f.sampled){
                unsigned t=seen[i]++;
                CHECK(t<6 && before.current.tick==t && !before.submitted);
                CHECK(!memcmp(&rows[t][i],&f.command,sizeof f.command));
                CHECK(!t || now-last[i]>=16);last[i]=now;
                ++samples;
                if(!t){
                    if(!i)held_until=now+90;
                    CHECK(ssa_coop_checked_game(p[i])->player.view.third_person);
                    CHECK(ssa_coop_checked_key(p[i],'E',1,0)==1 && ssa_coop_checked_key(p[i],'E',0,0)==1);
                    CHECK(ssa_coop_checked_key(p[i],' ',1,0)==1 && ssa_coop_checked_key(p[i],' ',0,0)==1);
                    CHECK(ssa_coop_checked_key(p[i],'2',1,0)==1 && ssa_coop_checked_key(p[i],'4',1,1)==1);
                    CHECK(ssa_coop_checked_relative(p[i],-2)==1);
                    CHECK(ssa_coop_checked_button(p[i],1,1)==1 && ssa_coop_checked_button(p[i],1,0)==1);
                }else if(t==1){
                    CHECK(ssa_coop_checked_key(p[i],'9',1,0)==1 && ssa_coop_checked_relative(p[i],123)==1);
                    CHECK(ssa_coop_checked_focus(p[i],0)==1 && ssa_coop_checked_key(p[i],'W',1,0)==1);
                }else if(t==2)CHECK(ssa_coop_checked_focus(p[i],1)==1);
                else if(t==3){
                    CHECK(ssa_coop_checked_button(p[i],1,1)==1 && ssa_coop_checked_overlay(p[i],1)==1);
                }else if(t==4){
                    CHECK(ssa_coop_checked_overlay(p[i],0)==1 && ssa_coop_checked_relative(p[i],1)==1);
                }
            }
            if(f.advanced){CHECK(f.advanced==1 && f.tick==++commits[i]);++scheduled_steps;}
            else if(before.submitted)++waits;
        }
    }
    CHECK(done==count);
    for(unsigned t=0;t<6;++t)CHECK(ssa_coop_session_step(direct,gen,t,rows[t],count)==1);
    SsaCoopDigest expected;CHECK(ssa_coop_session_digest(direct,gen,6,&expected)==1);
    for(unsigned i=0;i<count;++i){
        CHECK(seen[i]==6 && commits[i]==6 && !memcmp(info(p[i]).local.value,expected.value,32));
        CHECK(ssa_coop_checked_close(&p[i])==1);
    }
    CHECK(ssa_coop_session_close(&direct)==1);
}
static unsigned life_steps,blocked,revived,early_reports,respawn_keys;
static void respawn_team(SsaCoopConnectionConfig cfg,unsigned count){
    SsaCoopChecked *peer[16]={0};
    unsigned victim=count-1, victims=(1u<<victim)|(count>2), survivor=count>2?1:0;
    unsigned gen=2+cfg.friendly_fire;
    for(unsigned i=0;i<count;++i){
        cfg.observer=i;
        CHECK(ssa_coop_checked_open(&peer[i],&cfg,i?"127.0.0.1":NULL,i?ssa_coop_checked_port(peer[0]):0,0,NULL)==1);
        if(i==victim && cfg.friendly_fire)CHECK(ssa_coop_checked_controls(peer[i],64)==1);
        SsaNativeGame *g=ssa_coop_checked_game(peer[i]);
        int x=g->plan.player_starts[0].x-128;
        g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);
        g->map.data[g->map.sectors+10]=255;
        for(unsigned j=0;j<count;++j){
            place(g,j,x+1280+(int)(j%4)*128,x+128+(int)(j/4)*128,0);
            if(victims&(1u<<j))place(g,j,x+(j?128:384),x+128,0);
        }
    }
    uint64_t hold=0;
    unsigned done=0;
    for(uint64_t now=0;now<150000 && done<count;now+=5){
        done=0;
        for(unsigned k=count;k;--k){
            unsigned i=k-1;
            SsaCoopChecked *c=peer[i];SsaNativeGame *g=ssa_coop_checked_game(c);
            int x=g->plan.player_starts[0].x-128;
            CHECK(ssa_coop_checked_poll(c,now)==0);
            SsaCoopCheckedInfo a=info(c);
            if(a.state!=SSA_CHECKED_INPUT)continue;
            unsigned t=a.current.tick,epoch=a.current.generation;
            CHECK(epoch==gen+(t>=304?1+(count>2):0) && a.verification.state==SSA_COOP_VERIFY_MATCHED);
            if(t==305){++done;continue;}
            unsigned requests=t==303?victims:(t==1 || t==302)?1u<<victim:0;
            int r;
            if(i==victim && cfg.friendly_fire){
                SsaCoopFrame f;
                CHECK(ssa_coop_checked_frame(c,now,NULL,NULL,&f)==1);
                r=(int)f.advanced;
            }else{
                if(requests&(1u<<i)){
                    CHECK(ssa_coop_checked_respawn(c,epoch-1,t,now+30000)==-1);
                    CHECK(ssa_coop_checked_respawn(c,epoch,t+1,now+30000)==-1);
                    CHECK(ssa_coop_checked_respawn(c,epoch,t,now)==(int)!a.submitted);
                    CHECK(ssa_coop_checked_respawn(c,epoch,t,now)==0);
                }else{
                    if(i==survivor && t==303)CHECK(ssa_coop_checked_respawn(c,epoch,t,now)==-1);
                    SsaCoopMoveCommand cmd={0};cmd.controls_enabled=1;
                    CHECK(ssa_coop_checked_submit(c,epoch,t,&cmd,now)==(int)!a.submitted);
                }
                if(!i && t==303){
                    if(!hold)hold=now+150;
                    if(now<hold)continue;
                }
                r=ssa_coop_checked_step(c,epoch,t,now);
            }
            if(!r)continue;
            CHECK(r==1);++life_steps;
            a=info(c);
            CHECK(a.current.tick==t+1 && a.requested==requests && a.respawned==(t==303?victims:0));
            if(requests && t<303)++blocked;
            /* Test-only fixtures before this boundary is hashed on any peer. */
            if(t==0){
                g->map.data[g->map.sectors+10]=8;
                for(unsigned j=0;j<count;++j)if(victims&(1u<<j)){
                    CHECK(!g->players[j].inventory.health);
                    g->players[j].inventory.ammo[2]=17;g->players[j].inventory.weapons=7;
                }
            }
            if(t==301)place(g,survivor,g->plan.player_starts[victim].x,g->plan.player_starts[victim].y,0);
            if(t==302)place(g,survivor,x+1700,x+900,0);
            if(i==victim && cfg.friendly_fire && (!t || t==301 || t==302)){
                CHECK(ssa_coop_checked_key(c,'R',1,0)==1 && ssa_coop_checked_key(c,'R',0,0)==1);
                ++respawn_keys;
            }
            if(t==303){
                if(i && info(peer[0]).current.tick==303)++early_reports;
                CHECK(g->coop_visuals.count==1+(unsigned)(count>2));
                for(unsigned j=0;j<g->coop_visuals.count;++j)
                    CHECK(g->coop_visuals.particles[j].id==5 && !g->coop_visuals.particles[j].entity.owner);
                for(unsigned j=0;j<count;++j)if(victims&(1u<<j)){
                    SsaInventory *v=&g->players[j].inventory;
                    CHECK(v->health==100 && v->ammo[2]==17 && v->weapons==7);
                    ++revived;
                }
            }
        }
    }
    CHECK(done==count);
    for(unsigned i=0;i<count;++i)CHECK(ssa_coop_checked_close(&peer[i])==1);
}
static unsigned wipe_peers,late_steps;
static void wipe_team(SsaCoopConnectionConfig cfg,unsigned count){
    SsaCoopChecked *peer[16]={0};Relay relay[15];
    unsigned gen=2+cfg.friendly_fire,victim=count-1;
    for(unsigned i=0;i<count;++i){
        cfg.observer=i;
        uint16_t port=i?relay_open(&relay[i-1],ssa_coop_checked_port(peer[0])):0;
        CHECK(ssa_coop_checked_open(&peer[i],&cfg,i?"127.0.0.1":NULL,port,0,NULL)==1);
        SsaNativeGame *g=ssa_coop_checked_game(peer[i]);
        int x=g->plan.player_starts[0].x-128;
        g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);
        g->map.data[g->map.sectors+10]=255;
        for(unsigned j=0;j<victim;++j)place(g,j,x+1280+(int)(j%4)*128,x+128+(int)(j/4)*128,0);
        place(g,victim,x+128,x+128,0);
    }
    SsaCoopMoveCommand cmd={0};cmd.controls_enabled=1;
    unsigned done=0;uint64_t now=0,hold=0;
    for(;now<25000 && done<count;now+=5){
        for(unsigned i=1;i<count;++i)relay_pump(&relay[i-1]);
        done=0;
        for(unsigned i=0;i<count;++i){
            SsaCoopChecked *c=peer[i];
            int result=ssa_coop_checked_poll(c,now);
            SsaCoopCheckedInfo a=info(c);
            CHECK(result>=0 && a.current.generation==gen && a.current.tick<=3);
            if(result){
                CHECK(a.state==SSA_CHECKED_FATAL && a.current.status==SSA_COOP_SESSION_FATAL &&
                      a.current.tick==3 && a.verification.state==SSA_COOP_VERIFY_MATCHED &&
                      a.requested==(1u<<victim) && !a.respawned);
                ++done;continue;
            }
            if(a.state!=SSA_CHECKED_INPUT)continue;
            unsigned t=a.current.tick;CHECK(t<3);
            if(t==2 && i==victim){
                CHECK(ssa_coop_checked_respawn(c,gen,t,now)==(int)!a.submitted);
                if(info(peer[0]).current.tick<3)continue;
                if(!hold)hold=now+250;
                if(now<hold)continue;
            }else CHECK(ssa_coop_checked_submit(c,gen,t,&cmd,now)==(int)!a.submitted);
            result=ssa_coop_checked_step(c,gen,t,now);
            if(!result)continue;
            if(result!=(t==2?SSA_COOP_TRAVERSE_FATAL:1))
                fprintf(stderr,"wipe slot%u t%u result%d failure%u\n",i,t,result,info(c).failure);
            CHECK(result==(t==2?SSA_COOP_TRAVERSE_FATAL:1));
            if(t==1){
                SsaNativeGame *g=ssa_coop_checked_game(c);int x=g->plan.player_starts[0].x-128;
                CHECK(!g->players[victim].inventory.health);
                SsaPlayerGameplay *gp=i==victim?&g->gameplay:&g->remote_gameplay[victim];
                gp->lifecycle.death_ticks=301;
                for(unsigned j=0;j<victim;++j)place(g,j,x+128+(int)(j%4)*128,x+128+(int)(j/4)*128,0);
            }else if(t==2 && i==victim){
                CHECK(info(peer[0]).state==SSA_CHECKED_VERIFYING);
                ++late_steps;
                for(unsigned j=1;j<count;++j)relay[j-1].dropped&=~((1u<<4)|(1u<<5));
            }
        }
    }
    CHECK(done==count);
    SsaCoopCheckedInfo host=info(peer[0]);
    for(unsigned i=0;i<count;++i){
        CHECK(!memcmp(info(peer[i]).local.value,host.local.value,32));
        CHECK(ssa_coop_checked_respawn(peer[i],gen,3,now)==-1 && ssa_coop_checked_step(peer[i],gen,3,now)==-1);
        CHECK(ssa_coop_checked_close(&peer[i])==1);++wipe_peers;
        if(i)CLOSE(relay[i-1].socket);
    }
}
#ifdef _WIN32
#include <windows.h>
#include "coop_checked_audio.inc"
/* One real-time loopback participant. The parent compares terminal digests
 * and enforces an overall deadline independently of each peer's clock. */
static int participant(PathChar **argv,int audio){
    size_t rn,n;uint8_t *rom=readfile(argv[1],&rn),*data=readfile(argv[2],&n);
    unsigned slot=wcstoul(argv[3],NULL,10),port=wcstoul(argv[4],NULL,10),ff=wcstoul(argv[5],NULL,10);
    SsaCoopConnectionConfig cfg={data,n,rom,rn,0,slot,ff};
    SsaCoopChecked *c=NULL;
    CHECK(ssa_coop_checked_open(&c,&cfg,slot?"127.0.0.1":NULL,(uint16_t)port,GetTickCount64(),NULL)==1);
    free(data);
    CHECK(ssa_coop_checked_controls(c,64)==1);
    SsaNativeGame *g=ssa_coop_checked_game(c);
    unsigned count=g->player_count,victim=count-1,at=count==2?303:6;
    unsigned rate=count==2?8000:count==4?44100:48000;
    if(audio){
        CHECK(ssa_coop_checked_audio_open(c,2+ff,0,rate,0,NULL)==1);
        SsaCoopCheckedAudioInfo first=output_info(c);
        CHECK(!first.device.submitted && first.device.suspended && !first.music.frames);
        g=ssa_coop_checked_game(c);
    }
    int x=g->plan.player_starts[0].x-128;
    g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);
    g->map.data[g->map.sectors+10]=255;
    for(unsigned i=0;i<victim;++i)place(g,i,x+1280+(int)(i%4)*128,x+128+(int)(i/4)*128,0);
    place(g,victim,x+128,x+128,0);
    if(!slot){printf("PORT %u\n",ssa_coop_checked_port(c));fflush(stdout);}
    unsigned sampled=0,t=0;
    for(;;){
        SsaCoopFrame f;
        CHECK(ssa_coop_checked_frame(c,GetTickCount64(),NULL,NULL,&f)==1);
        sampled+=f.sampled;
        if(f.advanced){
            g=ssa_coop_checked_game(c);
            CHECK(f.tick==++t && sampled==t && t<=at+3);
            if(t==1){
                CHECK(!g->players[victim].inventory.health);
                g->map.data[g->map.sectors+10]=8;
                g->players[victim].inventory.ammo[2]=17;g->players[victim].inventory.weapons=7;
            }
            if(t==2 && count>2){
                SsaPlayerGameplay *gp=slot==victim?&g->gameplay:&g->remote_gameplay[victim];
                gp->lifecycle.death_ticks=301;
            }
            if(t==at && slot==victim){
                CHECK(ssa_coop_checked_key(c,'R',1,0)==1 && ssa_coop_checked_key(c,'R',0,0)==1);
            }
            if(t==at+1){
                SsaInventory v=g->players[victim].inventory;
                CHECK(info(c).respawned==(1u<<victim) && v.health==100 && v.weapons==7 && v.ammo[2]==17);
                if(audio){
                    SsaCoopCheckedAudioInfo a=output_info(c);
                    CHECK(!a.device.queued && a.device.suspended && a.device.resets==1 && a.sounds.effect_sounds_emitted);
                }
            }
            if(t==at+2){
                g->map.data[g->map.sectors+10]=255;
                for(unsigned i=0;i<count;++i)place(g,i,x+128+(int)(i%4)*128,x+128+(int)(i/4)*128,0);
            }
        }
        if(f.state==SSA_CHECKED_FATAL)break;
        CHECK(f.state<SSA_CHECKED_DIVERGED);
        Sleep(1);
    }
    SsaCoopCheckedInfo a=info(c);
    CHECK(t==at+3 && a.current.generation==3+ff && a.verification.state==SSA_COOP_VERIFY_MATCHED);
    printf("FATAL %u %u %u ",slot,t,a.current.generation);
    for(unsigned i=0;i<32;++i)printf("%02x",a.local.value[i]);
    puts("");fflush(stdout);
    unsigned votes=0,active=0;
    uint64_t fatal_cursor=0;
    if(audio){
        SsaCoopCheckedAudioInfo u=output_info(c);
        CHECK(!u.device.queued && u.device.resets==2 && u.music.frames && u.music.suspended);
        fatal_cursor=u.music.frames;
    }
    for(;;){
        a=info(c);
        if(a.state==SSA_CHECKED_COMPLETE)break;
        if((a.state==SSA_CHECKED_FATAL || a.state==SSA_CHECKED_EXIT) && !a.voted){
            if(audio){
                SsaCoopCheckedAudioInfo u=output_info(c);
                CHECK(!u.device.queued && u.device.suspended && u.device.resets==2+active);
                if(a.state==SSA_CHECKED_FATAL)CHECK(u.music.frames==fatal_cursor);
            }
            unsigned decline=a.state==SSA_CHECKED_FATAL && a.attempt==1 && !slot;
            if(a.attempt==2)CHECK(a.rejected==1 && a.state==SSA_CHECKED_FATAL);
            CHECK(ssa_coop_checked_transition(c,a.current.generation,a.current.tick,a.attempt,!decline,
                  GetTickCount64(),NULL)==(decline?2:1));
            ++votes;
        }
        SsaCoopFrame f;
        CHECK(ssa_coop_checked_frame(c,GetTickCount64(),NULL,NULL,&f)==1 && f.state!=SSA_CHECKED_DIVERGED);
        if(f.advanced){
            CHECK(f.advanced==1 && f.tick==1 && f.generation==4+ff+active);
            if(audio){
                SsaCoopCheckedAudioInfo u=output_info(c);
                CHECK(u.device.generation==f.generation && u.music.frames && u.device.queued==3);
            }
            g=ssa_coop_checked_game(c);
            CHECK(g->players[victim].inventory.health>0);
            /* Place before the first poll, so tick 1 itself verifies the exit. */
            place(g,0,x+3500,x+512,0);
            ++active;
        }
        Sleep(1);
    }
    CHECK(active==2 && votes==4 && a.current.map==1 && a.current.tick==1 && a.current.generation==6+ff &&
          a.current.status==SSA_COOP_SESSION_COMPLETE && a.verification.state==SSA_COOP_VERIFY_MATCHED);
    printf("COMPLETE %u 1 %u ",slot,a.current.generation);
    for(unsigned i=0;i<32;++i)printf("%02x",a.local.value[i]);
    puts("");fflush(stdout);
    uint64_t end=GetTickCount64()+750;
    while(GetTickCount64()<end){CHECK(ssa_coop_checked_poll(c,GetTickCount64())==1);Sleep(1);}
    if(audio){
        SsaCoopCheckedAudioInfo u=output_info(c);
        CHECK(!u.device.gain && u.device.peak && u.device.resets==4 && !u.device.queued &&
              u.device.suspended && u.music.suspended && u.device.submitted>=12 && u.device.rate==rate);
        printf("OUTPUT %u %u %llu %llu %llu %u\n",slot,rate,(unsigned long long)u.device.submitted,
               (unsigned long long)u.device.recycled,(unsigned long long)u.device.resets,u.device.peak);
    }
    CHECK(ssa_coop_checked_close(&c)==1);free(rom);return 0;
}
#endif
#include "coop_checked_campaign.inc"
#ifdef _WIN32
#include "coop_visuals.inc"
#endif
int main(int argc,PathChar **argv){
#ifdef _WIN32
    int focused=argc==4 && !wcscmp(argv[3],L"schedule");
#else
    int focused=argc==4 && !strcmp(argv[3],"schedule");
#endif
    if(focused){size_t rn,n;uint8_t *rom=readfile(argv[1],&rn),*data=readfile(argv[2],&n);
        SsaCoopConnectionConfig cfg={data,n,rom,rn,0,0,0};
        for(unsigned ff=0;ff<2;++ff){cfg.friendly_fire=ff;cfg.map=ff;schedule(cfg,2);}
        free(data);free(rom);printf("PASS focused co-op scheduler: %u samples, %u commits, %u waits\n",samples,scheduled_steps,waits);return 0;
    }
    if(argc==9){campaigns(argv);return 0;}
#ifdef _WIN32
    if(argc==5)return visual_gate(argv);
    if(argc==3)return output_gate(argv);
    if(argc==6 || argc==7)return participant(argv,argc==7);
#endif
    CHECK(argc==8);size_t rn;uint8_t *rom=readfile(argv[1],&rn);
    SsaPcRenderer renderer={0};CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
    for(unsigned k=0;k<3;++k){
        unsigned count=k==0?2:k==1?4:16;
        size_t n;uint8_t *data=readfile(argv[k+2],&n);
        SsaCoopConnectionConfig cfg={data,n,rom,rn,0,0,0};
        if(!k)faults(cfg);
        for(unsigned ff=0;ff<2;++ff){
            cfg.friendly_fire=ff;
            cfg.map=ff;
            schedule(cfg,count);
            for(unsigned map=0;map<2;++map){
                cfg.map=map;
                team(cfg,count,16,32,&renderer,vk);
                team(cfg,count,ff?0:count-1,map?7:0,&renderer,vk);
            }
        }
        free(data);
        data=readfile(argv[k+5],&n);
        cfg.package=data;cfg.package_size=n;cfg.map=0;
        for(unsigned ff=0;ff<2;++ff){cfg.friendly_fire=ff;wipe_team(cfg,count);respawn_team(cfg,count);}
        free(data);
    }
    CHECK(held && !ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);ssa_pc_renderer_free(&renderer);free(rom);
    CHECK(waits && draw_failures && samples==scheduled_steps);
    CHECK(early_reports && respawn_keys==9);
    printf("PASS verified wipe: %u stopped peers, %u delayed guests\n",wipe_peers,late_steps);
    printf("PASS requested respawn: %u steps, %u blocked, %u restored inventories, %u guest advances before host, %u R presses\n",life_steps,blocked,revived,early_reports,respawn_keys);
    printf("PASS PC scheduling: %u samples, %u steps, %u waits, %u draws, %u isolated draw failures\n",samples,scheduled_steps,waits,frames,draw_failures);
    printf("PASS checked UDP: %u teams, %u steps, %u matched boundaries, %u divergence stops, %u guards, %u draws, %u ahead, %u duplicates\n",teams,steps,checks,diverged,guards,draws,held,duplicates);
    return 0;
}
