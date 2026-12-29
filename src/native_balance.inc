/* SE1 player policy shared by solo and checked co-op. No wall/render clock. */
int ssa_native_game_balance(SsaNativeGame *g,unsigned revision,unsigned difficulty,unsigned fresh){
    if(!g || revision>SSA_ENEMY_BALANCE_SE1 || difficulty>=ssa_balance_count(revision) || fresh>1)return -1;
    if(g->arena_mode)revision=0;
    g->damage.alternate_balance=revision;g->damage.balance_difficulty=difficulty;
    g->actor_runtime.fast_boss_prion=ssa_balance_boss_prion_active(revision);
    if(!ssa_balance_blast(revision)){
        for(unsigned i=0;i<g->player_count;++i)g->players[i].entity.blast_x=g->players[i].entity.blast_y=0;
        for(unsigned i=0;i<100;++i)g->spawn.actors[i].entity.blast_x=g->spawn.actors[i].entity.blast_y=0;
    }
    g->damage.difficulty=(uint8_t)ssa_balance_base(revision,difficulty);g->balance_configured=1;
    if(ssa_inventory_rules_load(&g->inventory_rules,g->rom,g->rom_size)!=0)return -1;
    unsigned factor=ssa_balance_ammo(revision,difficulty);
    if(ssa_balance_classic(revision))for(unsigned j=0;j<10;++j){unsigned cap=g->inventory_rules.ammo_capacity[j]*factor;
        g->inventory_rules.ammo_capacity[j]=(uint16_t)(cap>999?999:cap);}
    if(fresh && ssa_balance_classic(revision))for(unsigned i=0;i<g->player_count;++i){
        SsaPlayerSpawn *p=&g->players[i];p->inventory.health=p->entity_health=(int16_t)ssa_balance_health(revision,difficulty);
        for(unsigned j=0;j<10;++j){unsigned amount=(unsigned)p->inventory.ammo[j]*factor,cap=g->inventory_rules.ammo_capacity[j];
            p->inventory.ammo[j]=(int16_t)(amount>cap?cap:amount);}
        g->balance_regen[i]=0;
    }
    return 1;
}
void ssa_native_game_balance_tick(SsaNativeGame *g,unsigned ticks){
    if(!g || g->arena_mode || !ssa_balance_classic(g->damage.alternate_balance) ||
       g->damage.balance_difficulty!=SSA_DIFFICULTY_TOURIST || (g->frame_game.flags&1))return;
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerSpawn *p=&g->players[i];
        if(p->inventory.health<=0 || p->inventory.health>=200){g->balance_regen[i]=0;continue;}
        uint64_t elapsed=(uint64_t)g->balance_regen[i]+ticks;
        unsigned health=p->inventory.health+(unsigned)(elapsed/60);
        p->inventory.health=p->entity_health=(int16_t)(health>200?200:health);
        g->balance_regen[i]=(uint8_t)(health>=200?0:elapsed%60);
    }
}
