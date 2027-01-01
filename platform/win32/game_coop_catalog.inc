/* A local catalogue is a selection hint, never admission authority. Reopen and
 * validate its immutable campaign before constructing a multiplayer launch. */
#include "ssa/enemy_balance.h"
enum {COOP_CATALOG_RUNTIME,COOP_CATALOG_AUTHORED,COOP_CATALOG_ADVANCE};
static int coop_preview_admit(App *a,SsaCoopPreview *preview,const void *bytes,size_t size){
    CoopAdmission admission=coop_admission(a);SsaLoadControl control={coop_admission_continue,&admission};
    return ssa_coop_preview_load_controlled(preview,bytes,size,&control)==1 && ssa_load_continue(&control);
}
static void coop_catalog_refresh(App *a){
    CoopFrontend *c=&a->coop;if(!a->menu || c->owner || c->lobby)return;
    unsigned had_choice=a->menu->coop.campaign<c->catalog.count,kind=0;
    SsaBrowserCampaign saved={0};
    if(had_choice){saved=c->catalog.campaigns[a->menu->coop.campaign];kind=c->catalog_kinds[a->menu->coop.campaign];}
    /* A new loaded view invalidates an old sealed launch, including disabled
     * or replaced content. A guest must match the currently enabled catalogue. */
    free(c->package);c->package=NULL;c->size=0;memset(&c->selected,0,sizeof c->selected);c->match_attempted=0;
    c->catalog.count=0;
    memset(c->catalog_paths,0,sizeof c->catalog_paths);
    {unsigned index=c->catalog.count++;
        SsaBrowserCampaign *entry=&c->catalog.campaigns[index];memset(entry,0,sizeof *entry);
        snprintf(entry->title,sizeof entry->title,"Serious Sam Advance");entry->count=12;
        c->catalog_kinds[index]=COOP_CATALOG_ADVANCE;
        for(unsigned level=0;level<12;++level){const char *name=ssa_menu_level_name(a->menu,level);
            snprintf(entry->levels[level],sizeof entry->levels[level],"%s",name?name:"Level");}
    }
    ModLibrary *b=a->mod_library;
    if(b && !a->mods_loading)for(unsigned i=0;i<b->view.campaign_count && c->catalog.count<SSA_COOP_CATALOG_CAMPAIGNS;++i){
        const SsaBrowserCampaign *entry=&b->view.campaigns[i];
        if(entry->mod>=b->view.mod_count || !b->view.mods[entry->mod].enabled)continue;
        unsigned index=c->catalog.count++;c->catalog.campaigns[index]=*entry;c->catalog_kinds[index]=COOP_CATALOG_RUNTIME;
        wcscpy_s(c->catalog_paths[index],2048,b->campaigns[i]);
    }
    a->menu->coop_catalog=&c->catalog;
    unsigned selected=0;
    if(had_choice)for(unsigned i=0;i<c->catalog.count;++i)if(kind==c->catalog_kinds[i] &&
        !strcmp(saved.title,c->catalog.campaigns[i].title) && !memcmp(saved.identity,c->catalog.campaigns[i].identity,32)){
        a->menu->coop.campaign=i;selected=1;break;}
    if(!selected){a->menu->coop.campaign=0;a->menu->coop.map=0;}
}
static uint8_t *coop_catalog_read(const wchar_t *path,size_t *size,const SsaLoadControl *control){
    FILE *f=_wfopen(path,L"rb");long n;uint8_t *bytes=NULL;
    if(!f)return NULL;
    if(fseek(f,0,SEEK_END) || (n=ftell(f))<22 || (size_t)n>65u*1024u*1024u+SSA_SOUND_BANK_MAX+SSA_MUSIC_BANK_LIMIT || fseek(f,0,SEEK_SET))goto done;
    bytes=malloc((size_t)n);
    if(bytes){size_t offset=0;
        while(offset<(size_t)n){size_t chunk=(size_t)n-offset;if(chunk>1048576)chunk=1048576;
            if(!ssa_load_continue(control) || fread(bytes+offset,1,chunk,f)!=chunk)break;offset+=chunk;}
        if(offset!=(size_t)n || fgetc(f)!=EOF || ferror(f)){free(bytes);bytes=NULL;}}
    if(bytes)*size=(size_t)n;
done:fclose(f);return bytes;
}
/* An already loaded authored co-op package can join the same catalogue.
 * This is also used by the native acceptance harness; no picker is exposed. */
static int coop_catalog_add_authored(App *a,const wchar_t *path){
    CoopFrontend *c=&a->coop;size_t size=0;uint8_t *bytes=NULL;SsaCoopPreview *preview=NULL;int result=0;
    if(c->catalog.count>=SSA_COOP_CATALOG_CAMPAIGNS || wcslen(path)>=2048)return 0;
    CoopAdmission admission=coop_admission(a);SsaLoadControl control={coop_admission_continue,&admission};
    bytes=coop_catalog_read(path,&size,&control);preview=calloc(1,sizeof *preview);
    if(!bytes || !preview || !coop_preview_admit(a,preview,bytes,size))goto done;
    unsigned index=c->catalog.count++;SsaBrowserCampaign *entry=&c->catalog.campaigns[index];memset(entry,0,sizeof *entry);
    snprintf(entry->title,sizeof entry->title,"%.63s",preview->campaign.title);entry->count=preview->campaign.count;
    memcpy(entry->identity,preview->identity,32);memcpy(entry->progress_identity,preview->campaign.identity,32);
    for(unsigned map=0;map<entry->count;++map){const char *name=strrchr(preview->campaign.map_ids[map],'/');
        snprintf(entry->levels[map],64,"%.63s",name?name+1:preview->campaign.map_ids[map]);}
    c->catalog_kinds[index]=COOP_CATALOG_AUTHORED;wcscpy_s(c->catalog_paths[index],2048,path);
    a->menu->coop_catalog=&c->catalog;result=1;
done:if(preview){ssa_coop_preview_free(preview);free(preview);}free(bytes);return result;
}
static int coop_catalog_load(App *a,unsigned index,unsigned players,SsaCoopPreview *preview,uint8_t **out,size_t *size){
    CoopFrontend *c=&a->coop;int result=0;uint8_t *bytes=NULL;size_t length=0;
    CoopAdmission admission=coop_admission(a);SsaLoadControl control={coop_admission_continue,&admission};
    if(index>=c->catalog.count || players<1 || players>16)return 0;
    const SsaBrowserCampaign *entry=&c->catalog.campaigns[index];
    if(c->catalog_kinds[index]==COOP_CATALOG_RUNTIME){SsaRuntimeMod *mod=calloc(1,sizeof *mod);
        if(!mod)return 0;
        if(browser_load_package_controlled(a,c->catalog_paths[index],mod,&control) && mod->kind==SSA_MOD_CAMPAIGN &&
           !memcmp(entry->identity,mod->campaign.identity,32))
            result=ssa_coop_preview_prepare(&mod->campaign,&mod->sound_replacements,&mod->music_replacements,players,0,&bytes,&length,&control);
        ssa_runtime_mod_free(mod);free(mod);
        if(result!=1)goto done;
    }else if(c->catalog_kinds[index]==COOP_CATALOG_AUTHORED){bytes=coop_catalog_read(c->catalog_paths[index],&length,&control);if(!bytes)goto done;
    }else if(c->catalog_kinds[index]==COOP_CATALOG_ADVANCE){
        if(ssa_coop_preview_original(a->rom,a->rom_size,players,&bytes,&length,&control)!=1)goto done;
    }else goto done;
    result=ssa_coop_preview_load_controlled(preview,bytes,length,&control)==1 && preview->campaign.count==entry->count;
    if(result && c->catalog_kinds[index]==COOP_CATALOG_AUTHORED){
        result=!memcmp(entry->identity,preview->identity,32);
        if(result && players==1 && preview->player_count>1){uint8_t identity[32],*solo=NULL;size_t solo_size=0;
            result=ssa_coop_preview_roster(preview,1,identity,&solo,&solo_size)==1;
            if(result){ssa_coop_preview_free(preview);free(bytes);bytes=solo;length=solo_size;
                result=ssa_coop_preview_load_controlled(preview,bytes,length,&control)==1;}
        }
    }
    if(result)result=preview->player_count==players && ssa_load_continue(&control);
    if(result){*out=bytes;*size=length;bytes=NULL;}
done:free(bytes);return result==1;
}
static int coop_catalog_prepare(App *a,unsigned index,unsigned players,unsigned start){
    SsaCoopPreview *preview=calloc(1,sizeof *preview);uint8_t *bytes=NULL;size_t size=0;int result=0;
    if(!preview)return 0;
    if(a->menu->coop.difficulty>=ssa_balance_count((a->menu->coop.rules&SSA_COOP_ALTERNATE_BALANCE)?SSA_ENEMY_BALANCE_SE1:0) || !coop_catalog_load(a,index,players,preview,&bytes,&size) || start>=preview->campaign.count){
        snprintf(a->menu->net_status,sizeof a->menu->net_status,"Campaign unavailable for this player count.");goto done;}
    if((a->menu->coop.rules&SSA_COOP_ALTERNATE_BALANCE) && a->menu->coop.difficulty==SSA_DIFFICULTY_MENTAL &&
       !ssa_serious_unlocked(&a->serious_progress,preview->original?ssa_advance_progress_key:preview->campaign.identity,preview->campaign.count)){
        snprintf(a->menu->net_status,sizeof a->menu->net_status,"Complete this campaign on Serious first.");goto done;}
    if(!preview->difficulty_set || start!=preview->start_map || a->menu->coop.rules!=preview->rules ||
       a->menu->coop.difficulty!=preview->difficulty){uint8_t identity[32],*next=NULL;size_t next_size=0;
        if(ssa_coop_preview_launch_settings(preview,start,a->menu->coop.rules,a->menu->coop.difficulty,identity,&next,&next_size)!=1)goto done;
        ssa_coop_preview_free(preview);free(bytes);bytes=next;size=next_size;
        if(!coop_preview_admit(a,preview,bytes,size))goto done;
    }
    if(coop_adopt(a,bytes,size,preview)){bytes=NULL;result=1;a->menu->coop.campaign=index;}
done:free(bytes);ssa_coop_preview_free(preview);free(preview);return result;
}
/* One legacy launch, sixteen legacy rule sets, three original difficulties,
 * six SE1 difficulties and48 legacy alternate choices.
 * Probe admitted content without reloading maps or allocating per candidate. */
enum {COOP_CATALOG_CURRENT_LAUNCHES=1+16+3*16+6*16,COOP_CATALOG_OLD_SE1=COOP_CATALOG_CURRENT_LAUNCHES+3*16,COOP_CATALOG_OLD_BLAST=COOP_CATALOG_OLD_SE1+6*16,COOP_CATALOG_OLD_SIZE=COOP_CATALOG_OLD_BLAST+6*16,COOP_CATALOG_OLD_CHAIN=COOP_CATALOG_OLD_SIZE+6*16,COOP_CATALOG_OLD_WEREBULL=COOP_CATALOG_OLD_CHAIN+6*16,COOP_CATALOG_OLD_IMPACT=COOP_CATALOG_OLD_WEREBULL+6*16,COOP_CATALOG_OLD_SHOTGUN=COOP_CATALOG_OLD_IMPACT+6*16,COOP_CATALOG_OLD_STATIONARY=COOP_CATALOG_OLD_SHOTGUN+6*16,COOP_CATALOG_OLD_TUNED=COOP_CATALOG_OLD_STATIONARY+6*16,COOP_CATALOG_OLD_PRION=COOP_CATALOG_OLD_TUNED+6*16,COOP_CATALOG_OLD_ACTIVE_PRION=COOP_CATALOG_OLD_PRION+6*16,COOP_CATALOG_OLD_SLOW_PRION=COOP_CATALOG_OLD_ACTIVE_PRION+6*16,COOP_CATALOG_OLD_FAST_PRION=COOP_CATALOG_OLD_SLOW_PRION+6*16,COOP_CATALOG_LAUNCHES=COOP_CATALOG_OLD_FAST_PRION+6*16};
static int coop_catalog_candidate(const SsaCoopPreview *preview,unsigned candidate,uint8_t identity[32],uint8_t **out,size_t *size){
    unsigned start=candidate/COOP_CATALOG_LAUNCHES,policy=candidate%COOP_CATALOG_LAUNCHES;
    if(policy>=COOP_CATALOG_OLD_FAST_PRION){unsigned old=policy-COOP_CATALOG_OLD_FAST_PRION;
        return ssa_coop_preview_launch_revision(preview,start,16+old%16,old/16,SSA_ENEMY_BALANCE_SE1_FAST_PRION_OLD,identity,out,size);}
    if(policy>=COOP_CATALOG_OLD_SLOW_PRION){unsigned old=policy-COOP_CATALOG_OLD_SLOW_PRION;
        return ssa_coop_preview_launch_revision(preview,start,16+old%16,old/16,SSA_ENEMY_BALANCE_SE1_SLOW_PRION_OLD,identity,out,size);}
    if(policy>=COOP_CATALOG_OLD_ACTIVE_PRION){unsigned old=policy-COOP_CATALOG_OLD_ACTIVE_PRION;
        return ssa_coop_preview_launch_revision(preview,start,16+old%16,old/16,SSA_ENEMY_BALANCE_SE1_ACTIVE_PRION_OLD,identity,out,size);}
    if(policy>=COOP_CATALOG_OLD_PRION){unsigned old=policy-COOP_CATALOG_OLD_PRION;
        return ssa_coop_preview_launch_revision(preview,start,16+old%16,old/16,SSA_ENEMY_BALANCE_SE1_PRION_OLD,identity,out,size);}
    if(policy>=COOP_CATALOG_OLD_TUNED){unsigned old=policy-COOP_CATALOG_OLD_TUNED;
        return ssa_coop_preview_launch_revision(preview,start,16+old%16,old/16,SSA_ENEMY_BALANCE_SE1_TUNED_OLD,identity,out,size);}
    if(policy>=COOP_CATALOG_OLD_STATIONARY){unsigned old=policy-COOP_CATALOG_OLD_STATIONARY;
        return ssa_coop_preview_launch_revision(preview,start,16+old%16,old/16,SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD,identity,out,size);}
    if(policy>=COOP_CATALOG_OLD_SHOTGUN){unsigned old=policy-COOP_CATALOG_OLD_SHOTGUN;
        return ssa_coop_preview_launch_revision(preview,start,16+old%16,old/16,SSA_ENEMY_BALANCE_SE1_SHOTGUN_OLD,identity,out,size);}
    if(policy>=COOP_CATALOG_OLD_IMPACT){unsigned old=policy-COOP_CATALOG_OLD_IMPACT;
        return ssa_coop_preview_launch_revision(preview,start,16+old%16,old/16,SSA_ENEMY_BALANCE_SE1_IMPACT_OLD,identity,out,size);}
    if(policy>=COOP_CATALOG_OLD_WEREBULL){unsigned old=policy-COOP_CATALOG_OLD_WEREBULL;
        return ssa_coop_preview_launch_revision(preview,start,16+old%16,old/16,SSA_ENEMY_BALANCE_SE1_WEREBULL_OLD,identity,out,size);}
    if(policy>=COOP_CATALOG_OLD_CHAIN){unsigned old=policy-COOP_CATALOG_OLD_CHAIN;
        return ssa_coop_preview_launch_revision(preview,start,16+old%16,old/16,SSA_ENEMY_BALANCE_SE1_CHAIN_OLD,identity,out,size);}
    if(policy>=COOP_CATALOG_OLD_SIZE){unsigned old=policy-COOP_CATALOG_OLD_SIZE;
        return ssa_coop_preview_launch_revision(preview,start,16+old%16,old/16,SSA_ENEMY_BALANCE_SE1_SIZE_OLD,identity,out,size);}
    if(policy>=COOP_CATALOG_OLD_BLAST){unsigned old=policy-COOP_CATALOG_OLD_BLAST;
        return ssa_coop_preview_launch_revision(preview,start,16+old%16,old/16,SSA_ENEMY_BALANCE_SE1_BLAST_OLD,identity,out,size);}
    if(policy>=COOP_CATALOG_OLD_SE1){unsigned old=policy-COOP_CATALOG_OLD_SE1;
        return ssa_coop_preview_launch_revision(preview,start,16+old%16,old/16,SSA_ENEMY_BALANCE_SE1_OLD,identity,out,size);}
    if(policy>=COOP_CATALOG_CURRENT_LAUNCHES){unsigned legacy=policy-COOP_CATALOG_CURRENT_LAUNCHES;
        return ssa_coop_preview_launch_revision(preview,start,16+legacy%16,legacy/16,SSA_ENEMY_BALANCE_LEGACY,identity,out,size);}
    if(policy>=65)return ssa_coop_preview_launch_revision(preview,start,16+(policy-65)%16,(policy-65)/16,SSA_ENEMY_BALANCE_SE1,identity,out,size);
    if(policy>=17)return ssa_coop_preview_launch_settings(preview,start,(policy-17)%16,(policy-17)/16,identity,out,size);
    return policy?ssa_coop_preview_launch_rules(preview,start,policy-1,identity,out,size):
        ssa_coop_preview_launch(preview,start,identity,out,size);
}
static int coop_catalog_match(App *a,const SsaCoopLobbyConfig *config){
    CoopFrontend *c=&a->coop;SsaCoopPreview *preview=calloc(1,sizeof *preview);int result=0;
    if(!preview)return 0;
    CoopAdmission admission=coop_admission(a);SsaLoadControl control={coop_admission_continue,&admission};
    for(unsigned index=0;index<c->catalog.count && !result;++index){uint8_t *bytes=NULL;size_t size=0;
        if(!ssa_load_continue(&control))break;
        if(c->catalog.campaigns[index].count!=config->maps)continue;
        if(!coop_catalog_load(a,index,config->players,preview,&bytes,&size)){ssa_coop_preview_free(preview);continue;}
        if(memcmp(preview->identity,config->identity,32)){
            unsigned found=0;
            for(unsigned candidate=0;candidate<preview->campaign.count*COOP_CATALOG_LAUNCHES;++candidate){uint8_t identity[32];
                if(!ssa_load_continue(&control))break;
                if(coop_catalog_candidate(preview,candidate,identity,NULL,NULL)!=1 || memcmp(identity,config->identity,32))continue;
                uint8_t *next=NULL;size_t next_size=0;
                if(coop_catalog_candidate(preview,candidate,identity,&next,&next_size)!=1)break;
                free(bytes);bytes=next;size=next_size;ssa_coop_preview_free(preview);
                found=coop_preview_admit(a,preview,bytes,size);break;
            }
            if(!found){free(bytes);ssa_coop_preview_free(preview);continue;}
        }
        if(coop_adopt(a,bytes,size,preview)){bytes=NULL;result=1;a->menu->coop.campaign=index;}
        free(bytes);ssa_coop_preview_free(preview);
    }
    free(preview);return result;
}
