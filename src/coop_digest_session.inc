static int projected_digest(const SsaCoopSession *s,const SsaNativeGame *game,const CoopEntry *entry,
                            uint32_t generation,unsigned map,unsigned status,SsaCoopDigest *out){
    SsaCoopDigest result;CoopDigestWriter w={0};
    if(ssa_coop_native_digest(game,&result)!=1)return -1;
    cd_begin(&w,SSA_COOP_DIGEST_SESSION);
    cd_bytes(&w,s->preview.identity,32);cd_word(&w,generation);cd_word(&w,game->frame_game.counter);cd_word(&w,status);cd_word(&w,map);
    cd_word(&w,s->preview.player_count);cd_word(&w,s->friendly_fire);cd_word(&w,s->player_lifecycle);
    cd_word(&w,entry->valid);
    if(entry->valid){cd_word(&w,entry->carry);cd_word(&w,entry->score);
        for(unsigned i=0;i<s->preview.player_count;++i){cd_inventory(&w,&entry->inventory[i]);cd_word(&w,entry->selected[i]);
            if(s->preview.rules_set){cd_word(&w,entry->alternate[i].dual);cd_word(&w,entry->alternate[i].variant);cd_word(&w,entry->alternate[i].requested);
                cd_word(&w,entry->alternate[i].rounds[0]);cd_word(&w,entry->alternate[i].rounds[1]);}}}
    cd_end(&w,result.sections[SSA_COOP_DIGEST_SESSION]);w.size=0;
    cd_bytes(&w,"SSACST01",8);cd_bytes(&w,result.sections,sizeof result.sections);cd_end(&w,result.value);
    free(w.data);if(w.failed)return -1;*out=result;return 1;
}
int ssa_coop_session_digest(const SsaCoopSession *s,uint32_t generation,uint32_t tick,SsaCoopDigest *out){
    if(!out || !idle(s) || !generation || generation!=s->generation || tick!=s->game->frame_game.counter ||
       (s->status!=SSA_COOP_SESSION_ACTIVE && s->status!=SSA_COOP_SESSION_FATAL && s->status!=SSA_COOP_SESSION_COMPLETE))return -1;
    return projected_digest(s,s->game,&s->entry,generation,s->map,s->status,out);
}
