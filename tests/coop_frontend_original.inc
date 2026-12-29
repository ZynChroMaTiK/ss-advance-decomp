/* Loopback frontend acceptance of the original ROM campaign. Exit injection
 * queues the real ROM exit script; it does not bypass checked voting/carry. */
static void original_flow_difficulty(App **a,unsigned start,unsigned capacity,unsigned ff,unsigned revision,unsigned difficulty){
    static const unsigned exits[12]={3,8,8,11,7,13,9,5,8,3,7,11};
    SsaMenu *host=a[0]->menu;host->coop.campaign=0;host->coop.map=start;
    host->coop.players=capacity;host->coop.min_players=2;host->coop.friendly_fire=ff;
    host->coop.rules=SSA_ARENA_THIRDPERSON|SSA_ARENA_JUMP;
    if(revision)host->coop.rules|=SSA_COOP_ALTERNATE_BALANCE;
    host->coop.difficulty=difficulty;
    a[1]->menu->coop.difficulty=(difficulty+1)%ssa_balance_count(revision);
    launch(a[0]);launch(a[1]);unsigned ready=0;
    for(unsigned n=0;n<6000 && !ready;++n){
        for(unsigned j=0;j<2;++j)CHECK(coop_lobby_service(a[j],GetTickCount64()) && a[j]->coop.lobby && !a[j]->coop.owner);
        ready=host->net_can_start;Sleep(1);
    }
    CHECK(ready && a[1]->menu->coop.campaign==0 && a[1]->menu->coop.map==start && a[1]->menu->coop.friendly_fire==ff &&
        a[1]->menu->coop.difficulty==difficulty);
    host->selection=1;menu_key(a[0],VK_RETURN);
    for(unsigned n=0;n<15000 && (!a[0]->coop.owner || !a[1]->coop.owner);++n){
        for(unsigned j=0;j<2;++j){if(a[j]->coop.owner)CHECK(coop_service(a[j],GetTickCount64()));
            else CHECK(coop_lobby_service(a[j],GetTickCount64()) && (a[j]->coop.owner || a[j]->coop.lobby));}Sleep(1);
    }
    CHECK(a[0]->coop.owner && a[1]->coop.owner);
    uint64_t now=GetTickCount64();unsigned rendered[2]={0},queued[2]={0},done=0,votes[2]={0};
    for(unsigned n=0;n<30000 && !done;++n,now+=5){
        for(unsigned j=0;j<2;++j){App *p=a[j];CoopFrontend *c=&p->coop;
            CHECK(coop_service(p,now) && !c->error);SsaCoopCheckedInfo *i=&c->info;
            CHECK(i->current.players==2 && i->current.observer==j && i->current.friendly_fire==ff);
            if(i->state==SSA_CHECKED_COMPLETE)continue;
            if(coop_deciding(i->state)){
                CHECK(i->state!=SSA_CHECKED_FATAL);
                if(!i->voted && !c->vote){press(p,VK_RETURN);CHECK(c->vote);++votes[j];}
                continue;
            }
            if(!c->playing)continue;
            SsaNativeGame *g=ssa_coop_checked_game(c->owner);CHECK(g && g->coop_original && g->level==i->current.map &&
                g->damage.difficulty==ssa_balance_base(revision,difficulty) && g->damage.alternate_balance==revision && ssa_combat_difficulty(&g->damage)==difficulty);
            if(!rendered[j]){SsaCoopFrame frame={0};
                CHECK(ssa_coop_checked_frame(c->owner,now,renderer_matrix,p,&frame)>=0 && !frame.draw_failed);
                rendered[j]=1;CHECK(ssa_coop_checked_focus(c->owner,1)==1);
                press(p,VK_ESCAPE);CHECK(c->confirm_leave);pause_draw(p,now);
                press(p,VK_ESCAPE);pause_draw(p,now);CHECK(!c->confirm_leave);
            }
            if(i->current.tick>=120 && queued[j]!=i->current.map+1){
                CHECK(ssa_level_runtime_enqueue(&g->level_runtime,exits[i->current.map])==0);queued[j]=i->current.map+1;
            }
        }
        done=a[0]->coop.info.state==SSA_CHECKED_COMPLETE && a[1]->coop.info.state==SSA_CHECKED_COMPLETE;
    }
    CHECK(done && rendered[0] && rendered[1] && votes[0]==12-start && votes[1]==12-start);
    CHECK(!memcmp(a[0]->coop.info.local.value,a[1]->coop.info.local.value,32));
    for(unsigned j=0;j<2;++j){back(a[j],now);CHECK(a[j]->menu->coop.difficulty==difficulty);a[j]->menu->coop.difficulty=1;}
    printf("PASS original co-op: start %u, 2-of-%u, FF %u, revision %u, difficulty %u, native renderers, %u checked exits and completion\n",start,capacity,ff,revision,difficulty,12-start);
    fflush(stdout);
}
static void original_flow(App **a,unsigned start,unsigned capacity,unsigned ff){original_flow_difficulty(a,start,capacity,ff,0,start==0?0:start==6?1:2);}
static void difficulty_progression(App **a){
    for(unsigned j=0;j<2;++j){CHECK(!a[j]->profile.enabled);memset(&a[j]->level_progress,0,sizeof a[j]->level_progress);}
    original_flow(a,11,2,0);
    for(unsigned j=0;j<2;++j){CHECK(!ssa_serious_unlocked(&a[j]->serious_progress,ssa_advance_progress_key,12));
        const SsaLevelRecord *r=ssa_level_progress_find(&a[j]->level_progress,ssa_advance_progress_key,12);
        CHECK(ssa_level_progress_best(r,11,0)==3 && !ssa_level_progress_best(r,11,1) && !ssa_level_progress_best(r,0,0));}
    for(unsigned difficulty=0;difficulty<6;++difficulty){
        if(difficulty==SSA_DIFFICULTY_MENTAL){
            /* Host earned the full unlock through the preceding real frontend
             * transitions; a guest without local progress may still join. */
            CHECK(ssa_serious_unlocked(&a[0]->serious_progress,ssa_advance_progress_key,12));
            memset(&a[1]->serious_progress,0,sizeof a[1]->serious_progress);
        }
        original_flow_difficulty(a,0,2,difficulty&1,SSA_ENEMY_BALANCE_SE1,difficulty);
        for(unsigned j=0;j<2;++j){unsigned want=difficulty==SSA_DIFFICULTY_SERIOUS || (difficulty==SSA_DIFFICULTY_MENTAL && !j);
            CHECK(ssa_serious_unlocked(&a[j]->serious_progress,ssa_advance_progress_key,12)==want);
            const SsaLevelRecord *r=ssa_level_progress_find(&a[j]->level_progress,ssa_advance_progress_key,12);
            for(unsigned level=0;level<12;++level)CHECK(ssa_level_progress_best(r,level,1)==difficulty+1);
            CHECK(ssa_level_progress_best(r,11,0)==3 && !ssa_level_progress_best(r,0,0));}
    }
    for(unsigned j=0;j<2;++j)memset(&a[j]->serious_progress,0,sizeof a[j]->serious_progress);
    original_flow_difficulty(a,0,2,0,0,2);
    for(unsigned j=0;j<2;++j){CHECK(ssa_serious_unlocked(&a[j]->serious_progress,ssa_advance_progress_key,12));
        const SsaLevelRecord *r=ssa_level_progress_find(&a[j]->level_progress,ssa_advance_progress_key,12);
        for(unsigned level=0;level<12;++level)CHECK(ssa_level_progress_best(r,level,0)==3 && ssa_level_progress_best(r,level,1)==6);}
    puts("PASS difficulty progression: all six policies, full Original/Alternate Serious unlock, partial-campaign rejection and locked Mental guest; controlled exit scripts, not input-only playthroughs");
}
