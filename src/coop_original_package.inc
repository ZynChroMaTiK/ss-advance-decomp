/* A local descriptor, not a map conversion or an asset transfer. All peers run
 * the same admitted ROM. Old authored package formats retain their meanings. */
static int original_load(SsaCoopPreview *out,const uint8_t *p,size_t size,const SsaLoadControl *control){
    unsigned balance_version=!memcmp(p,"SSACOR20",8)?SSA_ENEMY_BALANCE_SE1:!memcmp(p,"SSACOR19",8)?SSA_ENEMY_BALANCE_SE1_FAST_PRION_OLD:!memcmp(p,"SSACOR18",8)?SSA_ENEMY_BALANCE_SE1_SLOW_PRION_OLD:!memcmp(p,"SSACOR17",8)?SSA_ENEMY_BALANCE_SE1_ACTIVE_PRION_OLD:!memcmp(p,"SSACOR13",8)?SSA_ENEMY_BALANCE_SE1_PRION_OLD:!memcmp(p,"SSACOR12",8)?SSA_ENEMY_BALANCE_SE1_TUNED_OLD:!memcmp(p,"SSACOR11",8)?SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD:!memcmp(p,"SSACOR10",8)?SSA_ENEMY_BALANCE_SE1_SHOTGUN_OLD:!memcmp(p,"SSACOR09",8)?SSA_ENEMY_BALANCE_SE1_IMPACT_OLD:!memcmp(p,"SSACOR08",8)?SSA_ENEMY_BALANCE_SE1_WEREBULL_OLD:!memcmp(p,"SSACOR07",8)?SSA_ENEMY_BALANCE_SE1_CHAIN_OLD:!memcmp(p,"SSACOR06",8)?SSA_ENEMY_BALANCE_SE1_SIZE_OLD:!memcmp(p,"SSACOR05",8)?SSA_ENEMY_BALANCE_SE1_BLAST_OLD:!memcmp(p,"SSACOR04",8)?SSA_ENEMY_BALANCE_SE1_OLD:!memcmp(p,"SSACOR03",8)?SSA_ENEMY_BALANCE_LEGACY:0;
    unsigned rescue=!memcmp(p,"SSACOR16",8)?3:!memcmp(p,"SSACOR15",8)?2:!memcmp(p,"SSACOR14",8);
    unsigned players=u16(p+8),start=u16(p+10),packed=u32(p+12),explicit_difficulty=rescue?packed>>31:balance_version || !memcmp(p,"SSACOR02",8);
    if(rescue){balance_version=(packed>>24)&127;
        if(balance_version>SSA_ENEMY_BALANCE_SE1 || (!explicit_difficulty && ((packed>>16)&255)) ||
           (balance_version && (!(packed&SSA_COOP_ALTERNATE_BALANCE) || !explicit_difficulty)) ||
           (!balance_version && (packed&SSA_COOP_ALTERNATE_BALANCE)))return -1;}
    unsigned rules=(explicit_difficulty || rescue)?packed&65535:packed;
    unsigned difficulty=explicit_difficulty?(rescue?(packed>>16)&255:packed>>16):1;
    if(players<1 || players>16 || start>=12 || (rules&~(balance_version?SSA_COOP_RULES_ALL:SSA_ARENA_RULES_ALL)) || difficulty>=ssa_balance_count((rules&SSA_COOP_ALTERNATE_BALANCE)?balance_version:0) || size!=48+12*players*8)return -1;
    SsaCoopPreview *c=calloc(1,sizeof *c);if(!c)return -1;
    for(unsigned map=0;map<12;++map)for(unsigned slot=0;slot<players;++slot){
        const uint8_t *row=p+48+(map*players+slot)*8;SsaSpawnMarker *s=&c->starts[map][slot];
        if(u16(row+4)>255 || u16(row+6))goto fail;
        s->x=(int16_t)s16(row);s->y=(int16_t)s16(row+2);s->heading=(uint16_t)u16(row+4);
        for(unsigned j=0;j<slot;++j){int64_t x=(int)s->x-c->starts[map][j].x,y=(int)s->y-c->starts[map][j].y;
            if(x*x+y*y<96*96)goto fail;}
    }
    c->campaign.storage=malloc(size);if(!c->campaign.storage || !ssa_load_continue(control))goto fail;
    memcpy(c->campaign.storage,p,size);c->campaign.size=size;c->campaign.count=12;c->campaign.inventory_carry=1;
    memcpy(c->campaign.title,"Serious Sam Advance",19);
    c->original=1;c->original_rescue=rescue;c->loaded=1;c->player_count=players;c->start_map=start;c->rules=rules;c->rules_set=1;
    c->balance_revision=(rules&SSA_COOP_ALTERNATE_BALANCE)?balance_version:0;
    c->difficulty=difficulty;c->difficulty_set=explicit_difficulty;
    memcpy(c->launch_hashes[0],p+16,32);ssa_preview_sha256(p,size,c->identity);
    *out=*c;free(c);return 1;
fail:ssa_coop_preview_free(c);free(c);return -1;
}
static int original_launch(const SsaCoopPreview *c,unsigned start,unsigned rules,unsigned difficulty,unsigned explicit_difficulty,unsigned roster,unsigned revision,uint8_t *identity,uint8_t **out,size_t *size){
    if(!c || c->original!=1 || !c->loaded || c->player_count<1 || c->player_count>16 || start>=12 ||
       (rules&~SSA_COOP_RULES_ALL) || difficulty>5 || explicit_difficulty>1 || !identity || (!!out!=!!size) || (out && *out))return -1;
    if(revision>SSA_ENEMY_BALANCE_SE1)return -1;
    unsigned balance=(rules&SSA_COOP_ALTERNATE_BALANCE)?(revision?revision:SSA_ENEMY_BALANCE_SE1):0;
    if(difficulty>=ssa_balance_count(balance))return -1;
    if(balance)explicit_difficulty=1;
    if(!roster)roster=(1u<<c->player_count)-1;
    if(!(roster&1) || (roster&~((1u<<c->player_count)-1)))return -1;
    unsigned slots[16],players=0;for(unsigned i=0;i<c->player_count;++i)if(roster&(1u<<i))slots[players++]=i;
    uint8_t bytes[48+12*16*8]={0};size_t length=48+12*players*8;
    memcpy(bytes,balance==SSA_ENEMY_BALANCE_SE1?"SSACOR20":balance==SSA_ENEMY_BALANCE_SE1_FAST_PRION_OLD?"SSACOR19":balance==SSA_ENEMY_BALANCE_SE1_SLOW_PRION_OLD?"SSACOR18":balance==SSA_ENEMY_BALANCE_SE1_ACTIVE_PRION_OLD?"SSACOR17":balance==SSA_ENEMY_BALANCE_SE1_PRION_OLD?"SSACOR13":balance==SSA_ENEMY_BALANCE_SE1_TUNED_OLD?"SSACOR12":balance==SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD?"SSACOR11":balance==SSA_ENEMY_BALANCE_SE1_SHOTGUN_OLD?"SSACOR10":balance==SSA_ENEMY_BALANCE_SE1_IMPACT_OLD?"SSACOR09":balance==SSA_ENEMY_BALANCE_SE1_WEREBULL_OLD?"SSACOR08":balance==SSA_ENEMY_BALANCE_SE1_CHAIN_OLD?"SSACOR07":balance==SSA_ENEMY_BALANCE_SE1_SIZE_OLD?"SSACOR06":balance==SSA_ENEMY_BALANCE_SE1_BLAST_OLD?"SSACOR05":balance==SSA_ENEMY_BALANCE_SE1_OLD?"SSACOR04":balance?"SSACOR03":explicit_difficulty?"SSACOR02":"SSACOR01",8);catalog_w16(bytes+8,players);catalog_w16(bytes+10,start);
    if(c->original_rescue){
        if(c->original_rescue>3)return -1;
        memcpy(bytes,c->original_rescue==3?"SSACOR16":c->original_rescue==2?"SSACOR15":"SSACOR14",8);
        catalog_w32(bytes+12,rules|(explicit_difficulty?(difficulty<<16)|UINT32_C(0x80000000):0)|(balance<<24));
    }else catalog_w32(bytes+12,rules|(explicit_difficulty?difficulty<<16:0));
    memcpy(bytes+16,c->launch_hashes[0],32);
    for(unsigned map=0;map<12;++map)for(unsigned i=0;i<players;++i){
        const SsaSpawnMarker *s=&c->starts[map][slots[i]];uint8_t *row=bytes+48+(map*players+i)*8;
        catalog_w16(row,(uint16_t)s->x);catalog_w16(row+2,(uint16_t)s->y);catalog_w16(row+4,s->heading);
    }
    if(out){uint8_t *copy=malloc(length);if(!copy)return -1;memcpy(copy,bytes,length);*out=copy;*size=length;}
    ssa_preview_sha256(bytes,length,identity);return 1;
}
int ssa_coop_preview_original(const uint8_t *rom,size_t size,unsigned players,uint8_t **out,size_t *length,const SsaLoadControl *control){
    if(!rom || size!=0x800000 || players<1 || players>16 || !out || *out || !length || !ssa_load_continue(control))return -1;
    SsaCoopPreview *c=calloc(1,sizeof *c);if(!c)return -1;int result=-1;
    c->original=c->loaded=1;c->original_rescue=3;c->player_count=players;ssa_preview_sha256(rom,size,c->launch_hashes[0]);
    for(unsigned map=0;map<12;++map){
        if(!ssa_load_continue(control)){result=-1;goto done;}
        result=ssa_native_coop_original_starts(rom,size,map,c->starts[map],players,0);if(result!=1)goto done;
    }
    result=original_launch(c,0,SSA_ARENA_THIRDPERSON|SSA_ARENA_JUMP,1,0,0,0,c->identity,out,length);
done:free(c);return result;
}
