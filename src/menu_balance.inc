static unsigned difficulty_count(const SsaMenu *m){
    if(!m->settings.alternate_balance)return 3;
    unsigned unlocked=m->mental_unlocked;
    if(m->custom_difficulty)unlocked=m->mods && m->custom_campaign<m->mods->campaign_count && m->mods->campaigns[m->custom_campaign].mental_unlocked;
    return unlocked?6:5;
}
/* Keep all six large-font choices inside the screen below the logo. */
static int classic_difficulty_spacing(const SsaMenu *m){return difficulty_count(m)>5?14:16;}
static unsigned coop_difficulty_count(const SsaMenu *m){
    if(!(m->coop.rules&SSA_COOP_ALTERNATE_BALANCE))return 3;
    return m->coop_catalog && m->coop.campaign<m->coop_catalog->count && m->coop_catalog->campaigns[m->coop.campaign].mental_unlocked?6:5;
}
static int difficulty_blink(const SsaMenu *m,unsigned d){return d!=SSA_DIFFICULTY_MENTAL || !(m->draw_counter&32);}
static const char *difficulty_text(const SsaMenu *m,unsigned d){
    static const char *names[3][6]={
        {"Tourist","Easy","Normal","Hard","Serious","Mental"},
        {"Tourist","Leicht","Normal","Schwer","Serious","Mental"},
        {"Touriste","Facile","Normal","Difficile","Serious","Mental"}};
    return names[m->language<3?m->language:0][d<6?d:2];
}
