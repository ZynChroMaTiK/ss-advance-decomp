/* Real frontend panel/input/music transitions with an isolated custom campaign. */
#define wmain embedded_mod_presentation_entry
#include "../platform/win32/game.c"
#undef wmain
#include "godray_fixture.h"
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"presentation line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned checks;
static uint8_t *file_bytes(const wchar_t *name,size_t *size){FILE *f=_wfopen(name,L"rb");long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);CHECK(p);
    CHECK(fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
static void cue(App *a,unsigned song){EnterCriticalSection(&a->audio.mutex);
    CHECK(!a->audio.mixer.custom_music && !a->audio.xm && a->audio.mixer.players[0].song==song);
    CHECK(a->audio.mixer.players[0].active && a->audio.mixer.music_enabled);
    LeaveCriticalSection(&a->audio.mutex);}
static void tick_panel(App *a,unsigned ticks){unsigned i,frame=a->game->frame_game.counter;
    for(i=0;i<ticks;++i)CHECK(custom_presentation_tick(a));CHECK(a->game->frame_game.counter==frame);}
static void photo(App *a,const wchar_t *name){CHECK(render(a));CHECK(snapshot(a,name));}
static void custom_briefing(App *a){unsigned t;wchar_t path[160];
    if(!a->game->custom.enabled)return;
    CHECK(a->net_active && a->net_prelevel && !a->map_active);
    CHECK(a->netricsa->text[0]==a->game->custom.tactical);
    for(t=0;t<80;++t)CHECK(netricsa_tick(a,0));
    swprintf(path,160,L"build/asterion-validation/netricsa%u.bmp",a->custom_campaign.index);photo(a,path);
    CHECK(netricsa_tick(a,SSA_NET_CLOSE));
    for(t=0;t<300 && a->net_active;++t)CHECK(netricsa_tick(a,0));
    CHECK(!a->net_active && !a->map_active && a->map_views==0 && a->level_revealing);
    a->level_revealing=a->level_fade=0;
    EnterCriticalSection(&a->audio.mutex);CHECK(a->audio.mixer.custom_music && a->audio.xm);LeaveCriticalSection(&a->audio.mutex);
}
static void skip_story(App *a,unsigned key){unsigned i;
    SendMessageW(a->window,WM_KEYDOWN,key,0);SendMessageW(a->window,WM_KEYUP,key,0);
    for(i=0;i<300 && a->mod_screen_active;++i)tick_panel(a,1);
    CHECK(!a->mod_screen_active && i>16); /* Original text and global fade timing. */
}
static void complete_level(App *a){unsigned t,seen=0,index=a->custom_campaign.index;
    uint32_t frame=a->game->frame_game.counter,score=a->game->score;int16_t pcm[1600];wchar_t path[160];
    CHECK(!a->tally_recorded && !custom_presentation_exit(a) && !custom_campaign_advance(a));
    CHECK(custom_completion_begin(a)==1 && a->screen_active && a->game->finished);
    CHECK(a->intermission->tally.level==index%12);
    EnterCriticalSection(&a->audio.mutex);CHECK(!a->audio.xm && !a->audio.mixer.custom_music);LeaveCriticalSection(&a->audio.mutex);
    for(t=0;t<2000 && a->screen_active;++t){unsigned stage=a->intermission->tally.stage;
        /* Real frontend input skips counts; final greeting keeps its full
         * readable duration. Advance only audio, never level simulation. */
        a->screen_pressed=(stage==1 || stage==4) && !a->intermission->tally.hold;
        CHECK(intermission_tick(a));
        EnterCriticalSection(&a->audio.mutex);CHECK(ssa_audio_render(&a->audio.mixer,pcm,800)==1);LeaveCriticalSection(&a->audio.mutex);
        CHECK(a->game->frame_game.counter==frame && a->custom_campaign.index==index);
        if(a->screen_active && (a->intermission->hud.game_flags&0x200) &&
           (stage==1 || stage==4 || (stage==6 && a->intermission->final_visible_ticks)) && !(seen&(1u<<stage))){
            swprintf(path,160,L"build/asterion-validation/complete%u-%u.bmp",index,stage);photo(a,path);seen|=1u<<stage;}
    }
    CHECK(t<2000 && !a->screen_active && a->tally_recorded && !a->reload && !a->advance);
    CHECK((seen&((1u<<1)|(1u<<4)|(1u<<6)))==((1u<<1)|(1u<<4)|(1u<<6)));
    CHECK(a->intermission->final_visible_ticks==180 && a->game->score>score);
    CHECK(a->game->score==a->intermission->tally.score && a->intermission->tally.recorded);
}
static unsigned word16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static void palette_photos(App *a){SsaNativeGame *g=a->game;SsaPaletteEffect saved=g->palette_effect;
    SsaCustomPaletteEffect original=g->preview_effect;unsigned effect,mode;wchar_t path[160];
    const uint32_t requests[]={4,0x80000005u,0x40000005u,0x20000010u};
    const wchar_t *names[]={L"hurt",L"umt",L"special",L"fade"};
    for(effect=0;effect<4;++effect){uint32_t request=requests[effect];
        CHECK(ssa_palette_effect_custom_step(&g->preview_effect,&g->palette_effect,&request,0)==1);
        CHECK(memcmp(saved.colors,g->palette_effect.colors,sizeof saved.colors));
        for(mode=0;mode<3;++mode){a->original_renderer=mode==1;a->settings.renderer=mode==2?SSA_RENDER_VULKAN:SSA_RENDER_SOFTWARE;
            swprintf(path,160,L"build/asterion-validation/palette%u-%ls-%ls.bmp",a->custom_campaign.index,names[effect],mode==2?L"vulkan":mode?L"gba":L"software");photo(a,path);
            if(mode==2)CHECK(a->vulkan && a->renderer.hardware);}
    }
    g->palette_effect=saved;g->preview_effect=original;a->settings.renderer=SSA_RENDER_SOFTWARE;a->original_renderer=0;
}
static void switch_photos(App *a){SsaNativeGame *g=a->game;SsaViewPose saved=g->player.pose;
    uint16_t heading=g->players[0].motion.movement.heading;int pitch=g->player.pitch;unsigned state,mode;wchar_t path[160];
    const SsaCustomSwitch *sw=&g->custom.switches[0];const uint8_t *l=g->map.data+g->map.lines+40*sw->line;
    const uint8_t *v=g->map.data+g->map.vertices+4*word16(l),*w=g->map.data+g->map.vertices+4*word16(l+2);
    uint8_t *side=g->map.data+g->map.sides+12*word16(l+8);unsigned previous=word16(side+6);
    int ax=(int16_t)word16(v),ay=(int16_t)word16(v+2),bx=(int16_t)word16(w),dx=bx-ax;
    CHECK((int16_t)word16(w+2)==ay && dx);
    g->player.pose.x=(ax+bx)/2*65536;g->player.pose.y=(ay+(dx>0?-160:160))*65536;g->player.pose.z=96*65536;
    g->player.pose.third_person=0;g->player.pitch=0;g->players[0].motion.movement.heading=(uint16_t)(dx>0?0:32768);
    /* Render-state-only inspection. The native gameplay fixture separately
     * exercises actual E input, reach, one-shot latching and encounter timing. */
    for(state=0;state<2;++state){unsigned texture=state?sw->on_texture:sw->off_texture;side[6]=(uint8_t)texture;side[7]=(uint8_t)(texture>>8);
        for(mode=0;mode<3;++mode){a->original_renderer=mode==1;a->settings.renderer=mode==2?SSA_RENDER_VULKAN:SSA_RENDER_SOFTWARE;
            swprintf(path,160,L"build/asterion-validation/switch%u-%u-%ls.bmp",a->custom_campaign.index,state,mode==2?L"vulkan":mode?L"gba":L"software");photo(a,path);
            if(mode==2)CHECK(a->vulkan && a->renderer.hardware);}}
    side[6]=(uint8_t)previous;side[7]=(uint8_t)(previous>>8);a->settings.renderer=SSA_RENDER_SOFTWARE;a->original_renderer=0;
    g->player.pose=saved;g->players[0].motion.movement.heading=heading;g->player.pitch=pitch;
}
static void architecture_photos(App *a){SsaNativeGame *g=a->game;SsaViewPose saved=g->player.pose;
    uint16_t heading=g->players[0].motion.movement.heading;int pitch=g->player.pitch;unsigned i,mode;wchar_t path[160];
    SsaCustomMover *door=&g->custom.movers[0];uint8_t *ceiling=g->map.data+g->map.sectors+20*door->sector+2;
    uint16_t saved_ceiling=(uint16_t)word16(ceiling);
    /* Camera-only inspection must not stand inside a closed moving sector.
     * Gameplay tests separately exercise the proximity door's full cycle. */
    ceiling[0]=(uint8_t)door->upper;ceiling[1]=(uint8_t)((unsigned)door->upper>>8);
    for(i=0;i<g->map.line_count;++i){const uint8_t *l=g->map.data+g->map.lines+40*i,*v,*w;double ax,ay,bx,by,dx,dy,len,x,y;
        unsigned sector;int floor;
        if(!(word16(l+26)&16))continue;
        v=g->map.data+g->map.vertices+4*word16(l);w=g->map.data+g->map.vertices+4*word16(l+2);
        ax=(int16_t)word16(v);ay=(int16_t)word16(v+2);bx=(int16_t)word16(w);by=(int16_t)word16(w+2);
        dx=bx-ax;dy=by-ay;len=sqrt(dx*dx+dy*dy);x=(ax+bx)/2+dy/len*200;y=(ay+by)/2-dx/len*200;
        sector=ssa_map_sector(&g->map,(int32_t)(x*65536),(int32_t)(y*65536));CHECK(sector<g->map.sector_count);
        floor=(int16_t)word16(g->map.data+g->map.sectors+20*sector);
        g->player.pose.x=(int32_t)(x*65536);g->player.pose.y=(int32_t)(y*65536);g->player.pose.z=(floor+96)*65536;
        g->player.pose.third_person=0;g->players[0].motion.movement.heading=(uint16_t)(int)(atan2(-dy,dx)*65536/(2*3.141592653589793));
        g->player.pitch=-1200;
        for(mode=0;mode<3;++mode){a->original_renderer=mode==1;
            a->settings.renderer=mode==2?SSA_RENDER_VULKAN:SSA_RENDER_SOFTWARE;
            swprintf(path,160,L"build/asterion-validation/low-fence%u-%ls.bmp",a->custom_campaign.index,mode==2?L"vulkan":mode?L"gba":L"software");photo(a,path);
            if(mode==2)CHECK(a->vulkan && a->renderer.hardware);}
        a->settings.renderer=SSA_RENDER_SOFTWARE;
        break;
    }
    CHECK(i<g->map.line_count);
    ceiling[0]=(uint8_t)saved_ceiling;ceiling[1]=(uint8_t)(saved_ceiling>>8);
    g->player.pose=saved;g->players[0].motion.movement.heading=heading;g->player.pitch=pitch;
}
static void gallery_photos(App *a){SsaNativeGame *g=a->game;SsaViewPose saved=g->player.pose;
    uint16_t heading=g->players[0].motion.movement.heading;int pitch=g->player.pitch;unsigned i,mode;wchar_t path[160];
    for(i=0;i<g->map.line_count;++i){const uint8_t *l=g->map.data+g->map.lines+40*i,*s,*v,*w;unsigned texture;
        double ax,ay,bx,by,dx,dy,len;int floor;
        if(word16(l+14)!=65535)continue;
        s=g->map.data+g->map.sides+12*word16(l+8);texture=word16(s+6);
        if(texture>=g->map.texture_count || memcmp(g->map.data+g->map.textures+16*texture,"MURAL",5))continue;
        v=g->map.data+g->map.vertices+4*word16(l);w=g->map.data+g->map.vertices+4*word16(l+2);
        ax=(int16_t)word16(v);ay=(int16_t)word16(v+2);bx=(int16_t)word16(w);by=(int16_t)word16(w+2);
        dx=bx-ax;dy=by-ay;len=sqrt(dx*dx+dy*dy);floor=(int16_t)word16(g->map.data+g->map.sectors+20*word16(l+12));
        g->player.pose.x=(int32_t)(((ax+bx)/2+dy/len*320)*65536);g->player.pose.y=(int32_t)(((ay+by)/2-dx/len*320)*65536);
        g->player.pose.z=(floor+128)*65536;g->player.pose.third_person=0;g->player.pitch=0;
        g->players[0].motion.movement.heading=(uint16_t)(int)(atan2(-dy,dx)*65536/(2*3.141592653589793));
        for(mode=0;mode<3;++mode){a->original_renderer=mode==1;a->settings.renderer=mode==2?SSA_RENDER_VULKAN:SSA_RENDER_SOFTWARE;
            swprintf(path,160,L"build/asterion-validation/gallery%u-%ls.bmp",a->custom_campaign.index,mode==2?L"vulkan":mode?L"gba":L"software");photo(a,path);}
        break;
    }
    if(i<g->map.line_count){unsigned first=g->map.sector_count-3,k;int xmin=8192,ymin=8192,ymax=-8192,sector,floor;
        for(i=0;i<g->map.line_count;++i){const uint8_t *l=g->map.data+g->map.lines+40*i;
            if(word16(l+12)!=first && word16(l+14)!=first)continue;
            for(k=0;k<2;++k){const uint8_t *v=g->map.data+g->map.vertices+4*word16(l+2*k);int x=(int16_t)word16(v),y=(int16_t)word16(v+2);
                if(x<xmin)xmin=x;if(y<ymin)ymin=y;if(y>ymax)ymax=y;}}
        g->player.pose.x=(xmin-160)*65536;g->player.pose.y=(ymin+ymax)/2*65536;
        sector=ssa_map_sector(&g->map,g->player.pose.x,g->player.pose.y);CHECK(sector>=0 && sector<g->map.sector_count);
        floor=(int16_t)word16(g->map.data+g->map.sectors+20*sector);g->player.pose.z=(floor+96)*65536;
        g->player.pitch=-2500;g->players[0].motion.movement.heading=16384;
        for(mode=0;mode<3;++mode){a->original_renderer=mode==1;a->settings.renderer=mode==2?SSA_RENDER_VULKAN:SSA_RENDER_SOFTWARE;
            swprintf(path,160,L"build/asterion-validation/stairs%u-%ls.bmp",a->custom_campaign.index,mode==2?L"vulkan":mode?L"gba":L"software");photo(a,path);}
    }
    a->original_renderer=0;a->settings.renderer=SSA_RENDER_SOFTWARE;g->player.pose=saved;g->player.pitch=pitch;g->players[0].motion.movement.heading=heading;
}
static void godray_photos(App *a){SsaNativeGame *g=a->game;SsaViewPose saved=g->player.pose;
    SsaRenderCamera camera=g->pc_camera;uint16_t heading=g->players[0].motion.movement.heading;
    int pitch=g->player.pitch;unsigned enabled=g->godrays_enabled,mode;wchar_t path[160];
    if(!g->custom.architecture)return;
    CHECK(godray_fixture_camera(g));
    g->player.pose.x=g->pc_camera.x;g->player.pose.y=g->pc_camera.y;g->player.pose.z=g->pc_camera.z;
    g->player.pose.third_person=0;g->player.pitch=0;g->players[0].motion.movement.heading=g->pc_camera.heading;g->godrays_enabled=1;
    for(mode=0;mode<3;++mode){a->original_renderer=mode==1;a->settings.renderer=mode==2?SSA_RENDER_VULKAN:SSA_RENDER_SOFTWARE;
        swprintf(path,160,L"build/asterion-validation/godrays%u-%ls.bmp",a->custom_campaign.index,mode==2?L"vulkan":mode?L"gba":L"software");photo(a,path);
        if(mode==1)CHECK(g->masked_reference_renderer && g->masked_reference_renderer->godray_triangles>0);
    }
    a->original_renderer=0;a->settings.renderer=SSA_RENDER_SOFTWARE;g->player.pose=saved;g->player.pitch=pitch;
    g->players[0].motion.movement.heading=heading;g->pc_camera=camera;g->godrays_enabled=enabled;
}
static void roots_photos(App *a){SsaNativeGame *g=a->game;SsaViewPose saved=g->player.pose;
    uint16_t heading=g->players[0].motion.movement.heading;int pitch=g->player.pitch;unsigned i,mode;wchar_t path[160];
    if(!g->custom.architecture || a->custom_campaign.index%3)return;
    for(i=0;i<g->custom.first_slot;i+=g->custom.first_slot-1){const SsaEntity *tree=&g->spawn.actors[i].entity;
        int floor=(int16_t)word16(g->map.data+g->map.sectors+20*tree->sector);
        CHECK(tree->body.z==floor*65536);
        g->player.pose.x=tree->body.x-144*65536;g->player.pose.y=tree->body.y;g->player.pose.z=(floor+32)*65536;
        g->player.pose.third_person=0;g->player.pitch=0;g->players[0].motion.movement.heading=16384;
        for(mode=0;mode<3;++mode){a->original_renderer=mode==1;a->settings.renderer=mode==2?SSA_RENDER_VULKAN:SSA_RENDER_SOFTWARE;
            swprintf(path,160,L"build/asterion-validation/roots%u-%u-%ls.bmp",a->custom_campaign.index,i,mode==2?L"vulkan":mode?L"gba":L"software");photo(a,path);}
        if(g->custom.first_slot<2)break;
    }
    a->original_renderer=0;a->settings.renderer=SSA_RENDER_SOFTWARE;g->player.pose=saved;g->player.pitch=pitch;g->players[0].motion.movement.heading=heading;
}
static void liquid_photos(App *a){SsaNativeGame *g=a->game;SsaViewPose saved=g->player.pose;
    uint16_t heading=g->players[0].motion.movement.heading;int pitch=g->player.pitch;unsigned s,i,mode;
    unsigned decals=g->surface_decals_enabled,reflections=g->water_reflections;wchar_t path[160];
    if(!g->custom.architecture)return;
    g->surface_decals_enabled=g->water_reflections=1;
    for(s=0;s<g->map.sector_count;++s)if(g->custom.surfaces[s]){int xmin=8192,ymin=8192,xmax=-8192,ymax=-8192,floor;
        for(i=0;i<g->map.line_count;++i){const uint8_t *l=g->map.data+g->map.lines+40*i;unsigned side;
            for(side=0;side<2;++side)if(word16(l+12+2*side)==s){const uint8_t *v=g->map.data+g->map.vertices+4*word16(l+2*side);int x=(int16_t)word16(v),y=(int16_t)word16(v+2);
                if(x<xmin)xmin=x;if(x>xmax)xmax=x;if(y<ymin)ymin=y;if(y>ymax)ymax=y;}}
        floor=(int16_t)word16(g->map.data+g->map.sectors+20*s);
        g->player.pose.x=(xmin-80)*65536;g->player.pose.y=(ymin+ymax)/2*65536;g->player.pose.z=(floor+160)*65536;
        g->player.pose.third_person=0;g->player.pitch=-1800;
        g->players[0].motion.movement.heading=16384;
        for(mode=0;mode<3;++mode){a->original_renderer=mode==1;a->settings.renderer=mode==2?SSA_RENDER_VULKAN:SSA_RENDER_SOFTWARE;
            swprintf(path,160,L"build/asterion-validation/%ls%u-%ls.bmp",g->custom.surfaces[s]==1?L"water":L"lava",a->custom_campaign.index,mode==2?L"vulkan":mode?L"gba":L"software");photo(a,path);}
    }
    g->surface_decals_enabled=decals;g->water_reflections=reflections;a->original_renderer=0;a->settings.renderer=SSA_RENDER_SOFTWARE;
    g->player.pose=saved;g->player.pitch=pitch;g->players[0].motion.movement.heading=heading;
}
int wmain(int argc,wchar_t **argv){App *a=calloc(1,sizeof *a);WNDCLASSEXW wc={0};SsaRuntimeMod mod={0};unsigned i;size_t size;uint8_t *bytes;
    CHECK(argc>=3 && a);a->rom_path=argv[1];CHECK(read_rom(a,argv[1]));bytes=file_bytes(argv[2],&size);
    CHECK(ssa_runtime_mod_load(&mod,bytes,size,a->rom,a->rom_size)==1);free(bytes);
    CHECK(mod.presentation && mod.xm_music && mod.static_sprites && mod.masked_portals && mod.campaign.panel_count==3);
    for(i=3;i<(unsigned)argc;++i){SsaRuntimeMod bad={0};bytes=file_bytes(argv[i],&size);
        CHECK(ssa_runtime_mod_load(&bad,bytes,size,a->rom,a->rom_size)==-1 && !bad.campaign.storage);free(bytes);}
    a->custom_campaign=mod.campaign;memset(&mod.campaign,0,sizeof mod.campaign);ssa_runtime_mod_free(&mod);
    a->custom_campaign_enabled=1;a->game=calloc(1,sizeof(*a->game));CHECK(a->game);
    a->settings=(SsaSettings)SSA_SETTINGS_DEFAULT;a->settings.renderer=SSA_RENDER_SOFTWARE;a->settings.display_mode=SSA_DISPLAY_WINDOWED;a->startup_test=0;
    a->render_width=720;a->render_height=480;
    a->vulkan=ssa_vulkan_open();CHECK(a->vulkan);
    CHECK(ssa_win32_audio_open(&a->audio,a->rom,a->rom_size,0,1,0));
    CHECK(ssa_campaign_preview_begin(&a->custom_campaign,a->game,a->rom,a->rom_size)==1);
    /* Authored world palette must not recolor original sprite indices. */
    for(i=0;i<256;++i)CHECK(a->game->palette_effect.colors[i]==(a->rom[0x454a5c+2*i]|(unsigned)a->rom[0x454a5d+2*i]<<8));
    a->bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);a->bitmap.bmiHeader.biWidth=240;a->bitmap.bmiHeader.biHeight=-160;
    a->bitmap.bmiHeader.biPlanes=1;a->bitmap.bmiHeader.biBitCount=32;
    wc.cbSize=sizeof wc;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(NULL);wc.lpszClassName=CLASS_NAME;CHECK(RegisterClassExW(&wc));
    a->window=CreateWindowExW(0,CLASS_NAME,L"Campaign presentation test",WS_OVERLAPPEDWINDOW,0,0,720,520,NULL,NULL,wc.hInstance,a);CHECK(a->window);
    CHECK(custom_presentation_enter(a,1) && a->mod_screen_active && a->mod_screen->panel->event==0);cue(a,0x72);
    CHECK(!a->mod_screen->screen.custom_text[0][0][0] && !a->mod_screen->screen.custom_text[0][1][0] &&
        !a->mod_screen->screen.custom_text[0][2][0] && a->mod_screen->screen.custom_text[0][3][0]);
    CHECK(a->mod_screen->screen.custom_heading[0]>3);
    tick_panel(a,150);photo(a,L"build/asterion-validation/intro-spacing.bmp");
    tick_panel(a,300);photo(a,L"build/asterion-validation/intro.bmp");CHECK(a->mod_screen->screen.story.scroll>0);
    {uint32_t scroll=a->mod_screen->screen.story.scroll;
        SendMessageW(a->window,WM_KEYDOWN,VK_UP,0);tick_panel(a,30);CHECK(a->mod_screen->screen.story.scroll==scroll);
        SendMessageW(a->window,WM_KEYUP,VK_UP,0);SendMessageW(a->window,WM_KEYDOWN,VK_DOWN,0);tick_panel(a,30);
        CHECK(a->mod_screen->screen.story.scroll>scroll);SendMessageW(a->window,WM_KEYUP,VK_DOWN,0);}
    skip_story(a,VK_RETURN);CHECK(!a->mod_screen_active);custom_briefing(a);
    EnterCriticalSection(&a->audio.mutex);CHECK(a->audio.mixer.custom_music && a->audio.xm && a->audio.mixer.xm_playing);LeaveCriticalSection(&a->audio.mutex);
    for(i=0;i<a->custom_campaign.count;++i){unsigned renderer;wchar_t path[128];
        CHECK(a->custom_campaign.index==i);CHECK(ssa_native_game_tick(a->game)==1);
        for(renderer=0;renderer<2;++renderer){a->original_renderer=renderer;
            swprintf(path,128,L"build/asterion-validation/map%u-%ls.bmp",i,renderer?L"gba":L"software");photo(a,path);}
        if(a->game->map.masked_portals&2)architecture_photos(a);
        if(a->game->custom.switch_count && !(i%3))switch_photos(a);
        if(!(i%3))palette_photos(a);
        gallery_photos(a);
        liquid_photos(a);
        roots_photos(a);
        godray_photos(a);
        a->original_renderer=0;
        CHECK(ssa_native_game_hud_style(a->game,i&1?SSA_HUD_CLASSIC:SSA_HUD_ORIGINAL)==1);
        a->game->players[0].entity.sector=a->custom_campaign.exits[i];
        if(a->game->custom.exit_ankh)a->game->custom.ankh_collected=1;
        if(a->game->custom.enabled)complete_level(a);
        CHECK(custom_presentation_exit(a)==(i==a->custom_campaign.panels[1].map?1:0));
        if(i==a->custom_campaign.panels[1].map){cue(a,0x80);tick_panel(a,150);photo(a,L"build/asterion-validation/chapter-end.bmp");
            SendMessageW(a->window,WM_LBUTTONDOWN,0,0);
            while(a->mod_screen_active)tick_panel(a,1);
            CHECK(a->mod_story_exit_ready && !custom_presentation_exit(a));}
        {uint32_t score=a->game->score;
        CHECK(custom_campaign_advance(a)==(i+1==a->custom_campaign.count?2:1));CHECK(a->game->score==score);}
        a->mod_story_exit_ready=0;
        CHECK(!a->mod_screen_active);if(i+1<a->custom_campaign.count)custom_briefing(a);
    }
    CHECK(custom_presentation_begin(a,2)==1);cue(a,0x79);tick_panel(a,150);photo(a,L"build/asterion-validation/ending.bmp");
    a->running=1;for(i=0;i<20000 && a->mod_screen_active;++i)tick_panel(a,1);CHECK(i<20000 && !a->running);
    /* Two-image custom stories share the recovered controller and scroll ring. */
    {SsaModScreen *multi=calloc(1,sizeof(*multi));SsaModPanel panels[2]={a->custom_campaign.panels[0],a->custom_campaign.panels[0]};unsigned image1=0;
        CHECK(multi && ssa_mod_screen_init(multi,a->rom,a->rom_size,0,panels,2,0)==1);
        for(i=0;i<20000 && !multi->done;++i){CHECK(ssa_mod_screen_step(multi,0)>=0);if(multi->screen.story.image==1)image1=1;}
        CHECK(multi->done && image1 && multi->screen.story.index==2);free(multi);}
    /* Browser level selection skips intro; completion persists and returns to Main. */
    a->mod_library=calloc(1,sizeof(*a->mod_library));CHECK(a->mod_library);
    a->mod_library->view.mod_count=a->mod_library->view.campaign_count=1;
    a->mod_library->view.mods[0].enabled=1;a->mod_library->view.campaigns[0].count=a->custom_campaign.count;
    a->mod_library->view.campaigns[0].completed=(1u<<(a->custom_campaign.count-1))-1;
    memcpy(a->mod_library->view.campaigns[0].identity,a->custom_campaign.identity,32);
    wcscpy_s(a->mod_library->campaigns[0],MOD_PATH,argv[2]);
    wcscpy_s(a->mod_library->state_path,32768,L"build/asterion-validation/test-state.dat");
    CHECK(browser_start(a,0,a->custom_campaign.count-1));CHECK(!a->mod_screen_active);custom_briefing(a);
    CHECK(browser_retry(a) && !a->mod_screen_active && a->custom_campaign.index+1==a->custom_campaign.count);
    CHECK(ssa_native_game_tick(a->game)==1);a->game->players[0].entity.sector=a->custom_campaign.exits[a->custom_campaign.index];a->game->custom.ankh_collected=1;
    if(a->game->custom.enabled){a->level_revealing=a->level_fade=a->net_active=0;complete_level(a);}
    CHECK(custom_campaign_advance(a)==2);browser_completed(a,a->custom_campaign.index);CHECK(a->mod_library->view.campaigns[0].completed==(1u<<a->custom_campaign.count)-1);
    CHECK(custom_presentation_begin(a,2)==1);tick_panel(a,100);skip_story(a,VK_ESCAPE);
    CHECK(a->menu_active && a->menu->page==SSA_MENU_MAIN && !a->custom_campaign_enabled && a->browser_session==2);
    EnterCriticalSection(&a->audio.mutex);CHECK(!a->audio.mixer.custom_music && !a->audio.xm);LeaveCriticalSection(&a->audio.mutex);
    browser_close(a);free(a->menu);
    CHECK(ssa_win32_audio_close(&a->audio));release(a);DestroyWindow(a->window);ssa_native_game_free(a->game);free(a->game);
    ssa_campaign_preview_free(&a->custom_campaign);ssa_pc_renderer_free(&a->renderer);ssa_vulkan_close(a->vulkan);free(a->mod_screen);free(a->intermission);free(a->rom);free(a);
    UnregisterClassW(CLASS_NAME,wc.hInstance);printf("PASS campaign presentation: %u checks; authored maps, original story controller, intro/chapter-end/ending, NETRICSA direct level reveal, malformed admission\n",checks);return 0;
}
