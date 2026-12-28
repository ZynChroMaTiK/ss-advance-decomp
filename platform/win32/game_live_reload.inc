/* Explicit development reload; never used by an arena or during a transition.
 * Source preparation keeps native PID leases, including failed reload attempts. */
#include "../../src/preview_digest.h"
static void reload_signature(const SsaRuntimeMod *mod,uint8_t out[3][32])
{
    ssa_preview_sha256(mod->graphics.storage,mod->graphics.size,out[0]);
    ssa_preview_sha256(mod->music_replacements.storage,mod->music_replacements.size,out[1]);
    ssa_preview_sha256(mod->sound_replacements.storage,mod->sound_replacements.size,out[2]);
}
static void reload_notice(App *a,const char *text)
{
    fprintf(stderr,"Mod reload: %s\n",text);
    snprintf(a->game->notice,sizeof a->game->notice,"%s",text);a->game->notice_ticks=360;
}
static uint8_t *reload_read(const wchar_t *path,size_t *size)
{
    FILE *f=_wfopen(path,L"rb");long n;uint8_t *bytes;int ok;
    if(!f)return NULL;
    if(fseek(f,0,SEEK_END) || (n=ftell(f))<=0 || n>8*1024*1024){fclose(f);return NULL;}
    rewind(f);bytes=malloc((size_t)n);if(!bytes){fclose(f);return NULL;}
    ok=fread(bytes,1,(size_t)n,f)==(size_t)n && fgetc(f)==EOF && !ferror(f);fclose(f);
    if(!ok){free(bytes);return NULL;}*size=(size_t)n;return bytes;
}
static void live_reload(App *a,unsigned restart)
{
    SsaRuntimeMod *mod=NULL;SsaNativeGame *next=NULL;wchar_t *prepared=NULL;
    const wchar_t *source=a->reload_source,*choice=a->reload_campaign,*path;
    uint8_t *bytes=NULL,signature[3][32];size_t size=0;unsigned kind,level;int result=-1;
    const char *notice="Reload failed; running level kept. Check compiler diagnostics.";
    if(!a->game || !a->game->room_preview || a->arena || a->mods_loading || a->menu_active || a->screen_active ||
       a->mod_screen_active || a->net_active || a->map_active || a->story_active || a->death_active || a->level_revealing ||
       a->game->finished || a->game->players[0].inventory.health<=0)return;
    a->reload_clock_reset=1;
    if(a->reload_preview && !a->custom_campaign_enabled){
        bytes=reload_read(a->reload_preview,&size);if(!bytes)goto done;
        if(restart){
            next=calloc(1,sizeof(*next));if(!next)goto done;
            if(ssa_native_game_init_room(next,a->rom,a->rom_size,bytes,size)!=1 || !level_options(a,next))goto done;
            if(!browser_bind_game(a,next)){a->failed=1;next=NULL;goto done;}next=NULL;
            notice="Reloaded preview and restarted level.";result=1;
        }else result=ssa_native_game_reload_art(a->game,bytes,size);
    }else if(a->custom_campaign_enabled){
        if(restart){notice="Campaign changes require restarting Play Mod or the game.";goto done;}
        if(a->browser_session==1 && a->mod_library){unsigned index=a->browser_campaign;
            source=a->mod_library->sources[index];choice=a->mod_library->choices[index];}
        if(!source || !source[0]){notice="No reload source. Reopen this campaign through Play Mod.";goto done;}
        path=source;
        if(source_mod_path(source)){
            prepared=calloc(32768,sizeof(*prepared));if(!prepared)goto done;
            if(!prepare_source_mod(source,a->rom_path,a->reload_cache,choice && choice[0]?choice:NULL,prepared,&kind,&level) || kind!=SSA_MOD_CAMPAIGN)goto done;
            path=prepared;
        }
        mod=calloc(1,sizeof(*mod));if(!mod || !browser_load_package(a,path,mod) || mod->kind!=SSA_MOD_CAMPAIGN)goto done;
        reload_signature(mod,signature);
        if(memcmp(signature,a->reload_extras,sizeof signature)){
            notice="Original replacements changed. Restart Play Mod or reload the Mods catalogue.";goto done;}
        result=ssa_campaign_preview_reload_art(&a->custom_campaign,a->game,&mod->campaign);
        if(result==1){
            /* In-session edits must never overwrite an existing checkpoint. */
            a->custom_checkpoint_enabled=0;
            /* Retry uses the owned revised map; discovery retains its identity
             * until an explicit catalogue refresh. */
        }
    }else{notice="Use a map preview or custom campaign for live artwork reload.";goto done;}
    if(result==1 && !restart)notice="Artwork reloaded. Gameplay and animation progress preserved.";
    else if(!result)notice=a->custom_campaign_enabled?
        "Changes require restarting Play Mod or the game.":
        "Changes require a level restart. Ctrl+F5 reloads and restarts.";
done:
    if(next){ssa_native_game_free(next);free(next);}if(mod){ssa_runtime_mod_free(mod);free(mod);}
    free(prepared);free(bytes);reload_notice(a,notice);
}
