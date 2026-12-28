static void expansion_rules(void){
    for(unsigned mode=0;mode<3;++mode)for(unsigned eligible=0;eligible<2;++eligible){
        SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(mode,1);
        s.eligible=eligible;s.prion_kills=s.chainsaw_bosses=s.strike_kamikazes=s.cannon_gunrillas=50;
        observe(&a,&t,&s);CHECK(!a.unlocked && !a.cannon_gunrillas);
        ++s.tick;++s.prion_kills;++s.chainsaw_bosses;++s.strike_kamikazes;s.cannon_gunrillas+=9;
        observe(&a,&t,&s);unsigned ok=mode==SSA_ACH_SOLO && eligible;
        CHECK(HAS(a,SSA_ACH_PRION_KILL)==ok && HAS(a,SSA_ACH_CHAINSAW_BOSS)==ok && HAS(a,SSA_ACH_WASTE_TIME)==ok);
        CHECK(a.cannon_gunrillas==(ok?9:0) && !HAS(a,SSA_ACH_CANNON_GUNRILLAS));
        ++s.tick;++s.cannon_gunrillas;observe(&a,&t,&s);CHECK(HAS(a,SSA_ACH_CANNON_GUNRILLAS)==ok);
    }
    /* Completion must remain Mental for the full observed attempt. */
    for(unsigned mode=0;mode<3;++mode)for(unsigned deny=0;deny<5;++deny){
        SsaAchievements a={0};SsaAchievementTracker t={0};
        for(unsigned map=0;map<12;++map){SsaAchievementSample s=start(mode,map+1);
            s.map=map;s.base_campaign=deny!=1;s.mental_difficulty=deny!=2;
            observe(&a,&t,&s);++s.tick;s.mental_difficulty=deny!=3;observe(&a,&t,&s);
            ++s.tick;s.mental_difficulty=1;s.eligible=deny!=4;s.complete=1;observe(&a,&t,&s);
            CHECK(ssa_achievement_shirtless_unlocked(&a)==(mode!=SSA_ACH_DEATHMATCH && !deny && map==11));
        }
    }
    for(unsigned mode=0;mode<3;++mode)for(unsigned deny=0;deny<10;++deny){
        SsaAchievements a={0};SsaAchievementTracker t={0};SsaAchievementSample s=start(mode,1);
        s.map=1;s.base_campaign=deny!=1;s.position_valid=1;s.sector=deny==2?28:29;s.tommy_wall_open=deny==3;
        observe(&a,&t,&s);++s.tick;s.sector=28;s.tommy_wall_open=deny==4;
        if(deny==5)s.x+=100*65536;observe(&a,&t,&s);
        ++s.tick;s.sector=30;s.alive=deny!=6;s.tommy_wall_open=deny==7;observe(&a,&t,&s);
        ++s.tick;s.sector=77;s.alive=1;s.tommy_wall_open=deny==8;s.tommygun_pickups=deny!=9;observe(&a,&t,&s);
        CHECK(HAS(a,SSA_ACH_TOMMY_WINDOW)==(mode!=SSA_ACH_DEATHMATCH && !deny));
    }
    SsaAchievements a={0},b={0},committed={0},decoded={0};uint8_t bytes[64];
    a.cannon_gunrillas=9;a.mental_levels=0x555;a.time_strike_blanks=7;
    CHECK(ssa_achievements_encode(&a,bytes,64) && !memcmp(bytes,"SSACHV04",8));
    CHECK(ssa_achievements_decode(&decoded,bytes,64) && !memcmp(&a,&decoded,sizeof a));
    committed=a;b=a;b.cannon_gunrillas=10;b.mental_levels=0xfff;
    ssa_achievements_merge(&a,&b,&committed);CHECK(a.cannon_gunrillas==10 && HAS(a,SSA_ACH_CANNON_GUNRILLAS) && ssa_achievement_shirtless_unlocked(&a));
    committed=b;b.cannon_gunrillas=65535;ssa_achievements_merge(&a,&b,&committed);CHECK(a.cannon_gunrillas==65535);
    ssa_achievements_merge(&a,&b,&committed);CHECK(a.cannon_gunrillas==65535);
    a.mental_levels=4096;CHECK(!ssa_achievements_encode(&a,bytes,64));
    /* V1/2/3 must still reject new-ID bits, even with a valid checksum. */
    a=(SsaAchievements){0};a.unlocked=UINT64_C(1)<<SSA_ACH_SHIRTLESS;
    CHECK(ssa_achievements_encode(&a,bytes,64) && bytes[7]=='4');
    for(unsigned version=1;version<=3;++version){bytes[7]=(uint8_t)('0'+version);uint32_t hash=2166136261u;
        for(unsigned i=0;i<60;++i)hash=(hash^bytes[i])*16777619u;
        for(unsigned i=0;i<4;++i)bytes[60+i]=(uint8_t)(hash>>(8*i));CHECK(!ssa_achievements_decode(&decoded,bytes,64));}
}
