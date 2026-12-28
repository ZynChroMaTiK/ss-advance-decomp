/* Custom campaigns select their authored XM independently of original-song style. */
static int custom_campaign_music(App *a){
    SsaCampaignPreview *c=&a->custom_campaign;unsigned i=c->index;
    if(!c->storage || i>=c->count)return 0;
    a->music_events_seen=0;
    a->sound_events_seen=0;a->emitter_started=a->emitter_stopped=0;
    return ssa_win32_audio_custom_music(&a->audio,c->music[i],c->music_sizes[i],c->music_gain[i],c->music_repeat[i],!a->no_music) &&
        ssa_win32_audio_prepare_event_music(&a->audio,c) && ssa_win32_audio_campaign_sounds(&a->audio,&c->sounds);
}
static int custom_event_music(App *a){unsigned slot;int result;
    if(!a->custom_campaign_enabled || !a->custom_campaign.event_music)return 1;
    result=ssa_campaign_music_event(&a->custom_campaign,a->game,&a->music_events_seen,&slot);
    return result<0?0:!result || ssa_win32_audio_event_music(&a->audio,slot);
}
#include "game_campaign_sounds.inc"
/* Development campaign frontend. All paths are separate from original profiles. */
static int custom_checkpoint_write(App *a){uint8_t bytes[SSA_CAMPAIGN_CHECKPOINT_BYTES];wchar_t temp[32768];HANDLE file=INVALID_HANDLE_VALUE;DWORD written;unsigned i;int ok;
    if(!a->custom_checkpoint_enabled)return 1;
    if(ssa_campaign_checkpoint_encode(&a->custom_campaign,bytes,sizeof(bytes))!=1)return 0;
    for(i=0;i<32;++i){
        if(_snwprintf(temp,32768,L"%ls.tmp-%lu-%u",a->custom_checkpoint_path,(unsigned long)GetCurrentProcessId(),i)<0)return 0;
        file=CreateFileW(temp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        if(file!=INVALID_HANDLE_VALUE)break;
        if(GetLastError()!=ERROR_FILE_EXISTS)return 0;
    }
    if(file==INVALID_HANDLE_VALUE)return 0;
    ok=WriteFile(file,bytes,sizeof(bytes),&written,NULL) && written==sizeof(bytes) && FlushFileBuffers(file);
    CloseHandle(file);
    if(ok)ok=MoveFileExW(temp,a->custom_checkpoint_path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    if(!ok)DeleteFileW(temp);
    return ok;
}
static int custom_campaign_open(App *a,const wchar_t *path,const wchar_t *directory,unsigned fresh){
    FILE *file;long length;uint8_t *bytes;int ok;unsigned i;wchar_t hex[65],lock_path[32768];
    if(!a->custom_campaign.storage){
    if(!path)return 0;
    file=_wfopen(path,L"rb");
    if(!file)return 0;
    if(fseek(file,0,SEEK_END) || (length=ftell(file))<=0 || length>64*1024*1024){fclose(file);return 0;}
    rewind(file);bytes=malloc((size_t)length);if(!bytes){fclose(file);return 0;}
    ok=fread(bytes,1,(size_t)length,file)==(size_t)length;fclose(file);
    if(ok)ok=ssa_campaign_preview_load(&a->custom_campaign,bytes,(size_t)length)==1;
    free(bytes);if(!ok)return 0;
    }
    a->custom_campaign_enabled=1;a->custom_checkpoint_enabled=!a->smoke || directory!=NULL;
    if(a->custom_checkpoint_enabled){HANDLE save;uint8_t checkpoint[SSA_CAMPAIGN_CHECKPOINT_BYTES+1];DWORD read,error;
        if(!directory)directory=L"campaign-checkpoints";
        if(!CreateDirectoryW(directory,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS)return 0;
        for(i=0;i<32;++i)swprintf(hex+2*i,3,L"%02x",a->custom_campaign.identity[i]);
        if(_snwprintf(a->custom_checkpoint_path,32768,L"%ls\\%ls.ssacp",directory,hex)<0 ||
           _snwprintf(lock_path,32768,L"%ls.lock",a->custom_checkpoint_path)<0)return 0;
        save=CreateFileW(lock_path,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_HIDDEN|FILE_FLAG_DELETE_ON_CLOSE,NULL);
        if(save==INVALID_HANDLE_VALUE){fprintf(stderr,"Campaign checkpoint is locked or unavailable.\n");return 0;}
        a->custom_checkpoint_lock=save;
        if(!fresh){
            save=CreateFileW(a->custom_checkpoint_path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
            if(save==INVALID_HANDLE_VALUE){error=GetLastError();if(error!=ERROR_FILE_NOT_FOUND)return 0;}
            else{ok=ReadFile(save,checkpoint,sizeof(checkpoint),&read,NULL);CloseHandle(save);
                if(!ok || ssa_campaign_checkpoint_decode(&a->custom_campaign,checkpoint,read)!=1){
                    fprintf(stderr,"Campaign checkpoint rejected; it was not overwritten. Use --campaign-new to restart deliberately.\n");return 0;}}
        }
    }
    if(a->custom_campaign.complete){fprintf(stderr,"Campaign already complete: %s. Use --campaign-new to replay.\n",a->custom_campaign.title);return 2;}
    if(ssa_campaign_preview_begin(&a->custom_campaign,a->game,a->rom,a->rom_size)!=1)return 0;
    fprintf(stderr,"Custom campaign: %s; map %u/%u (%s). Resume uses map-entry checkpoints.\n",a->custom_campaign.title,
        a->custom_campaign.index+1,a->custom_campaign.count,a->custom_campaign.map_ids[a->custom_campaign.index]);
    return 1;
}
static int custom_completion_begin(App *a){
    SsaNativeGame *g=a->game;
    if(a->smoke || a->tally_recorded || a->level_revealing || a->net_active || a->map_active ||
       a->story_active || !g->custom.enabled ||
       !ssa_campaign_preview_at_exit(&a->custom_campaign,g))return 0;
    /* Freeze at the authored exit before any actor/mover can advance. */
    g->finished=1;g->frame_game.flags|=1;
    g->gameplay.life_game.input_state=g->game.life_game.input_state=3;
    return begin_intermission(a,1)?1:-1;
}
static int custom_campaign_advance(App *a){SsaNativeGame *next;int status;
    if(!ssa_campaign_preview_at_exit(&a->custom_campaign,a->game))return 0;
    if(a->game->custom.enabled && !a->smoke && !a->tally_recorded)return 0;
    next=calloc(1,sizeof(*next));if(!next)return -1;
    status=ssa_campaign_preview_advance(&a->custom_campaign,a->game,next);
    if(status==1 && (!browser_apply_walls(a,next) || !level_options(a,next) || ssa_campaign_preview_checkpoint(&a->custom_campaign,next)!=1))status=-1;
    if(status>0 && !custom_checkpoint_write(a)){
        fprintf(stderr,"Could not write campaign checkpoint; previous checkpoint retained.\n");status=-1;}
    if(status!=1){ssa_native_game_free(next);free(next);
        if(status==2)fprintf(stderr,"Custom campaign complete: %s\n",a->custom_campaign.title);
        return status;}
    release(a);ssa_pc_renderer_free(&a->renderer);ssa_native_game_free(a->game);free(a->game);a->game=next;
    if(ssa_win32_audio_active(&a->audio)){SsaNativeAudioOps ops={ssa_win32_audio_play,ssa_win32_audio_stop,&a->audio,
        ssa_win32_audio_play_at,ssa_win32_audio_listen,ssa_win32_audio_move,ssa_win32_audio_music,ssa_win32_audio_source};
        if(!ssa_win32_audio_screen(&a->audio,0,21) || ssa_native_game_bind_audio(a->game,&ops)<0)return -1;}
    if(!custom_presentation_enter(a,0))return -1;
    if(a->smoke){ssa_pc_input_runtime_focus(&next->input_runtime,1);ssa_pc_input_runtime_enable(&next->input_runtime,1);}else capture(a);
    fprintf(stderr,"Custom campaign entered map %u/%u: %s\n",a->custom_campaign.index+1,a->custom_campaign.count,a->custom_campaign.map_ids[a->custom_campaign.index]);
    return 1;
}
