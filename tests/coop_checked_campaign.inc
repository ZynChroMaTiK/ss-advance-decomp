/* Real admitted worlds and real UDP. Only player placement, inventory, score
 * and the wipe floor are fixture edits, before each boundary is first hashed. */
typedef struct CancelVote {SsaCoopChecked *owner;unsigned calls,limit;} CancelVote;
static unsigned advances,retries,completions,aborts,unloadable;
static int cancel_vote(void *ctx){
    CancelVote *v=ctx;
    CHECK(ssa_coop_checked_poll(v->owner,0)==-1 && !ssa_coop_checked_game(v->owner));
    CHECK(ssa_coop_checked_transition(v->owner,2,1,1,1,0,NULL)==-1);
    CHECK(ssa_coop_checked_close(&v->owner)==-1);
    return ++v->calls<v->limit;
}
static void campaign(SsaCoopConnectionConfig cfg,unsigned count,unsigned carry,unsigned invalid){
    SsaCoopChecked *peer[16]={0};Relay wire[15];
    SsaCoopDigest entry[16],frozen_digest[16];
    unsigned seen[16]={0},attempts[16]={0};
    unsigned gen=2+cfg.friendly_fire,done=0;
    int offset=count==16?20000:0;
    for(unsigned i=0;i<count;++i){
        cfg.observer=i;
        uint16_t port=i?relay_open(&wire[i-1],ssa_coop_checked_port(peer[0])):0;
        CHECK(ssa_coop_checked_open(&peer[i],&cfg,i?"127.0.0.1":NULL,port,0,NULL)==1);
        SsaNativeGame *g=ssa_coop_checked_game(peer[i]);
        place(g,1,offset+3500,offset+512,0);
        g->score=314159;
        for(unsigned j=0;j<count;++j)g->players[j].inventory.ammo[2]=(int16_t)(10+j);
    }
    uint64_t hold=0;
    for(uint64_t now=0;now<60000 && done<count;now+=5){
        for(unsigned i=1;i<count;++i)relay_pump(&wire[i-1]);
        done=0;
        for(unsigned k=count;k;--k){
            unsigned i=k-1;SsaCoopChecked *c=peer[i];
            int r=ssa_coop_checked_poll(c,now);
            SsaCoopCheckedInfo a=info(c);
            unsigned epoch=a.current.generation,t=a.current.tick,stage=epoch-gen;
            if(r<0 || a.state==SSA_CHECKED_DIVERGED)
                fprintf(stderr,"campaign slot%u stage%u tick%u attempt%u state%u failure%u now%u\n",
                        i,stage,t,a.attempt,a.state,a.failure,(unsigned)now);
            CHECK(r>=0 && a.state!=SSA_CHECKED_DIVERGED && stage<=3 && a.current.friendly_fire==cfg.friendly_fire);
            SsaNativeGame *g=ssa_coop_checked_game(c);
            if(a.state==SSA_CHECKED_COMPLETE){
                CHECK(stage==3 && a.current.map==1 && t==3 && a.current.status==SSA_COOP_SESSION_COMPLETE);
                CHECK(a.verification.state==SSA_COOP_VERIFY_MATCHED && !a.attempt);
                CHECK(ssa_coop_checked_step(c,epoch,t,now)==-1 && ssa_coop_checked_transition(c,epoch,t,1,1,now,NULL)==-1);
                ++done;continue;
            }
            if(a.state==SSA_CHECKED_FATAL || a.state==SSA_CHECKED_EXIT){
                CHECK(stage<=2 && (a.state==SSA_CHECKED_FATAL)==(stage==1) && t==stage+1);
                if(a.voted)continue;
                if(attempts[i]!=a.attempt){
                    if(a.attempt==1){
                        frozen_digest[i]=a.local;
                        if(!i)for(unsigned j=1;j<count;++j)wire[j-1].dropped&=~((1u<<4)|(1u<<5));
                    }else{
                        unsigned rejected=invalid?(1u<<count)-1:a.attempt==2?1u<<(count-1):1;
                        CHECK(a.rejected==rejected && !memcmp(&a.local,&frozen_digest[i],sizeof a.local));
                        ++aborts;
                    }
                    attempts[i]=a.attempt;
                }
                if(invalid && a.attempt==2){++done;continue;}
                if(!stage && !i && a.attempt==3){
                    if(!hold)hold=now+300;
                    if(now<hold)continue;
                }
                CHECK(a.attempt<=3 && ssa_coop_checked_step(c,epoch,t,now)==-1);
                CHECK(ssa_coop_checked_transition(c,epoch+1,t,a.attempt,1,now+30000,NULL)==-1);
                CHECK(ssa_coop_checked_transition(c,epoch,t+1,a.attempt,1,now+30000,NULL)==-1);
                CHECK(ssa_coop_checked_transition(c,epoch,t,a.attempt-1,1,now+30000,NULL)==-1);
                unsigned decline=a.attempt==2 && !i;
                unsigned cancel=!invalid && a.attempt==1 && i==count-1;
                CancelVote v={c,0,stage==2?1u:2u};SsaLoadControl control={cancel_vote,&v};
                int value=ssa_coop_checked_transition(c,epoch,t,a.attempt,!decline,now,cancel?&control:NULL);
                CHECK(value==((invalid || decline || cancel)?2:1));
                CHECK(v.calls==(cancel?v.limit:0) && info(c).voted && ssa_coop_checked_game(c)==g);
                CHECK(ssa_coop_checked_transition(c,epoch,t,a.attempt,1,now,NULL)==0);
                if(invalid)++unloadable;
                continue;
            }
            if(a.state!=SSA_CHECKED_INPUT)continue;
            CHECK(!a.attempt && !a.voted && !a.rejected && stage<3 && a.current.map==(stage!=0));
            if(!t && stage && seen[i]!=stage){
                seen[i]=stage;attempts[i]=0;
                CHECK(g->score==314159);
                for(unsigned j=0;j<count;++j){
                    const SsaInventory *v=&g->players[j].inventory;
                    if(carry)CHECK(v->health==100 && v->ammo[2]==(int)(10+j));
                    else CHECK(v->health==145 && v->ammo[5]==11 && v->weapons==33);
                }
                if(stage==1){entry[i]=a.local;++advances;}
                else{
                    CHECK(!memcmp(entry[i].sections,a.local.sections,SSA_COOP_DIGEST_SESSION*32));
                    ++retries;
                }
            }
            SsaCoopMoveCommand cmd={0};cmd.controls_enabled=1;
            if(stage==2 && i==1 && t)cmd.keys=0x40;
            CHECK(ssa_coop_checked_submit(c,epoch,t,&cmd,now)==(int)!a.submitted);
            r=ssa_coop_checked_step(c,epoch,t,now);
            if(!r)continue;
            CHECK(r==(stage==1 && t==1?SSA_COOP_TRAVERSE_FATAL:1));
            if(stage==1 && !t){
                g->score+=77;g->players[0].inventory.ammo[2]=1;
                g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);
                g->map.data[g->map.sectors+10]=255;
            }else if(stage==2 && !t)place(g,1,offset+1536,offset+512,0);
        }
    }
    CHECK(done==count);
    SsaCoopCheckedInfo host=info(peer[0]);
    for(unsigned i=0;i<count;++i){
        CHECK(!memcmp(host.local.value,info(peer[i]).local.value,32));
        if(!invalid)++completions;
        CHECK(ssa_coop_checked_close(&peer[i])==1);
        if(i)CLOSE(wire[i-1].socket);
    }
}
static void campaigns(PathChar **argv){
    size_t rn,n;uint8_t *rom=readfile(argv[1],&rn);
    for(unsigned k=0;k<7;++k){
        uint8_t *data=readfile(argv[2+k],&n);
        SsaCoopConnectionConfig cfg={data,n,rom,rn,0,0,0};
        for(unsigned ff=0;ff<2;++ff){
            cfg.friendly_fire=ff;
            campaign(cfg,k%3==0?2:k%3==1?4:16,k>=3,k==6);
        }
        free(data);
    }
    free(rom);
    CHECK(advances==88 && retries==88 && completions==88 && aborts==532 && unloadable==4);
    printf("PASS verified campaign: %u advances, %u retries, %u completions, %u aborted votes, %u failed loads\n",
           advances,retries,completions,aborts,unloadable);
}
