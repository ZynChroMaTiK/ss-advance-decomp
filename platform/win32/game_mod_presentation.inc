/* Borrow immutable validated panels from the active campaign. No simulation
 * advances while a panel is visible; music is resolved from the user's ROM. */
static int custom_panel_show(App *a,unsigned index){
    const SsaModPanel *p=&a->custom_campaign.panels[index];unsigned count=1;
    while(index+count<a->custom_campaign.panel_count && p[count].event==p->event && p[count].map==p->map)++count;
    if(!a->mod_screen)a->mod_screen=calloc(1,sizeof(*a->mod_screen));
    if(!a->mod_screen || ssa_mod_screen_init(a->mod_screen,a->rom,a->rom_size,a->language,p,count,!a->no_music)!=1)return -1;
    release(a);a->mod_screen_active=1;a->mod_screen_panel=index;a->mod_screen_pressed=0;a->mod_screen_scroll=0;a->mod_screen_held=0;
    ssa_win32_audio_end_custom_music(&a->audio);
    if(ssa_win32_audio_active(&a->audio)){
        if(!ssa_win32_audio_screen(&a->audio,0,21))return -1;
        if(!a->no_music && p->song)ssa_win32_audio_play(&a->audio,p->song);
    }
    ++a->transition_frame;return 1;
}
static int custom_presentation_begin(App *a,unsigned event){unsigned i;
    if(a->smoke)return 0;
    for(i=0;i<a->custom_campaign.panel_count;++i){const SsaModPanel *p=&a->custom_campaign.panels[i];
        if(p->event==event && p->map==a->custom_campaign.index)return custom_panel_show(a,i);}
    return 0;
}
static int custom_presentation_enter(App *a,unsigned intro){int shown=0;
    a->tally_recorded=0;
    if(intro && a->custom_campaign.index==0)shown=custom_presentation_begin(a,0);
    if(shown<0)return 0;
    if(!shown){if(a->game->custom.enabled && !a->smoke)return begin_netricsa(a,1);
        if(!custom_campaign_music(a))return 0;capture(a);}
    return 1;
}
static int custom_presentation_tick(App *a){unsigned event,i;uint32_t input=a->mod_screen_held|a->mod_screen_pressed;
    if(a->mod_screen_scroll>0)input|=0x800080;else if(a->mod_screen_scroll<0)input|=0x40;
    if(ssa_mod_screen_step(a->mod_screen,input)<0)return 0;
    a->mod_screen_pressed=0;a->mod_screen_scroll=0;++a->transition_frame;
    for(i=0;i<a->mod_screen->screen.command_count;++i)
        ssa_win32_audio_menu_command(&a->audio,a->mod_screen->screen.commands[i],a->level,!a->no_music);
    for(i=0;i<a->mod_screen->screen.fade_count;++i)
        ssa_win32_audio_fade(&a->audio,a->mod_screen->screen.fade_intervals[i]);
    if(!a->mod_screen->done)return 1;
    event=a->mod_screen->panel->event;
    a->mod_screen_active=0;
    if(event==2){if(a->browser_session)return browser_return(a);a->running=0;return 1;}
    if(event==1){a->mod_story_exit_ready=1;return 1;}
    if(a->game->custom.enabled)return begin_netricsa(a,1);
    if(!custom_campaign_music(a))return 0;capture(a);return 1;
}
static int custom_presentation_exit(App *a){int shown;
    if(!ssa_campaign_preview_at_exit(&a->custom_campaign,a->game))return 0;
    if(a->game->custom.enabled && !a->smoke && !a->tally_recorded)return 0;
    if(a->mod_story_exit_ready)return 0;
    shown=custom_presentation_begin(a,1);return shown;
}
