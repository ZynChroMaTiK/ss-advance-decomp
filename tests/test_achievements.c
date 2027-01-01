#include "ssa/achievements.h"
#include "ssa/achievement_queue.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"achievements line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
#define HAS(a,id) (((a).unlocked>>(id))&1)
static void notification_queue(void){
    SsaAchievementQueue q={0},copy=q;
    CHECK(ssa_achievement_queue_peek(&q)==SSA_ACH_ID_LIMIT);
    ssa_achievement_queue_pop(&q);CHECK(!memcmp(&q,&copy,sizeof q));
    ssa_achievement_queue_push(&q,~ssa_achievement_mask());CHECK(!memcmp(&q,&copy,sizeof q));
    /* Every possible starting row, both a full burst and interleaved displays.
     * Later lower IDs must never jump ahead of earlier arrivals. */
    for(unsigned start=0;start<SSA_ACH_COUNT;++start)for(unsigned interleave=0;interleave<2;++interleave){
        memset(&q,0,sizeof q);unsigned removed=0;
        for(unsigned i=0;i<SSA_ACH_COUNT;++i){
            unsigned id=ssa_achievement_at((start+i)%SSA_ACH_COUNT)->id;
            ssa_achievement_queue_push(&q,UINT64_C(1)<<id);
            CHECK(q.count==i+1-removed && ssa_achievement_queue_peek(&q)==ssa_achievement_at((start+removed)%SSA_ACH_COUNT)->id);
            copy=q;ssa_achievement_queue_push(&q,q.seen);CHECK(!memcmp(&q,&copy,sizeof q));
            if(interleave && i%3==2){ssa_achievement_queue_pop(&q);++removed;}
        }
        CHECK(q.seen==ssa_achievement_mask());
        while(removed<SSA_ACH_COUNT){
            CHECK(q.count==SSA_ACH_COUNT-removed && ssa_achievement_queue_peek(&q)==ssa_achievement_at((start+removed)%SSA_ACH_COUNT)->id);
            ssa_achievement_queue_pop(&q);++removed;
        }
        CHECK(!q.count && ssa_achievement_queue_peek(&q)==SSA_ACH_ID_LIMIT);
        copy=q;ssa_achievement_queue_push(&q,UINT64_MAX);CHECK(!memcmp(&q,&copy,sizeof q));
    }
    /* Simultaneous awards have catalogue order, ignoring all retired bits. */
    memset(&q,0,sizeof q);ssa_achievement_queue_push(&q,UINT64_MAX);CHECK(q.count==SSA_ACH_COUNT);
    for(unsigned row=0;row<SSA_ACH_COUNT;++row){
        CHECK(ssa_achievement_queue_peek(&q)==ssa_achievement_at(row)->id);ssa_achievement_queue_pop(&q);
    }
    CHECK(!q.count && q.seen==ssa_achievement_mask());
}
static SsaAchievementSample start(unsigned mode,unsigned generation){
    SsaAchievementSample s={0};s.mode=mode;s.generation=generation;s.players=mode==SSA_ACH_SOLO?1:2;s.eligible=1;s.alive=1;s.normal_or_higher=1;s.par_seconds=300;return s;
}
static void observe(SsaAchievements *a,SsaAchievementTracker *t,SsaAchievementSample *s){
    uint64_t old=a->unlocked,n=ssa_achievements_observe(a,t,s);CHECK(n==(a->unlocked&~old) && !(n&~ssa_achievement_mask()));
    SsaAchievements copy=*a;CHECK(!ssa_achievements_observe(a,t,s));CHECK(!memcmp(a,&copy,sizeof copy));
}
static void rules(void){
    SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(SSA_ACH_SOLO,1);
    s.kills[0]=50;observe(&a,&t,&s);CHECK(!a.unlocked && !a.counters[SSA_ACH_KILLS]);
    ++s.tick;++s.kills[0];observe(&a,&t,&s);CHECK(!a.unlocked && a.counters[SSA_ACH_KILLS]==1);
    ++s.tick;s.kills[0]+=99;observe(&a,&t,&s);CHECK(!a.unlocked);
    ++s.tick;s.kills[0]+=889;for(unsigned i=1;i<12;++i)++s.kills[i];
    s.dual=1;s.weapons=1023;observe(&a,&t,&s);
    CHECK(a.counters[SSA_ACH_KILLS]==1000 && HAS(a,SSA_ACH_THOUSAND) && HAS(a,SSA_ACH_BESTIARY) && !HAS(a,SSA_ACH_SPHINX) && !HAS(a,SSA_ACH_WOLFIATOR));
    CHECK(HAS(a,SSA_ACH_DUAL) && HAS(a,SSA_ACH_ARSENAL));
    ++s.tick;s.complete=1;s.base_campaign=1;observe(&a,&t,&s);CHECK(ssa_achievement_progress(&a,SSA_ACH_EGYPT)==1 && !HAS(a,SSA_ACH_EGYPT));
    for(unsigned map=1;map<12;++map){s=start(SSA_ACH_SOLO,map+1);s.map=map;observe(&a,&t,&s);s.tick=10800;s.complete=s.base_campaign=1;observe(&a,&t,&s);}
    CHECK(HAS(a,SSA_ACH_EGYPT) && HAS(a,SSA_ACH_ROME) && !a.counters[SSA_ACH_LEGACY_LEVELS] && HAS(a,SSA_ACH_PAR_LEVELS));
    s=start(SSA_ACH_COOP,13);observe(&a,&t,&s);++s.tick;s.complete=1;observe(&a,&t,&s);CHECK(HAS(a,SSA_ACH_COMPANY));
    s=start(SSA_ACH_COOP,14);s.players=1;observe(&a,&t,&s);++s.tick;s.complete=1;observe(&a,&t,&s);CHECK(!HAS(a,SSA_ACH_PARTY_ONE));
    s=start(SSA_ACH_DEATHMATCH,15);observe(&a,&t,&s);SsaAchievements before=a;
    for(unsigned i=0;i<25;++i){++s.tick;s.alive=0;observe(&a,&t,&s);++s.tick;s.alive=1;observe(&a,&t,&s);}
    CHECK(!memcmp(&a,&before,sizeof a));
    ++s.tick;s.complete=1;observe(&a,&t,&s);CHECK(!HAS(a,SSA_ACH_PARTICIPATION));
    for(unsigned i=0;i<10;++i){s=start(SSA_ACH_DEATHMATCH,16+i);observe(&a,&t,&s);s.tick=1;s.frags=5;s.kills[0]=100;s.complete=s.won=1;observe(&a,&t,&s);}
    CHECK(a.counters[SSA_ACH_KILLS]==1000 && a.counters[SSA_ACH_FRAGS]==50 && a.counters[SSA_ACH_WINS]==10);
    CHECK(HAS(a,SSA_ACH_FIRST_FRAG) && HAS(a,SSA_ACH_FIRST_WIN) && HAS(a,SSA_ACH_TEN_WINS));
    CHECK(ssa_achievement_count(&a)==11 && a.unlocked==(ssa_achievement_mask()&((UINT64_C(1)<<SSA_ACH_BARRIER)-1)));
    CHECK(!a.counters[SSA_ACH_LEGACY_SHOTS] && !a.counters[SSA_ACH_LEGACY_DEATHS]);
    const unsigned ids[]={2,3,28,29,6,7,8,9,14,15,32,38,39,40,33,34,35,36,37,41,42,43,44,45};
    CHECK(sizeof ids/sizeof ids[0]==SSA_ACH_COUNT);
    for(unsigned i=0;i<SSA_ACH_COUNT;++i){const SsaAchievementDefinition *d=ssa_achievement_at(i);
        CHECK(d && d->id==ids[i] && ssa_achievement_definition(ids[i])==d && *d->name && *d->description && *d->modes);
        CHECK(ssa_achievement_progress(&a,d->id)==(d->hidden || d->id>=38?0:d->target));}
    for(unsigned i=0;i<SSA_ACH_ID_LIMIT;++i)if(!(ssa_achievement_mask()&(UINT64_C(1)<<i)))
        CHECK(!ssa_achievement_definition(i) && !ssa_achievement_progress(&a,i));
}
static void retired_first_kill(void){
    /* The old saved bit survives, but cannot count, display, notify or re-unlock. */
    SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(SSA_ACH_SOLO,1);
    a.unlocked=1;CHECK(!ssa_achievement_definition(0) && !ssa_achievement_count(&a) && !ssa_achievement_progress(&a,0));
    observe(&a,&t,&s);s.tick=1;s.kills[0]=1;observe(&a,&t,&s);CHECK(a.unlocked==1 && a.counters[SSA_ACH_KILLS]==1);
    s.tick=2;s.kills[0]=999;observe(&a,&t,&s);CHECK(a.unlocked==1 && !ssa_achievement_count(&a));
    s.tick=3;s.kills[0]=1000;observe(&a,&t,&s);CHECK(a.unlocked==(UINT64_C(1)|(UINT64_C(1)<<SSA_ACH_THOUSAND)) && ssa_achievement_count(&a)==1);
    uint8_t bytes[64];SsaAchievements copy={0};CHECK(ssa_achievements_encode(&a,bytes,sizeof bytes) && ssa_achievements_decode(&copy,bytes,sizeof bytes) && !memcmp(&a,&copy,sizeof a));
}
static void campaign_kills(void){
    /* Campaign samples carry local kills; deathmatch remains separate. */
    for(unsigned mode=SSA_ACH_SOLO;mode<=SSA_ACH_DEATHMATCH;++mode)
    for(unsigned roster=0;roster<3;++roster){
        const unsigned players[]={1,2,16};if(mode==SSA_ACH_SOLO && roster)continue;
        SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(mode,1);s.players=players[roster];
        a.counters[SSA_ACH_KILLS]=999;a.enemy_types=0x7ff;
        for(unsigned i=0;i<12;++i)s.kills[i]=1000;
        observe(&a,&t,&s);CHECK(a.counters[SSA_ACH_KILLS]==999 && a.enemy_types==0x7ff && !a.unlocked);
        for(unsigned i=0;i<12;++i)s.kills[i]+=1000;
        ++s.tick;s.frags=7;observe(&a,&t,&s);
        CHECK(a.counters[SSA_ACH_KILLS]==(mode!=SSA_ACH_DEATHMATCH?12999u:999u));
        CHECK(a.enemy_types==(mode!=SSA_ACH_DEATHMATCH?0xfff:0x7ff));
        CHECK(HAS(a,SSA_ACH_THOUSAND)==(mode!=SSA_ACH_DEATHMATCH) && HAS(a,SSA_ACH_BESTIARY)==(mode!=SSA_ACH_DEATHMATCH));
        CHECK(a.counters[SSA_ACH_FRAGS]==(mode==SSA_ACH_DEATHMATCH?7u:0u));
        CHECK(!HAS(a,SSA_ACH_SPHINX) && !HAS(a,SSA_ACH_WOLFIATOR));
        /* Changing mode establishes a fresh world baseline without importing
         * its prior kills or losing accumulated personal progress. */
        if(mode!=SSA_ACH_SOLO){unsigned kills=a.counters[SSA_ACH_KILLS],types=a.enemy_types;
            s.mode=SSA_ACH_SOLO;s.players=1;++s.generation;
            observe(&a,&t,&s);CHECK(a.counters[SSA_ACH_KILLS]==kills && a.enemy_types==types);
            ++s.tick;++s.kills[11];observe(&a,&t,&s);
            CHECK(a.counters[SSA_ACH_KILLS]==kills+1 && a.enemy_types==0xfff && HAS(a,SSA_ACH_THOUSAND) && HAS(a,SSA_ACH_BESTIARY));}
    }
}
static void retired_bosses(void){
    const uint64_t retired=(UINT64_C(1)<<SSA_ACH_SPHINX)|(UINT64_C(1)<<SSA_ACH_WOLFIATOR);
    SsaAchievements a={0},copy={0},committed={0};a.unlocked=retired;
    CHECK(!(ssa_achievement_mask()&retired) && !ssa_achievement_count(&a));
    for(unsigned id=SSA_ACH_SPHINX;id<=SSA_ACH_WOLFIATOR;++id){
        CHECK(!ssa_achievement_definition(id) && !ssa_achievement_progress(&a,id));
        CHECK(!ssa_achievements_event(&a,id));
    }
    uint8_t before[64],after[64];CHECK(ssa_achievements_encode(&a,before,sizeof before));
    CHECK(ssa_achievements_decode(&copy,before,sizeof before) && copy.unlocked==retired);
    CHECK(ssa_achievements_encode(&copy,after,sizeof after) && !memcmp(before,after,sizeof before));
    ssa_achievements_merge(&copy,&a,&committed);CHECK(copy.unlocked==retired && !ssa_achievement_count(&copy));
    SsaAchievementQueue q={0};ssa_achievement_queue_push(&q,retired);CHECK(!q.count);
    /* Boss species still belong to the 12-type singleplayer checklist. */
    a.enemy_types=0xc00;CHECK(!ssa_achievements_refresh(&a) && ssa_achievement_progress(&a,SSA_ACH_BESTIARY)==2);
    a.enemy_types=0xfff;CHECK(ssa_achievements_refresh(&a)==(UINT64_C(1)<<SSA_ACH_BESTIARY));
    CHECK(a.unlocked==(retired|(UINT64_C(1)<<SSA_ACH_BESTIARY)) && ssa_achievement_count(&a)==1);
}
static void retired_session_awards(void){
    const uint64_t retired=(UINT64_C(1)<<SSA_ACH_PARTY_ONE)|(UINT64_C(1)<<SSA_ACH_PARTICIPATION);
    CHECK(!(ssa_achievement_mask()&retired) && !ssa_achievement_definition(SSA_ACH_PARTY_ONE) && !ssa_achievement_definition(SSA_ACH_PARTICIPATION));
    for(unsigned version=1;version<=4;++version){
        SsaAchievements a={0},copy={0},committed={0};uint8_t before[64],after[64];
        a.unlocked=retired;
        if(version==2)a.par_levels=1;
        if(version==3)a.time_strike_blanks=1;
        if(version==4)a.mental_levels=1;
        CHECK(!ssa_achievement_count(&a) && !ssa_achievement_progress(&a,SSA_ACH_PARTY_ONE));
        CHECK(!ssa_achievement_progress(&a,SSA_ACH_PARTICIPATION));
        CHECK(!ssa_achievements_event(&a,SSA_ACH_PARTY_ONE) && !ssa_achievements_event(&a,SSA_ACH_PARTICIPATION) && !ssa_achievements_refresh(&a));
        CHECK(ssa_achievements_encode(&a,before,sizeof before) && before[7]=='0'+version);
        CHECK(ssa_achievements_decode(&copy,before,sizeof before) && !memcmp(&copy,&a,sizeof a));
        CHECK(ssa_achievements_encode(&copy,after,sizeof after) && !memcmp(before,after,sizeof before));
        ssa_achievements_merge(&copy,&a,&committed);
        CHECK(copy.unlocked==retired && !ssa_achievement_count(&copy));
        SsaAchievementQueue q={0};ssa_achievement_queue_push(&q,retired);CHECK(!q.count && !q.seen);
    }
    /* Solo co-op still earns campaign progress. Team completion still requires
     * more than one player; neither fresh nor old profiles can notify ID27. */
    const unsigned rosters[]={1,2,16};
    for(unsigned old=0;old<2;++old)for(unsigned i=0;i<3;++i){
        SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(SSA_ACH_COOP,1);
        a.unlocked=old?retired:0;s.players=rosters[i];s.base_campaign=s.mental_difficulty=1;
        observe(&a,&t,&s);s.tick=s.elapsed=1;s.complete=1;observe(&a,&t,&s);
        CHECK(a.base_levels==1 && a.par_levels==1 && a.mental_levels==1);
        CHECK(HAS(a,SSA_ACH_PARTY_ONE)==old && HAS(a,SSA_ACH_COMPANY)==(i>0));
        CHECK(a.counters[SSA_ACH_COOP_LEVELS]==(i>0) && ssa_achievement_count(&a)==(i>0));
        CHECK(!ssa_achievement_progress(&a,SSA_ACH_PARTY_ONE) && !ssa_achievements_event(&a,SSA_ACH_PARTY_ONE));
    }
    /* A zero-frag finish never earns the retired award; existing win/frag
     * milestones still work for winners and players who scored. */
    for(unsigned old=0;old<2;++old)for(unsigned won=0;won<2;++won)for(unsigned frag=0;frag<2;++frag){
        SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(SSA_ACH_DEATHMATCH,1);
        a.unlocked=old?retired:0;observe(&a,&t,&s);s.tick=1;s.frags=frag;s.won=won;s.complete=1;observe(&a,&t,&s);
        CHECK((a.unlocked&retired)==(old?retired:0));
        CHECK(a.counters[SSA_ACH_WINS]==won && a.counters[SSA_ACH_FRAGS]==frag);
        CHECK(HAS(a,SSA_ACH_FIRST_WIN)==won && HAS(a,SSA_ACH_FIRST_FRAG)==frag);
        CHECK(ssa_achievement_count(&a)==won+frag && !ssa_achievement_progress(&a,SSA_ACH_PARTICIPATION));
    }
}
static void exclusions(void){
    SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(SSA_ACH_SOLO,1);
    observe(&a,&t,&s);s.eligible=0;++s.tick;s.kills[0]=1000;observe(&a,&t,&s);s.eligible=1;++s.tick;s.complete=1;observe(&a,&t,&s);CHECK(!a.unlocked);
    s=start(SSA_ACH_SOLO,2);observe(&a,&t,&s);s.tick=1;s.alive=0;observe(&a,&t,&s);
    ++s.tick;s.alive=1;observe(&a,&t,&s);s.tick=10801;s.complete=1;observe(&a,&t,&s);
    CHECK(!HAS(a,SSA_ACH_PAR_LEVELS) && !a.base_levels);
    s=start(SSA_ACH_COOP,3);observe(&a,&t,&s);s.tick=1;s.alive=0;s.complete=1;observe(&a,&t,&s);CHECK(!a.counters[SSA_ACH_LEGACY_LEVELS] && !a.counters[SSA_ACH_COOP_LEVELS]);
    /* Retry and world change baseline prior statistics; serial wrap is valid. */
    s=start(SSA_ACH_SOLO,4);s.kills[0]=UINT32_MAX;observe(&a,&t,&s);++s.tick;s.kills[0]=0;observe(&a,&t,&s);CHECK(a.counters[SSA_ACH_KILLS]==1);
    s.tick=0;s.kills[0]=800;observe(&a,&t,&s);CHECK(a.counters[SSA_ACH_KILLS]==1);
    ++s.tick;++s.kills[0];a.counters[SSA_ACH_KILLS]=UINT32_MAX;observe(&a,&t,&s);CHECK(a.counters[SSA_ACH_KILLS]==UINT32_MAX);
    SsaAchievements copy=a;s.players=17;++s.tick;CHECK(!ssa_achievements_observe(&a,&t,&s) && !memcmp(&a,&copy,sizeof a));
    CHECK(!ssa_achievement_at(SSA_ACH_COUNT) && !ssa_achievement_definition(SSA_ACH_ID_LIMIT) && !ssa_achievement_progress(NULL,0) && !ssa_achievement_count(NULL));
}
static void chapters_and_bosses(void){
    for(unsigned mode=SSA_ACH_SOLO;mode<=SSA_ACH_COOP;++mode)for(unsigned chapter=0;chapter<2;++chapter){
        SsaAchievements a={0};SsaAchievementTracker t={0};unsigned id=chapter?SSA_ACH_ROME:SSA_ACH_EGYPT,other=chapter?SSA_ACH_EGYPT:SSA_ACH_ROME;
        for(unsigned i=0;i<6;++i){SsaAchievementSample s=start(mode,i+1);s.map=chapter*6+i;s.base_campaign=1;observe(&a,&t,&s);
            s.tick=1;s.complete=1;observe(&a,&t,&s);CHECK(ssa_achievement_progress(&a,id)==i+1);
            CHECK(HAS(a,id)==(i==5) && !HAS(a,other) && !ssa_achievement_progress(&a,other));
            CHECK(!HAS(a,SSA_ACH_SPHINX) && !HAS(a,SSA_ACH_WOLFIATOR));}
        /* Replays do not advance the other chapter, and customs never advance either. */
        for(unsigned i=0;i<6;++i){SsaAchievementSample s=start(mode,i+7);s.map=(1-chapter)*6+i;observe(&a,&t,&s);s.tick=1;s.complete=1;observe(&a,&t,&s);}
        CHECK(!HAS(a,other) && !ssa_achievement_progress(&a,other));
        for(unsigned i=0;i<6;++i){SsaAchievementSample s=start(mode,i+13);s.map=chapter*6+5;s.base_campaign=1;observe(&a,&t,&s);s.tick=1;s.complete=1;observe(&a,&t,&s);}
        CHECK(ssa_achievement_progress(&a,id)==6 && !ssa_achievement_progress(&a,other));
    }
    for(unsigned mode=SSA_ACH_SOLO;mode<=SSA_ACH_DEATHMATCH;++mode)for(unsigned boss=0;boss<2;++boss){
        SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(mode,1);
        unsigned id=boss?SSA_ACH_WOLFIATOR:SSA_ACH_SPHINX,other=boss?SSA_ACH_SPHINX:SSA_ACH_WOLFIATOR;
        s.kills[10+boss]=7;observe(&a,&t,&s);CHECK(!HAS(a,id));
        ++s.tick;++s.kills[10+boss];observe(&a,&t,&s);CHECK(!HAS(a,id) && !HAS(a,other));
        CHECK(a.enemy_types==(mode!=SSA_ACH_DEATHMATCH?1u<<(10+boss):0) && a.counters[SSA_ACH_KILLS]==(mode!=SSA_ACH_DEATHMATCH));
        CHECK(!HAS(a,SSA_ACH_EGYPT) && !HAS(a,SSA_ACH_ROME));
    }
    /* Final-map-only and stale generic flags do not imply chapter/boss completion. */
    SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(SSA_ACH_SOLO,1);
    s.map=5;s.base_campaign=1;observe(&a,&t,&s);s.tick=1;s.complete=1;observe(&a,&t,&s);
    CHECK(ssa_achievement_progress(&a,SSA_ACH_EGYPT)==1 && !HAS(a,SSA_ACH_EGYPT));
    memset(&a,0,sizeof a);a.unlocked=(UINT64_C(1)<<4)|(UINT64_C(1)<<5)|(UINT64_C(1)<<22)|(UINT64_C(1)<<24);
    CHECK(!ssa_achievements_refresh(&a) && !ssa_achievement_count(&a));
    /* Masks from concurrent sessions combine without losing either achievement. */
    SsaAchievements b={0},committed={0};a.base_levels=0x01f;a.enemy_types=1u<<10;b.base_levels=0x020;b.enemy_types=1u<<11;
    ssa_achievements_merge(&a,&b,&committed);CHECK(HAS(a,SSA_ACH_EGYPT) && !HAS(a,SSA_ACH_ROME) && !HAS(a,SSA_ACH_SPHINX) && !HAS(a,SSA_ACH_WOLFIATOR) && a.enemy_types==0xc00);
}
static void par_times(void){
    const unsigned targets[12]={120,300,300,420,360,360,300,360,360,360,360,360};
    for(unsigned mode=SSA_ACH_SOLO;mode<=SSA_ACH_DEATHMATCH;++mode)
    for(unsigned map=0;map<12;++map)for(unsigned boundary=0;boundary<3;++boundary){
        SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(mode,1);
        s.base_campaign=1;s.map=map;s.par_seconds=targets[map];
        /* A late observer must use the entire map time, not its one observed tick. */
        s.tick=10000;s.elapsed=targets[map]*60-2;observe(&a,&t,&s);
        ++s.tick;s.elapsed=targets[map]*60-1+boundary;s.complete=1;observe(&a,&t,&s);
        CHECK(a.par_levels==((mode!=SSA_ACH_DEATHMATCH && !boundary)?1u<<map:0));
        CHECK(!HAS(a,SSA_ACH_PAR_LEVELS));
    }
    for(unsigned fault=0;fault<8;++fault){
        SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(SSA_ACH_SOLO,1);
        s.base_campaign=1;s.elapsed=1;
        if(fault==0)s.normal_or_higher=0;
        if(fault==1)s.eligible=0;
        if(fault==2)s.base_campaign=0;
        if(fault==3)s.map=12;
        if(fault==4)s.par_seconds=0;
        observe(&a,&t,&s);
        if(fault==5){s.normal_or_higher=0;observe(&a,&t,&s);} /* Paused difficulty change. */
        s.normal_or_higher=s.eligible=1;s.tick=1;s.complete=1;
        if(fault==6)s.alive=0;
        if(fault==7)s.normal_or_higher=0;
        observe(&a,&t,&s);CHECK(!a.par_levels && !HAS(a,SSA_ACH_PAR_LEVELS));
    }
    SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(SSA_ACH_SOLO,1);
    s.base_campaign=1;s.normal_or_higher=0;observe(&a,&t,&s);s.tick=100;observe(&a,&t,&s);
    s.tick=0;s.normal_or_higher=1;observe(&a,&t,&s); /* Retry clears attempt eligibility. */
    s.tick=1;s.elapsed=1;s.complete=1;observe(&a,&t,&s);CHECK(a.par_levels==1);
    for(unsigned map=0;map<12;++map){s=start(map%2,2+map);s.map=map;s.base_campaign=1;s.par_seconds=targets[map];observe(&a,&t,&s);
        /* Polling/rendering does not count toward the map's gameplay timer. */
        s.tick=UINT32_C(1000000);s.elapsed=targets[map]*60-1;s.complete=1;observe(&a,&t,&s);
        CHECK(ssa_achievement_progress(&a,SSA_ACH_PAR_LEVELS)==map+1 && HAS(a,SSA_ACH_PAR_LEVELS)==(map==11));}
    CHECK(a.par_levels==0xfff && (a.unlocked&(UINT64_C(1)<<32)));
    a.unlocked=UINT64_C(1)<<SSA_ACH_PAR_LEVELS;CHECK(ssa_achievement_count(&a)==1);
    SsaAchievements latest={0},local={0},committed={0};latest.par_levels=0x555;local.par_levels=0xaaa;
    ssa_achievements_merge(&latest,&local,&committed);CHECK(latest.par_levels==0xfff && HAS(latest,SSA_ACH_PAR_LEVELS));
}
static void fix_checksum(uint8_t p[64]){
    uint32_t n=2166136261u;for(unsigned i=0;i<60;++i)n=(n^p[i])*16777619u;
    for(unsigned i=0;i<4;++i)p[60+i]=(uint8_t)(n>>(8*i));
}
static void codec_versions(void){
    SsaAchievements a={0},b={0},before={0};uint8_t p[64];
    a.unlocked=UINT64_C(1)<<23;a.base_levels=0xfff;
    CHECK(ssa_achievements_encode(&a,p,sizeof p) && !memcmp(p,"SSACHV01",8));
    CHECK(ssa_achievements_decode(&b,p,sizeof p) && !b.par_levels);
    CHECK(!ssa_achievement_progress(&b,SSA_ACH_PAR_LEVELS));
    for(unsigned version=1;version<=3;++version){
        a.par_levels=version>=2?0x555:0;a.time_strike_blanks=version==3?9:0;CHECK(ssa_achievements_encode(&a,p,sizeof p));
        CHECK(p[7]=='0'+version);
        CHECK(ssa_achievements_decode(&b,p,sizeof p) && !memcmp(&a,&b,sizeof a));before=b;
        for(unsigned byte=version==1?48:version==2?52:56;byte<60;++byte){
            p[byte]=1;fix_checksum(p);CHECK(!ssa_achievements_decode(&b,p,sizeof p) && !memcmp(&before,&b,sizeof b));p[byte]=0;}
        p[12]=version==1?1:0;if(version>1)p[8+SSA_ACH_ID_LIMIT/8]=(uint8_t)(1u<<(SSA_ACH_ID_LIMIT%8));fix_checksum(p);CHECK(!ssa_achievements_decode(&b,p,sizeof p) && !memcmp(&before,&b,sizeof b));
    }
    a.par_levels=4096;CHECK(!ssa_achievements_encode(&a,p,sizeof p));a.par_levels=1;
    CHECK(ssa_achievements_encode(&a,p,sizeof p));p[49]=0x10;fix_checksum(p);
    CHECK(!ssa_achievements_decode(&b,p,sizeof p) && !memcmp(&before,&b,sizeof b));
    CHECK(ssa_achievements_encode(&a,p,sizeof p));p[51]=1;fix_checksum(p);
    CHECK(!ssa_achievements_decode(&b,p,sizeof p) && !memcmp(&before,&b,sizeof b));
}
static void codec(void){
    SsaAchievements a={0},b={0},committed={0};uint8_t bytes[SSA_ACH_BYTES+1];
    a.unlocked=(UINT64_C(1)<<SSA_ACH_ID_LIMIT)-1;a.base_levels=a.enemy_types=a.par_levels=4095;
    a.time_strike_blanks=UINT32_MAX;
    for(unsigned i=0;i<SSA_ACH_COUNTERS;++i)a.counters[i]=UINT32_MAX-i;
    CHECK(ssa_achievements_encode(&a,bytes,sizeof bytes));CHECK(ssa_achievements_decode(&b,bytes,SSA_ACH_BYTES) && !memcmp(&a,&b,sizeof a));
    for(unsigned size=0;size<SSA_ACH_BYTES;++size){CHECK(!ssa_achievements_decode(&b,bytes,size));CHECK(!memcmp(&a,&b,sizeof a));}
    CHECK(!ssa_achievements_decode(&b,bytes,sizeof bytes));
    for(unsigned bit=0;bit<SSA_ACH_BYTES*8;++bit){bytes[bit/8]^=1u<<(bit%8);CHECK(!ssa_achievements_decode(&b,bytes,SSA_ACH_BYTES));CHECK(!memcmp(&a,&b,sizeof a));bytes[bit/8]^=1u<<(bit%8);}
    a.base_levels=4096;CHECK(!ssa_achievements_encode(&a,bytes,sizeof bytes));a.base_levels=0;a.unlocked=UINT64_C(1)<<SSA_ACH_ID_LIMIT;CHECK(!ssa_achievements_encode(&a,bytes,sizeof bytes));
    memset(&a,0,sizeof a);memset(&b,0,sizeof b);a.counters[SSA_ACH_KILLS]=70;b.counters[SSA_ACH_KILLS]=40;
    ssa_achievements_merge(&a,&b,&committed);CHECK(a.counters[SSA_ACH_KILLS]==110 && !a.unlocked);
    committed=b;b.counters[SSA_ACH_KILLS]=50;ssa_achievements_merge(&a,&b,&committed);CHECK(a.counters[SSA_ACH_KILLS]==120);
    a.counters[SSA_ACH_KILLS]=UINT32_MAX;ssa_achievements_merge(&a,&b,&committed);CHECK(a.counters[SSA_ACH_KILLS]==UINT32_MAX);
}
static void legacy_profile(void){
    /* Frozen SSACHV01 fixture from the original 28-award layout. */
    static const uint8_t legacy[64]={0x53,0x53,0x41,0x43,0x48,0x56,0x30,0x31,0xff,0xff,0xff,0x0f,0x00,0x00,0x00,0x00,0xe8,0x03,0x00,0x00,0x10,0x27,0x00,0x00,0x19,0x00,0x00,0x00,0x0c,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x32,0x00,0x00,0x00,0x0a,0x00,0x00,0x00,0xff,0x0f,0xff,0x0f,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xe6,0x03,0x3b,0xa4};
    SsaAchievements a={0};uint8_t encoded[64];CHECK(ssa_achievements_decode(&a,legacy,sizeof legacy));
    CHECK(ssa_achievement_count(&a)==8 && a.counters[SSA_ACH_LEGACY_SHOTS]==10000 && a.counters[SSA_ACH_LEGACY_DEATHS]==25);
    CHECK(ssa_achievements_encode(&a,encoded,sizeof encoded) && !memcmp(encoded,legacy,sizeof legacy));
    uint64_t new_bits=(UINT64_C(1)<<SSA_ACH_EGYPT)|(UINT64_C(1)<<SSA_ACH_ROME);
    CHECK(ssa_achievements_refresh(&a)==new_bits && ssa_achievement_count(&a)==10 && !a.par_levels && !HAS(a,SSA_ACH_PAR_LEVELS));
    CHECK(!ssa_achievements_refresh(&a));
    a.unlocked&=~ssa_achievement_mask();CHECK(!ssa_achievement_count(&a));
    a.unlocked|=ssa_achievement_mask(); /* Restore the internally consistent saved profile before observing. */
    SsaAchievements before=a;SsaAchievementTracker t={0};SsaAchievementSample sample=start(SSA_ACH_SOLO,1);
    observe(&a,&t,&sample);++sample.tick;observe(&a,&t,&sample);
    CHECK(a.counters[SSA_ACH_LEGACY_SHOTS]==before.counters[SSA_ACH_LEGACY_SHOTS] && a.counters[SSA_ACH_LEGACY_DEATHS]==before.counters[SSA_ACH_LEGACY_DEATHS]);
    CHECK((a.unlocked&~ssa_achievement_mask())==(before.unlocked&~ssa_achievement_mask()));
}
static void barrier_edges(void){
    /* Ordered courtyard -> side steps -> first arrival on the switch side.
     * These routes use the 64-unit steps, not a 128-unit central-block check. */
    for(unsigned mode=SSA_ACH_SOLO;mode<=SSA_ACH_DEATHMATCH;++mode)
    for(unsigned side=0;side<2;++side)for(unsigned variant=0;variant<14;++variant){
        SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(mode,1);
        s.map=1;s.base_campaign=s.position_valid=s.barrier_raised=1;
        s.sector=8;s.x=(side?240:-240)*65536;s.y=710*65536;s.z=64*65536;
        if(variant==3)s.sector=74; /* Reached switch side before approaching. */
        if(variant==4)s.sector=side?70:69; /* No courtyard observation. */
        if(variant==9)s.base_campaign=0;
        observe(&a,&t,&s);
        if(variant==3){++s.tick;s.sector=8;observe(&a,&t,&s);}
        ++s.tick;s.sector=variant==5?73:side?70:69;s.y=700*65536;observe(&a,&t,&s);
        ++s.tick;
        if(variant==1)s.sector=73; /* Central block is permitted, never required. */
        if(variant==2)s.sector=side?72:71; /* Interior of the same side structure. */
        if(variant==6)s.sector=66; /* Unrelated normal-route corridor cancels. */
        if(variant==7)s.barrier_raised=0;
        if(variant==8)++s.tick;
        if(variant==10)s.alive=0;
        if(variant==11)s.position_valid=0;
        if(variant==12)s.sector=8; /* Retreat requires another side-step entry. */
        if(variant==13)s.x+=200*65536;
        observe(&a,&t,&s);
        s.alive=s.position_valid=s.barrier_raised=1;
        /* Reach the far boundary in ordinary bounded, consecutive samples. */
        while(s.y>460*65536){++s.tick;s.y-=20*65536;observe(&a,&t,&s);}
        ++s.tick;s.sector=74;s.y=448*65536;observe(&a,&t,&s);
        CHECK(HAS(a,SSA_ACH_BARRIER)==(mode!=SSA_ACH_DEATHMATCH && variant<3));
        CHECK(t.barrier_seen==(mode!=SSA_ACH_DEATHMATCH && variant!=9));
        /* Even a later valid forward trip cannot rearm after the first 74. */
        a.unlocked=0;++s.tick;s.sector=8;observe(&a,&t,&s);++s.tick;s.sector=side?70:69;observe(&a,&t,&s);
        ++s.tick;s.sector=74;observe(&a,&t,&s);CHECK(!HAS(a,SSA_ACH_BARRIER));
        if(mode!=SSA_ACH_DEATHMATCH && variant!=9){
            ++s.generation;s.tick=0;s.sector=8;observe(&a,&t,&s);CHECK(!t.barrier_seen);
            ++s.tick;s.sector=side?70:69;observe(&a,&t,&s);++s.tick;s.sector=74;observe(&a,&t,&s);
            CHECK(HAS(a,SSA_ACH_BARRIER));
        }
    }
}
static void slave_sequence(void){
    for(unsigned mode=SSA_ACH_SOLO;mode<=SSA_ACH_DEATHMATCH;++mode)
    for(unsigned variant=0;variant<22;++variant){
        SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(mode,1);
        s.map=3;s.base_campaign=s.position_valid=1;s.sector=49;
        s.x=1024*65536;s.y=-520*65536;s.z=480*65536;
        if(variant==4)s.sector=47; /* A prior visit does not veto a later ordered trip. */
        if(variant==5)s.sector=66; /* Loading on the lip is not entering it. */
        if(variant==6)s.base_campaign=0;
        if(variant==7)s.eligible=0;
        observe(&a,&t,&s);
        ++s.tick;s.sector=66;s.y=-530*65536;
        if(variant==8)++s.tick;
        if(variant==9)s.x+=200*65536;
        if(variant==10)s.alive=0;
        if(variant==11)s.position_valid=0;
        if(variant==12)s.sector=49; /* Destination without first entering the lip. */
        if(variant==13)--s.tick; /* A same-tick position update is not an entry. */
        observe(&a,&t,&s);
        s.alive=s.position_valid=1;
        ++s.tick;observe(&a,&t,&s); /* Remaining in66 cannot rearm a rejected entry. */
        if(variant==14)++s.generation;
        if(variant==15)s.tick=0;
        if(variant==16)s.map=2;
        if(variant==17)s.alive=0;
        if(variant==18)s.position_valid=0;
        if(variant==19)++s.tick;
        if(variant==20)s.x+=200*65536;
        ++s.tick;observe(&a,&t,&s);
        s.alive=s.position_valid=1;s.map=3;
        /* Both the outer strip and sectors beside it may be crossed in order. */
        if(variant!=3){++s.tick;s.sector=49;s.y=-510*65536;observe(&a,&t,&s);}
        if(variant==1 || variant==2){++s.tick;s.sector=variant==1?50:48;observe(&a,&t,&s);}
        ++s.tick;s.sector=variant==21?49:47;s.y=-500*65536;
        if(variant==2){s.z=160*65536;s.vz=-65536;}
        observe(&a,&t,&s);
        CHECK(HAS(a,SSA_ACH_SOFTLOCK)==(mode!=SSA_ACH_DEATHMATCH && variant<5));
        CHECK(!t.barrier_seen); /* Herkat's first-destination latch is map-specific. */
    }
}
static void time_strike_count(void){
    for(unsigned mode=SSA_ACH_SOLO;mode<=SSA_ACH_DEATHMATCH;++mode){
        SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(mode,1);
        observe(&a,&t,&s);CHECK(!ssa_achievements_event(&a,SSA_ACH_BLANK));
        for(unsigned shot=1;shot<=10;++shot){
            ++s.tick;s.strike_firing=s.strike_empty=1;observe(&a,&t,&s);
            CHECK(a.time_strike_blanks==shot && ssa_achievement_progress(&a,SSA_ACH_BLANK)==shot);
            CHECK(HAS(a,SSA_ACH_BLANK)==(shot==10) && ssa_achievement_concealed(&a,SSA_ACH_BLANK)==(shot<10));
            for(unsigned held=0;held<4;++held){++s.tick;s.strike_empty=held&1;observe(&a,&t,&s);CHECK(a.time_strike_blanks==shot);}
            ++s.tick;s.strike_firing=0;observe(&a,&t,&s);
            uint8_t bytes[64];SsaAchievements loaded={0};CHECK(ssa_achievements_encode(&a,bytes,sizeof bytes) && !memcmp(bytes,"SSACHV03",8));
            CHECK(ssa_achievements_decode(&loaded,bytes,sizeof bytes) && !memcmp(&loaded,&a,sizeof a));a=loaded;
            if(shot==5){++s.generation;s.tick=0;observe(&a,&t,&s);CHECK(a.time_strike_blanks==5);} /* New session retains progress. */
        }
        ++s.tick;s.strike_firing=1;s.strike_empty=0;observe(&a,&t,&s);CHECK(a.time_strike_blanks==10); /* A targeted shot does not count. */
        ++s.tick;s.strike_firing=0;observe(&a,&t,&s);a.time_strike_blanks=UINT32_MAX;
        ++s.tick;s.strike_firing=s.strike_empty=1;observe(&a,&t,&s);CHECK(a.time_strike_blanks==UINT32_MAX && ssa_achievement_progress(&a,SSA_ACH_BLANK)==10);
        for(unsigned fault=0;fault<6;++fault){
            memset(&a,0,sizeof a);memset(&t,0,sizeof t);s=start(mode,1);
            if(fault==0)s.strike_firing=s.strike_empty=1; /* Baseline mid-animation. */
            observe(&a,&t,&s);if(fault!=5)++s.tick;s.strike_firing=s.strike_empty=1;
            if(fault==1)s.strike_empty=0;if(fault==2)s.strike_firing=0;if(fault==3)s.alive=0;if(fault==4)s.eligible=0;
            observe(&a,&t,&s);CHECK(!a.time_strike_blanks && !HAS(a,SSA_ACH_BLANK));
        }
    }
    /* Old unlocks remain earned, without reinterpreting retired shot statistics. */
    SsaAchievements a={0},loaded={0};uint8_t bytes[64],same[64];
    a.unlocked=UINT64_C(1)<<SSA_ACH_BLANK;a.counters[SSA_ACH_LEGACY_SHOTS]=12345;
    CHECK(ssa_achievements_encode(&a,bytes,sizeof bytes) && !memcmp(bytes,"SSACHV02",8));
    CHECK(ssa_achievements_decode(&loaded,bytes,sizeof bytes) && !loaded.time_strike_blanks && ssa_achievement_progress(&loaded,SSA_ACH_BLANK)==10);
    CHECK(ssa_achievements_encode(&loaded,same,sizeof same) && !memcmp(bytes,same,sizeof same));
    loaded.unlocked=0;CHECK(!ssa_achievement_progress(&loaded,SSA_ACH_BLANK) && !ssa_achievements_refresh(&loaded));
    SsaAchievements local={0},committed={0};memset(&a,0,sizeof a);a.time_strike_blanks=8;local.time_strike_blanks=3;committed.time_strike_blanks=1;
    ssa_achievements_merge(&a,&local,&committed);CHECK(a.time_strike_blanks==10 && HAS(a,SSA_ACH_BLANK));
    committed=local;ssa_achievements_merge(&a,&local,&committed);CHECK(a.time_strike_blanks==10);
    local.time_strike_blanks=1;ssa_achievements_merge(&a,&local,&committed);CHECK(a.time_strike_blanks==10);
    a.time_strike_blanks=UINT32_MAX;local.time_strike_blanks=5;ssa_achievements_merge(&a,&local,&committed);CHECK(a.time_strike_blanks==UINT32_MAX);
}
static void hidden_events(void){
    SsaAchievements a={0};uint8_t data[64];SsaAchievementTracker t={0};SsaAchievementSample s=start(SSA_ACH_SOLO,1);
    unsigned count=0;for(unsigned row=0;row<SSA_ACH_COUNT;++row){const SsaAchievementDefinition *d=ssa_achievement_at(row);
        if(d->hidden){++count;CHECK(ssa_achievement_concealed(&a,d->id));}}
    CHECK(count==10 && SSA_ACH_COUNT==24);
    for(unsigned mode=0;mode<3;++mode)for(unsigned scenario=0;scenario<5;++scenario){
        SsaAchievements profile={0},reloaded={0};SsaAchievementTracker tracker={0};
        SsaAchievementSample sample=start(mode,1);sample.rocket_crabs=3;
        observe(&profile,&tracker,&sample);CHECK(!profile.unlocked);
        ++sample.tick;++sample.kills[8]; /* Other weapons give no rocket credit. */
        observe(&profile,&tracker,&sample);CHECK(!profile.unlocked);
        ++sample.tick;++sample.rocket_crabs;
        if(scenario==1)sample.eligible=0;
        if(scenario==2)++sample.generation;
        if(scenario==3)++sample.map;
        if(scenario==4)sample.alive=0; /* Trading lives with a rocket still counts. */
        observe(&profile,&tracker,&sample);
        unsigned earned=mode!=SSA_ACH_DEATHMATCH && (scenario==0 || scenario==4);
        CHECK(HAS(profile,SSA_ACH_ROCKET_CRAB)==earned);
        CHECK(ssa_achievement_concealed(&profile,SSA_ACH_ROCKET_CRAB)==!earned);
        CHECK(ssa_achievement_progress(&profile,SSA_ACH_ROCKET_CRAB)==earned);
        if(earned){
            ++sample.tick;++sample.rocket_crabs;CHECK(!ssa_achievements_observe(&profile,&tracker,&sample));
            CHECK(ssa_achievements_encode(&profile,data,sizeof data) && !memcmp(data,"SSACHV04",8));
            CHECK(ssa_achievements_decode(&reloaded,data,sizeof data) && HAS(reloaded,SSA_ACH_ROCKET_CRAB));
        }
    }
    CHECK(ssa_achievements_event(&a,SSA_ACH_XM)==(UINT64_C(1)<<SSA_ACH_XM));
    CHECK(!ssa_achievements_event(&a,SSA_ACH_XM) && !ssa_achievement_concealed(&a,SSA_ACH_XM));
    CHECK(!ssa_achievements_event(&a,SSA_ACH_THOUSAND));
    CHECK(ssa_achievements_encode(&a,data,sizeof data) && !memcmp(data,"SSACHV02",8));
    SsaAchievements copy={0};CHECK(ssa_achievements_decode(&copy,data,sizeof data) && copy.unlocked==a.unlocked);
    for(unsigned mode=0;mode<3;++mode)for(unsigned blocked=0;blocked<4;++blocked){
        memset(&a,0,sizeof a);memset(&t,0,sizeof t);s=start(mode,1);s.boss_infections=100;
        observe(&a,&t,&s);CHECK(!a.unlocked);++s.tick;
        s.strike_firing=blocked!=1;s.strike_empty=blocked!=2;s.eligible=blocked!=3;
        ++s.boss_infections;observe(&a,&t,&s);
        CHECK(a.time_strike_blanks==!blocked && !HAS(a,SSA_ACH_BLANK));
        CHECK(HAS(a,SSA_ACH_BOSS_PRION)==(mode!=SSA_ACH_DEATHMATCH && blocked!=3));
        CHECK(!HAS(a,SSA_ACH_WEREBULL_PRION));
    }
    for(unsigned mode=0;mode<3;++mode)for(unsigned blocked=0;blocked<4;++blocked){
        memset(&a,0,sizeof a);memset(&t,0,sizeof t);s=start(mode,1);s.werebull_infections=5;
        observe(&a,&t,&s);CHECK(!a.unlocked);
        ++s.tick;++s.werebull_infections;s.alive=blocked!=1;s.eligible=blocked!=2;
        if(blocked==3)++s.generation;
        observe(&a,&t,&s);
        unsigned earned=mode!=SSA_ACH_DEATHMATCH && !blocked;
        CHECK(HAS(a,SSA_ACH_WEREBULL_PRION)==earned && ssa_achievement_count(&a)==earned);
        CHECK(ssa_achievement_concealed(&a,SSA_ACH_WEREBULL_PRION)==!earned);
        ++s.tick;s.alive=1;observe(&a,&t,&s);CHECK(HAS(a,SSA_ACH_WEREBULL_PRION)==earned);
        if(earned){
            ++s.tick;++s.werebull_infections;CHECK(!ssa_achievements_observe(&a,&t,&s));
            CHECK(ssa_achievements_encode(&a,data,sizeof data) && !memcmp(data,"SSACHV04",8));
            CHECK(ssa_achievements_decode(&copy,data,sizeof data) && copy.unlocked==a.unlocked);
        }
    }
    for(unsigned level=0;level<2;++level)for(unsigned deny=0;deny<8;++deny){
        memset(&a,0,sizeof a);memset(&t,0,sizeof t);s=start(deny==5?SSA_ACH_DEATHMATCH:SSA_ACH_COOP,1);
        s.map=level?3:1;s.base_campaign=deny!=1;s.position_valid=1;s.barrier_raised=deny!=2;s.alive=deny!=3;
        s.x=(level?1024:0)*65536;s.y=(level?-650:710)*65536;s.z=(level?475:120)*65536;s.vz=2*65536;s.sector=level?49:8;
        if(deny==7){s.sector=level?47:74;s.y=(level?-630:448)*65536;}
        observe(&a,&t,&s);s.tick+=deny==4?2:1;s.y=(level?-620:690)*65536;s.z=(level?485:64)*65536;s.sector=level?66:69;
        if(deny==6)s.x+=200*65536;
        observe(&a,&t,&s);
        for(unsigned n=0;n<(level?16:20);++n){++s.tick;s.y-=level?-20*65536:20*65536;
            if(level){s.sector=s.y< -512*65536?66:s.y< -320*65536?49:47;if(s.sector==47)s.z=410*65536;}
            else s.sector=s.y<=448*65536?74:69;
            observe(&a,&t,&s);}
        CHECK(HAS(a,level?SSA_ACH_SOFTLOCK:SSA_ACH_BARRIER)==(!deny || (level && (deny==2 || deny==7))));
    }
}

#include "achievement_expansion_cases.inc"
int main(void){expansion_rules();notification_queue();campaign_kills();retired_bosses();retired_session_awards();time_strike_count();slave_sequence();barrier_edges();hidden_events();rules();retired_first_kill();exclusions();chapters_and_bosses();par_times();codec();codec_versions();legacy_profile();printf("PASS achievements: %u checks; FIFO notification queue, %u awards, personal campaign kills, retired boss and session awards, ten hidden events, exact par boundaries, exclusions, counters, merge and four profile versions\n",checks,SSA_ACH_COUNT);return 0;}
