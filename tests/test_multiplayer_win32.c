/* Hidden real frontend windows, menu entry/exit, UDP session and persistence. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static HWND controls_test_focus;
static HWND controls_test_foreground(void){return controls_test_focus?controls_test_focus:GetForegroundWindow();}
#define GetForegroundWindow controls_test_foreground
#define wmain embedded_multiplayer_entry
#include "../platform/win32/game.c"
#undef wmain
#undef GetForegroundWindow
#include "ssa/player_colors.h"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"multiplayer frontend line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void key(App *a,unsigned key){SendMessageW(a->window,WM_KEYDOWN,key,0);SendMessageW(a->window,WM_KEYUP,key,0);
    CHECK(ssa_menu_step(a->menu,a->menu_pressed)==1);a->menu_pressed=0;CHECK(menu_action(a));if(a->menu_active)CHECK(ssa_menu_step(a->menu,0)==1);}
static void page_row(App *a,unsigned p,unsigned row){a->menu->page=a->menu->draw_page=p;a->menu->selection=row;a->menu->fade_volume=a->menu->fading=0;}
static void photo(App *a,const wchar_t *path){CHECK(render(a));CHECK(snapshot(a,path));}
static void pause_key(App *a,unsigned key){SendMessageW(a->window,WM_KEYDOWN,key,0);SendMessageW(a->window,WM_KEYUP,key,0);CHECK(!a->failed);}
static void remapped_arena_controls(App *a){
    unsigned startup=a->startup_test,saved_score=a->arena_score_keys;a->startup_test=0;
    a->arena_score_keys=0; /* The renderer matrix may intentionally leave its score overlay selected. */
    controls_test_focus=a->window;a->controls_ready=1;ssa_controls_defaults(&a->controls);
    controls_dispatch(a);CHECK(ssa_controls_bind(&a->controls,SSA_CTL_SCORE,0,'V',0));
    SendMessageW(a->window,WM_KEYDOWN,VK_TAB,0);CHECK(!a->arena_score_keys);SendMessageW(a->window,WM_KEYUP,VK_TAB,0);
    SendMessageW(a->window,WM_KEYDOWN,'V',0);CHECK(a->arena_score_keys);
    SsaGamepadState pad={0};pad.connected=1;controls_pad_sample(a,&pad,996,0);pad.buttons=1u<<SSA_PAD_BACK;
    controls_pad_sample(a,&pad,1000,0);SendMessageW(a->window,WM_KEYUP,'V',0);CHECK(a->arena_score_keys);
    pad.buttons=0;controls_pad_sample(a,&pad,1004,.004);CHECK(!a->arena_score_keys);
    a->arena_score_keys=saved_score;a->controls_ready=0;a->startup_test=startup;controls_test_focus=NULL;
    puts("PASS deathmatch remapping: keyboard and controller scoreboard holds combine correctly");
}
static void fade_check(App *a){HDC dc=GetDC(a->window);unsigned phase=a->arena_transition,ticks=a->arena_transition_ticks;
    size_t count,k;uint32_t *copy;CHECK(dc && render(a));a->arena_transition=0;CHECK(present(a,dc));
    count=(size_t)a->back_info.bmiHeader.biWidth*(size_t)(-a->back_info.bmiHeader.biHeight);
    copy=malloc(count*sizeof *copy);CHECK(copy);memcpy(copy,a->back_pixels,count*sizeof *copy);
    a->arena_transition=1;a->arena_transition_ticks=15;CHECK(present(a,dc));
    for(k=0;k<count;++k){uint32_t c=copy[k];CHECK(a->back_pixels[k]==((((c>>16)&255)/2)<<16|(((c>>8)&255)/2)<<8|(c&255)/2));}
    a->arena_transition_ticks=30;CHECK(present(a,dc));for(k=0;k<count;++k)CHECK(!a->back_pixels[k]);
    a->arena_transition=2;a->arena_transition_ticks=15;CHECK(present(a,dc));
    for(k=0;k<count;++k){uint32_t c=copy[k];CHECK(a->back_pixels[k]==((((c>>16)&255)/2)<<16|(((c>>8)&255)/2)<<8|(c&255)/2));}
    free(copy);ReleaseDC(a->window,dc);a->arena_transition=phase;a->arena_transition_ticks=ticks;
}
static void scoreboard_layout(App *a){
    SsaNetricsaScore rows[16]={0};SsaUiOverlay layer;
    for(unsigned i=0;i<16;++i){snprintf(rows[i].name,sizeof rows[i].name,"PLAYER %u LONG NAME WWW",i+1);
        rows[i].player=i;rows[i].color=i;rows[i].kills=16-i;rows[i].deaths=i;
        rows[i].health=i?100:0;rows[i].armor=i*5;rows[i].ping_valid=i!=3;rows[i].ping_ms=i==15?4000:i*13;}
    for(unsigned coop=0;coop<2;++coop){
        CHECK(ssa_netricsa_scoreboard_layer(a->netricsa,rows,16,5,0,coop,&layer)==1);
        for(unsigned i=0;i<240*12;++i)CHECK(!layer.pixels[i]);
        uint32_t *pixels=malloc(960*640*4);CHECK(pixels);
        for(unsigned i=0;i<960*640;++i)pixels[i]=0x405060;
        ssa_ui_overlay_draw(&layer,pixels,960,640);
        BITMAPINFO b={0};b.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);b.bmiHeader.biWidth=960;b.bmiHeader.biHeight=-640;
        b.bmiHeader.biPlanes=1;b.bmiHeader.biBitCount=32;
        CHECK(snapshot_surface(coop?L"build/net-check/coop-16.bmp":L"build/net-check/deathmatch-16.bmp",&b,pixels));free(pixels);
    }
    CHECK(ssa_netricsa_scoreboard_layer(a->netricsa,rows,16,5,16,0,&layer)==1);
    rows[0].color=16; /* The unlocked shirtless appearance is a valid player color. */
    for(unsigned coop=0;coop<2;++coop)
        CHECK(ssa_netricsa_scoreboard_layer(a->netricsa,rows,16,5,0,coop,&layer)==1);
    rows[0].color=SSA_PLAYER_COLORS;
    for(unsigned coop=0;coop<2;++coop)
        CHECK(ssa_netricsa_scoreboard_layer(a->netricsa,rows,16,5,0,coop,&layer)==-1);
    rows[0].color=0;memset(rows[0].name,'A',sizeof rows[0].name);
    CHECK(ssa_netricsa_scoreboard_layer(a->netricsa,rows,16,5,0,0,&layer)==-1);
}
static unsigned scoreboard_bench_done;
static void scoreboard_bench(App *a,App *other,HDC dc){
    if(scoreboard_bench_done++)return;
    scoreboard_layout(a);
    a->render_width=1920;a->render_height=1080;a->game->vulkan_features=SSA_PC_AA|SSA_PC_AF|SSA_PC_AO;
    a->arena_transition=0;a->smoke_presentation=1;
    LARGE_INTEGER frequency;CHECK(QueryPerformanceFrequency(&frequency));
    for(unsigned pair=0;pair<3;++pair)for(unsigned pass=0;pass<2;++pass){
        unsigned cpu=(pass+pair)%2;LARGE_INTEGER begin,end;SsaVulkanTiming before=ssa_vulkan_timing(a->vulkan);
        CHECK(QueryPerformanceCounter(&begin));
        for(unsigned n=0;n<8;++n){
            /* Both hidden peers share this test thread. Service transport
             * during timing; never advance either simulation or extend deadlines. */
            CHECK(ssa_arena_poll(a->arena,GetTickCount64())>=0 && ssa_arena_poll(other->arena,GetTickCount64())>=0);
            a->arena_score_keys=cpu?0:1;CHECK(render(a));
            if(cpu){CHECK(ssa_pc_renderer_readback(&a->renderer)==1);ssa_ui_overlay_draw(&a->scoreboard.layer,a->renderer.pixels,1920,1080);}
            CHECK(present(a,dc));
        }
        ssa_vulkan_flush(a->vulkan);CHECK(QueryPerformanceCounter(&end));SsaVulkanTiming after=ssa_vulkan_timing(a->vulkan);
        printf("Scoreboard1080p pair%u %s: %.3f ms/frame; materialize=%llu upload=%llu\n",pair,cpu?"CPU-reference":"GPU-overlay",
            (double)(end.QuadPart-begin.QuadPart)*1000/(double)frequency.QuadPart/8,
            (unsigned long long)(after.materialize_bytes-before.materialize_bytes),(unsigned long long)(after.present_upload_bytes-before.present_upload_bytes));
        if(!cpu)CHECK(after.materialize_bytes==before.materialize_bytes && after.present_upload_bytes==before.present_upload_bytes);
    }
}
/* Frozen lockstep state, real window presentation, exact capture parity. */
static unsigned resident_checks;
static void resident_arena(App *a,App *other)
{
    if(!a->vulkan)return;
    SsaSettings settings=a->settings;unsigned original=a->original_renderer,smoke=a->smoke_presentation;
    unsigned width=a->render_width,height=a->render_height,score_keys=a->arena_score_keys;
    unsigned transition=a->arena_transition,ticks=a->arena_transition_ticks,features=a->game->vulkan_features;
    LARGE_INTEGER tick_at=a->arena_tick_at;uint32_t checksum=ssa_native_game_arena_checksum(a->game);
    HDC dc=GetDC(a->window);CHECK(dc);a->settings.renderer=SSA_RENDER_VULKAN;a->settings.vsync=0;a->original_renderer=0;
    a->arena_score_keys=a->arena_transition=0;
    for(unsigned size=0;size<2;++size)for(unsigned effects=0;effects<2;++effects){
        CHECK(ssa_arena_poll(a->arena,GetTickCount64())>=0 && ssa_arena_poll(other->arena,GetTickCount64())>=0);
        a->render_width=size?640:321;a->render_height=size?359:217;a->game->vulkan_features=effects?SSA_PC_AA|SSA_PC_AF|SSA_PC_AO:0;
        size_t count=(size_t)a->render_width*a->render_height;uint32_t *reference=malloc(count*4);CHECK(reference);
        a->smoke_presentation=0;CHECK(render(a));memcpy(reference,a->renderer.pixels,count*4);
        a->smoke_presentation=1;
        for(unsigned frame=0;frame<4;++frame){
            SsaVulkanTiming before=ssa_vulkan_timing(a->vulkan);uint64_t presents=a->swapchain_presents;
            CHECK(render(a) && a->renderer.device_frame==2 && present(a,dc));
            SsaVulkanTiming after=ssa_vulkan_timing(a->vulkan);
            CHECK(a->swapchain_presents==presents+1 && after.resident_frames==before.resident_frames+1);
            CHECK(after.scene_readback_bytes-before.scene_readback_bytes==after.effects_metadata_bytes-before.effects_metadata_bytes);
            CHECK(after.materialize_bytes==before.materialize_bytes && after.present_upload_bytes==before.present_upload_bytes);
            CHECK(ssa_native_game_arena_checksum(a->game)==checksum);++resident_checks;
        }
        CHECK(ssa_pc_renderer_readback(&a->renderer)==1 && !memcmp(reference,a->renderer.pixels,count*4));
        for(unsigned fade=0;fade<4;++fade){
            unsigned gain=fade==0?0:fade==1?15:fade==2?29:30;
            a->arena_transition=2;a->arena_transition_ticks=gain;
            SsaVulkanTiming before=ssa_vulkan_timing(a->vulkan);
            CHECK(render(a) && a->renderer.device_frame==2 && a->renderer.device_fade_scale==30 && present(a,dc));
            CHECK(ssa_vulkan_timing(a->vulkan).materialize_bytes==before.materialize_bytes);
            CHECK(ssa_pc_renderer_readback(&a->renderer)==1);
            for(size_t i=0;i<count;++i){uint32_t c=reference[i];
                uint32_t expected=((((c>>16)&255)*gain/30)<<16)|((((c>>8)&255)*gain/30)<<8)|((c&255)*gain/30);CHECK(a->renderer.pixels[i]==expected);}
            ++resident_checks;
        }
        a->arena_transition=0;a->arena_score_keys=1;a->smoke_presentation=0;CHECK(render(a));memcpy(reference,a->renderer.pixels,count*4);
        a->smoke_presentation=1;
        for(unsigned n=0;n<4;++n){SsaVulkanTiming before=ssa_vulkan_timing(a->vulkan);
            CHECK(render(a) && a->renderer.device_frame==2 && present(a,dc));
            SsaVulkanTiming after=ssa_vulkan_timing(a->vulkan);
            CHECK(after.materialize_bytes==before.materialize_bytes && after.present_upload_bytes==before.present_upload_bytes);
            CHECK(after.scene_readback_bytes-before.scene_readback_bytes==after.effects_metadata_bytes-before.effects_metadata_bytes);
            ++resident_checks;
        }
        CHECK(ssa_pc_renderer_readback(&a->renderer)==1 && !memcmp(reference,a->renderer.pixels,count*4));
        a->arena_score_keys=0;free(reference);
    }
    scoreboard_bench(a,other,dc);
    CHECK(QueryPerformanceCounter(&a->arena_tick_at));double earlier=presentation_fraction(a,0.015,1);Sleep(3);
    CHECK(presentation_fraction(a,0,1)>=earlier);Sleep(18);CHECK(presentation_fraction(a,0,1)==1);
    CHECK(presentation_fraction(a,0,0)==1 && ssa_native_game_arena_checksum(a->game)==checksum);
    a->arena_tick_at=tick_at;a->settings=settings;a->original_renderer=original;a->smoke_presentation=smoke;
    a->render_width=width;a->render_height=height;a->arena_score_keys=score_keys;
    a->arena_transition=transition;a->arena_transition_ticks=ticks;a->game->vulkan_features=features;
    CHECK(!ssa_vulkan_validation_errors(a->vulkan));ReleaseDC(a->window,dc);
}
static void colors(App *a){uint32_t pixels[8*40*2*80];BITMAPINFO bitmap={0};unsigned c,j,k;const SsaActorAssets *assets=&a->game->actor_assets;
    for(j=0;j<sizeof pixels/sizeof *pixels;++j)pixels[j]=0x303030;
    for(c=0;c<16;++c){const SsaActorImage *layers[2]={ssa_actor_assets_image(assets,101,1),ssa_actor_assets_image(assets,ssa_player_overlay(101,c),1)};
        for(j=0;j<2;++j){const SsaActorImage *im=layers[j];CHECK(im);for(k=0;k<(unsigned)im->width*im->height;++k)if(im->pixels[k]){
            int x=(int)(c%8)*40+20+im->origin_x+(int)(k/im->height),y=(int)(c/8)*80+70+im->origin_y+(int)(k%im->height);unsigned p=a->game->palette_effect.colors[im->pixels[k]];
            CHECK(x>=0 && x<320 && y>=0 && y<160);pixels[y*320+x]=((p&31)*255/31<<16)|(((p>>5)&31)*255/31<<8)|((p>>10)&31)*255/31;}}
    }
    bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bitmap.bmiHeader.biWidth=320;bitmap.bmiHeader.biHeight=-160;bitmap.bmiHeader.biPlanes=1;bitmap.bmiHeader.biBitCount=32;
    CHECK(snapshot_surface(L"build/net-check/player-colors.bmp",&bitmap,pixels));
    for(c=4;c<16;++c)for(j=0;j<5;++j){const SsaActorResource *s=&assets->resources[121+j],*d=&assets->resources[ssa_player_overlay(101+j,c)];CHECK(d->count==s->count && d->directions==s->directions && d->mip_flags==s->mip_flags);
        for(k=0;k<s->count;++k){const SsaActorImage *si=&s->images[k],*di=&d->images[k];size_t n=(size_t)si->width*si->height,t;
            CHECK(si->width==di->width && si->height==di->height && si->origin_x==di->origin_x && si->origin_y==di->origin_y);
            for(t=0;t<n;++t)CHECK((si->pixels[t]==0)==(di->pixels[t]==0));}}
}
static void large_mouse_motion(App **a){
    unsigned saved_frames[2],saved_renderer[2],i,phase;
    for(i=0;i<2;++i){saved_frames[i]=a[i]->arena_test_frames;saved_renderer[i]=a[i]->original_renderer;
        a[i]->arena_test_frames=0;a[i]->original_renderer=0;
        ssa_pc_input_focus(&a[i]->game->input,0);ssa_pc_input_focus(&a[i]->game->input,1);
        ssa_pc_input_enable(&a[i]->game->input,1);}
    for(phase=0;phase<6;++phase){unsigned owner=(phase/2)%2,goal;
        int32_t expected=phase>=4?0:phase&1?-14564:14564;uint64_t deadline;
        if(phase>=4)a[owner]->original_renderer=1;
        CHECK(ssa_pc_input_relative(&a[owner]->game->input,0,phase&1?INT32_MAX:INT32_MIN)==1);
        CHECK(a[owner]->game->input.pending_pitch==(phase&1?INT32_MIN:INT32_MAX));
        goal=(a[0]->arena_ticks>a[1]->arena_ticks?a[0]->arena_ticks:a[1]->arena_ticks)+12;
        deadline=GetTickCount64()+5000;
        while(GetTickCount64()<deadline && (a[0]->arena_ticks<goal || a[1]->arena_ticks<goal)){
            for(i=0;i<2;++i){if(a[i]->arena_ticks<goal)CHECK(multiplayer_tick(a[i])>=0);
                else CHECK(ssa_arena_poll(a[i]->arena,GetTickCount64())==0);}Sleep(1);}
        for(i=0;i<2;++i){if(a[i]->arena_ticks!=goal)fprintf(stderr,"mouse phase%u peer%u ticks%u goal%u state%u submit%d done%llu screen%u\n",phase,i,a[i]->arena_ticks,goal,ssa_arena_info(a[i]->arena).state,ssa_arena_can_submit(a[i]->arena),(unsigned long long)a[i]->arena_test_done,a[i]->screen_active);
            CHECK(a[i]->arena_ticks==goal);
            SsaPlayerRuntime *player=owner==a[i]->game->local_player?&a[i]->game->player:&a[i]->game->remote_players[owner];
            CHECK(player->pitch==expected);}
        CHECK(ssa_native_game_arena_checksum(a[0]->game)==ssa_native_game_arena_checksum(a[1]->game));
    }
    for(i=0;i<2;++i){a[i]->arena_test_frames=saved_frames[i];a[i]->original_renderer=saved_renderer[i];}
}
int main(int argc,char **argv){App *a[2];WNDCLASSEXW wc={0};uint8_t *rom=malloc(0x800000);FILE *f;unsigned i,t;uint64_t deadline;SsaSettings settings;
    SsaAudioPlayer music;SsaAudioMusicState music_state;
    CHECK(CreateDirectoryW(L"build/net-check",NULL) || GetLastError()==ERROR_ALREADY_EXISTS);
    CHECK(argc==2 && rom);f=fopen(argv[1],"rb");CHECK(f && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    wc.cbSize=sizeof wc;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(NULL);wc.lpszClassName=CLASS_NAME;CHECK(RegisterClassExW(&wc));
    for(i=0;i<2;++i){a[i]=calloc(1,sizeof(App));CHECK(a[i]);a[i]->game=calloc(1,sizeof(SsaNativeGame));a[i]->rom=rom;a[i]->rom_size=0x800000;a[i]->difficulty=1;
        a[i]->settings=(SsaSettings)SSA_SETTINGS_DEFAULT;a[i]->settings.renderer=SSA_RENDER_SOFTWARE;a[i]->render_width=360;a[i]->render_height=240;
        a[i]->settings.hud_style=i?SSA_HUD_ORIGINAL:SSA_HUD_CLASSIC;a[i]->settings.jump_enabled=1;a[i]->no_music=1;a[i]->startup_test=1;
        ssa_multiplayer_defaults(&a[i]->multiplayer);snprintf(a[i]->multiplayer.name,25,"Sam %u",i);a[i]->multiplayer.color=i?15:4;
        swprintf(a[i]->multiplayer_path,32768,L"build/net-check/menu-profile-%u.dat",i);a[i]->profile.enabled=1;
        CHECK(ssa_native_game_init_campaign(a[i]->game,rom,0x800000,0,1,NULL)==1);
        a[i]->bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);a[i]->bitmap.bmiHeader.biWidth=240;a[i]->bitmap.bmiHeader.biHeight=-160;a[i]->bitmap.bmiHeader.biPlanes=1;a[i]->bitmap.bmiHeader.biBitCount=32;
        a[i]->window=CreateWindowExW(0,CLASS_NAME,L"Hidden multiplayer test",WS_OVERLAPPEDWINDOW,0,0,720,520,NULL,NULL,wc.hInstance,a[i]);CHECK(a[i]->window);
        a[i]->vulkan=ssa_vulkan_open();
        swprintf(a[i]->settings_path,32768,L"build/net-check/renderer-settings-%u.dat",i);
        CHECK(begin_menu(a[i]));page_row(a[i],SSA_MENU_MAIN,1);key(a[i],VK_RETURN);CHECK(a[i]->menu->page==SSA_MENU_MULTIPLAYER);
        {unsigned count=a[i]->vulkan?3:2;SsaMultiplayerConfig rules=a[i]->multiplayer;
            page_row(a[i],SSA_MENU_GRAPHICS,1);
            for(unsigned r=1;r<=count;++r){key(a[i],VK_RIGHT);settings_change(a[i]);
                CHECK(!a[i]->failed && a[i]->settings.renderer==r%count && a[i]->original_renderer==(r%count==SSA_RENDER_GBA));}
            CHECK(ssa_multiplayer_equal(&rules,&a[i]->multiplayer));page_row(a[i],SSA_MENU_MULTIPLAYER,0);
            photo(a[i],i?L"build/net-check/renderer-guest.bmp":L"build/net-check/renderer-host.bmp");
        }
    }
    settings=a[0]->settings;
    page_row(a[0],SSA_MENU_PLAYER,0);SendMessageW(a[0]->window,WM_CHAR,'B',0);SendMessageW(a[0]->window,WM_CHAR,'r',0);SendMessageW(a[0]->window,WM_CHAR,'i',0);
    key(a[0],VK_RETURN);CHECK(!strcmp(a[0]->multiplayer.name,"Bri"));photo(a[0],L"build/net-check/menu-player.bmp");
    {SsaMultiplayerConfig saved=a[0]->multiplayer;ssa_multiplayer_defaults(&a[0]->multiplayer);CHECK(multiplayer_read(a[0]));CHECK(ssa_multiplayer_equal(&saved,&a[0]->multiplayer));}
    page_row(a[0],SSA_MENU_HOST,2);key(a[0],0);
    SendMessageW(a[0]->window,WM_CHAR,'9',0);SendMessageW(a[0]->window,WM_CHAR,'9',0);
    key(a[0],VK_RETURN);CHECK(a[0]->menu->multiplayer.players==16 && a[0]->menu->selection==3);
    SendMessageW(a[0]->window,WM_CHAR,'5',0);key(a[0],VK_HOME);SendMessageW(a[0]->window,WM_CHAR,'3',0);
    key(a[0],VK_END);key(a[0],VK_RETURN);CHECK(a[0]->menu->multiplayer.kills==35 && a[0]->menu->selection==4);
    page_row(a[0],SSA_MENU_HOST,6);strcpy(a[0]->menu->multiplayer.port,"24791");a[0]->menu->multiplayer.players=2;
    page_row(a[0],SSA_MENU_HOST_SETTINGS,0);photo(a[0],L"build/net-check/menu-host-settings.bmp");
    page_row(a[0],SSA_MENU_HOST,6);a[0]->menu->multiplayer.rules=SSA_ARENA_RULES_ALL;
    /* Hosting must use the edited rules and port, while an unfinished Join
     * address stays a draft and never replaces the valid saved address. */
    strcpy(a[0]->menu->multiplayer.address,"999.");
    char saved_join_address[16];memcpy(saved_join_address,a[0]->multiplayer.address,sizeof saved_join_address);
    photo(a[0],L"build/net-check/menu-host.bmp");key(a[0],VK_RETURN);CHECK(a[0]->arena && a[0]->menu->page==SSA_MENU_LOBBY);
    CHECK(!strcmp(a[0]->menu->multiplayer.address,"999.") && !strcmp(a[0]->multiplayer.address,saved_join_address));
    CHECK(a[0]->arena_port==24791 && a[0]->multiplayer.players==2 && a[0]->multiplayer.kills==35 && a[0]->multiplayer.rules==SSA_ARENA_RULES_ALL);
    {SsaMultiplayerConfig saved=a[0]->multiplayer;ssa_multiplayer_defaults(&a[0]->multiplayer);
        CHECK(multiplayer_read(a[0]) && ssa_multiplayer_equal(&saved,&a[0]->multiplayer));}
    photo(a[0],L"build/net-check/menu-lobby.bmp");key(a[0],VK_ESCAPE);CHECK(!a[0]->arena && a[0]->menu->page==SSA_MENU_MULTIPLAYER);
    page_row(a[0],SSA_MENU_HOST,6);key(a[0],VK_RETURN);CHECK(a[0]->arena);
    key(a[0],VK_RETURN);CHECK(a[0]->menu_active && !a[0]->menu->net_can_start);
    for(i=0;i<2;++i){InitializeCriticalSection(&a[i]->audio.mutex);a[i]->audio.synchronized=1;
        CHECK(ssa_audio_init(&a[i]->audio.mixer,rom,0x800000,48000)==1);}
    page_row(a[1],SSA_MENU_JOIN,2);strcpy(a[1]->menu->multiplayer.port,"24791");
    strcpy(a[1]->menu->multiplayer.address,"999.");key(a[1],VK_RETURN);
    CHECK(!a[1]->arena && !a[1]->coop.lobby && a[1]->menu->net_status[0]);
    strcpy(a[1]->menu->multiplayer.address,"127.0.0.1");a[1]->menu->net_status[0]=0;
    photo(a[1],L"build/net-check/menu-join.bmp");key(a[1],VK_RETURN);CHECK(a[1]->arena);
    deadline=GetTickCount64()+5000;while(GetTickCount64()<deadline && (a[0]->menu->net_roster_count!=2 || a[1]->menu->net_roster_count!=2 || strcmp(a[0]->menu->net_names[1],"Sam 1") || strcmp(a[1]->menu->net_names[0],"Bri"))){CHECK(multiplayer_poll(a[0]) && multiplayer_poll(a[1]));Sleep(1);}
    CHECK(ssa_arena_info(a[0]->arena).connected==2);
    for(i=0;i<2;++i){CHECK(a[i]->menu->net_roster_count==2 && !strcmp(a[i]->menu->net_names[0],"Bri") && !strcmp(a[i]->menu->net_names[1],"Sam 1"));
        CHECK(a[i]->menu->net_colors[0]==4 && a[i]->menu->net_colors[1]==15);}
    photo(a[0],L"build/net-check/lobby-roster-host.bmp");photo(a[1],L"build/net-check/lobby-roster-guest.bmp");
    {SsaMenu *m=a[0]->menu;unsigned saved=m->net_roster_count;m->net_roster_count=16;
        for(i=2;i<16;++i){snprintf(m->net_names[i],25,"Player %u",i+1);m->net_colors[i]=(uint8_t)i;}
        memcpy(m->net_names[2],"WWWWWWWWWWWWWWWWWWWWWWWW",25);m->net_colors[2]=0;
        photo(a[0],L"build/net-check/lobby-roster-16.bmp");m->net_roster_count=saved;}

    CHECK(!a[0]->menu->net_can_start && a[0]->menu->net_countdown==10 && !a[0]->arena_transition);
    key(a[0],VK_RETURN);CHECK(a[0]->menu_active && a[0]->menu->net_countdown==10);
    photo(a[0],L"build/net-check/menu-countdown.bmp");
    deadline=GetTickCount64()+12000;while(GetTickCount64()<deadline && (!a[0]->arena_transition || !a[1]->arena_transition)){
        CHECK(multiplayer_poll(a[0]) && multiplayer_poll(a[1]));Sleep(5);}
    for(i=0;i<2;++i){CHECK(a[i]->arena_transition==1 && a[i]->audio.mixer.starts==11);
        a[i]->audio.synchronized=0;DeleteCriticalSection(&a[i]->audio.mutex);memset(&a[i]->audio.mixer,0,sizeof a[i]->audio.mixer);}
    CHECK(a[0]->menu_active);fade_check(a[0]);
    deadline=GetTickCount64()+10000;while(GetTickCount64()<deadline){CHECK(multiplayer_poll(a[0]) && multiplayer_poll(a[1]));
        for(i=0;i<2;++i)if(a[i]->arena_transition==1)CHECK(multiplayer_transition_tick(a[i]));
        if(!a[1]->menu_active && ssa_arena_info(a[0]->arena).state==SSA_ARENA_RUNNING && ssa_arena_info(a[1]->arena).state==SSA_ARENA_RUNNING)break;Sleep(1);}
    for(i=0;i<2;++i){CHECK(a[i]->arena_transition==2 && !a[i]->arena_transition_ticks);
        CHECK(a[i]->settings.hud_style==(i?SSA_HUD_ORIGINAL:SSA_HUD_CLASSIC) && a[i]->game->hud_style==a[i]->settings.hud_style);
        CHECK(a[i]->game->arena_rules==SSA_ARENA_RULES_ALL && a[i]->settings.jump_enabled && a[i]->settings.vertical_aim && a[i]->settings.alternate_weapons && !a[i]->settings.automap_enabled);}
    CHECK(!a[1]->menu_active && a[1]->arena_players==2 && a[1]->arena_limit==35);colors(a[0]);
    for(i=0;i<2;++i){CHECK(ssa_arena_color(a[i]->arena,0)==4 && ssa_arena_color(a[i]->arena,1)==15);a[i]->arena_test_frames=180;}
    deadline=GetTickCount64()+15000;while(GetTickCount64()<deadline && (a[0]->arena_ticks<180 || a[1]->arena_ticks<180)){
        for(i=0;i<2;++i)CHECK(multiplayer_tick(a[i])>=0);Sleep(1);}
    CHECK(a[0]->arena_ticks==180 && a[1]->arena_ticks==180 && !a[0]->arena_transition && !a[1]->arena_transition);
    for(i=0;i<2;++i){CHECK(a[i]->game->player_colors[0]==4 && a[i]->game->player_colors[1]==15);CHECK(!IsWindowVisible(a[i]->window));
        CHECK(!strcmp(a[i]->game->player_names[0],"Bri") && !strcmp(a[i]->game->player_names[1],"Sam 1"));
        resident_arena(a[i],a[1-i]);uint32_t checksum=ssa_native_game_arena_checksum(a[i]->game);
        for(t=0;t<(a[i]->vulkan?3u:2u);++t){a[i]->original_renderer=t==SSA_RENDER_GBA;a[i]->settings.renderer=t;CHECK(render(a[i]));
            CHECK(a[i]->bitmap.bmiHeader.biWidth==(t==SSA_RENDER_GBA?240:360));
            if(t==SSA_RENDER_VULKAN)CHECK(a[i]->renderer.hardware && a[i]->settings.renderer==SSA_RENDER_VULKAN);
            CHECK(ssa_native_game_arena_checksum(a[i]->game)==checksum);}
        /* Keep the following pause fixture's original GBA input configuration. */
        a[i]->original_renderer=1;a[i]->settings.renderer=SSA_RENDER_GBA;CHECK(render(a[i]));}
    remapped_arena_controls(a[0]);
    {unsigned held=a[0]->arena_score_keys;a[0]->arena_score_keys=0;
        for(t=0;t<2;++t){a[0]->original_renderer=t;a[0]->settings.renderer=t?SSA_RENDER_GBA:SSA_RENDER_SOFTWARE;
            photo(a[0],t?L"build/net-check/arena-classic-gba.bmp":L"build/net-check/arena-classic-software.bmp");}
        a[0]->arena_score_keys=held;}
    for(i=0;i<2;++i){a[i]->arena_test_done=0;a[i]->arena_test_frames=i?10000:0;}
    /* Exercise the production audio-command path without an audible device. */
    InitializeCriticalSection(&a[0]->audio.mutex);a[0]->audio.synchronized=1;a[0]->no_music=0;
    CHECK(ssa_audio_init(&a[0]->audio.mixer,rom,0x800000,48000)==1);
    CHECK(ssa_audio_music(&a[0]->audio.mixer,2,a[0]->level)==1);
    music=a[0]->audio.mixer.players[0];music_state=a[0]->audio.mixer.music;CHECK(music.active);
    a[0]->game->arena_requested_weapon=2;
    /* The real Escape/release path must leave accepted commands canonical
     * until both peers consume the host's disabled input sample. */
    for(i=0;i<2;++i){SsaWeaponRuntime *w=a[i]->game->game.weapons[0];
        w->fire_pending_weapon=2;w->time_strike_empty_pending=1;w->colt_pair_pending=1;}
    a[0]->arena_transition=2;a[0]->arena_transition_ticks=1; /* Pause ends an incoming reveal. */
    pause_key(a[0],VK_ESCAPE);CHECK(a[0]->screen_active && !a[0]->arena_transition && !a[0]->arena_transition_ticks && a[0]->arena && !a[0]->arena_score_keys && !a[0]->game->arena_requested_weapon);
    for(i=0;i<2;++i){SsaWeaponRuntime *w=a[i]->game->game.weapons[0];
        CHECK(w->fire_pending_weapon==2 && w->time_strike_empty_pending==1 && w->colt_pair_pending==1);}
    CHECK(ssa_native_game_arena_checksum(a[0]->game)==ssa_native_game_arena_checksum(a[1]->game));
    CHECK(!a[0]->screen_backdrop && !(a[0]->game->frame_game.flags&1));
    CHECK(!memcmp(&music,&a[0]->audio.mixer.players[0],sizeof music) && !memcmp(&music_state,&a[0]->audio.mixer.music,sizeof music_state));
    /* A local pause keeps both peers advancing and submits neutral controls. */
    deadline=GetTickCount64()+10000;
    while(GetTickCount64()<deadline && (a[0]->arena_ticks<300 || a[1]->arena_ticks<300)){
        for(i=0;i<2;++i){
            if(a[i]->arena_ticks<300)CHECK(multiplayer_tick(a[i])>=0);
            else CHECK(ssa_arena_poll(a[i]->arena,GetTickCount64())>=0); /* Release the slower peer's final verified tick. */
        }
        CHECK(!(a[0]->game->frame_game.flags&1) && !(a[1]->game->frame_game.flags&1));Sleep(1);
    }
    if(a[0]->arena_ticks!=300 || a[1]->arena_ticks!=300 || !a[0]->screen_active)
        fprintf(stderr,"pause progress: ticks %u/%u screen %u states %u/%u done %llu/%llu\n",a[0]->arena_ticks,a[1]->arena_ticks,a[0]->screen_active,
            ssa_arena_info(a[0]->arena).state,ssa_arena_info(a[1]->arena).state,
            (unsigned long long)a[0]->arena_test_done,(unsigned long long)a[1]->arena_test_done);
    CHECK(a[0]->arena_ticks==300 && a[1]->arena_ticks==300 && a[0]->screen_active);
    for(i=0;i<2;++i){SsaWeaponRuntime *w=a[i]->game->game.weapons[0];
        CHECK(!w->fire_pending_weapon && !w->time_strike_empty_pending && !w->colt_pair_pending);}
    CHECK(a[0]->intermission->frame>=120);
    CHECK(ssa_native_game_arena_checksum(a[0]->game)==ssa_native_game_arena_checksum(a[1]->game));
    CHECK(!a[0]->game->arena_input[0].keys && !a[0]->game->arena_input[0].held && !a[0]->game->arena_input[0].pressed && !a[0]->game->arena_weapon[0]);
    if(!a[0]->vulkan)a[0]->vulkan=ssa_vulkan_open();
    for(t=0;t<(a[0]->vulkan?4u:3u);++t){const uint32_t *live;uint32_t *expected;size_t count;
        a[0]->original_renderer=t==1;a[0]->settings.renderer=t==1?SSA_RENDER_GBA:t==3?SSA_RENDER_VULKAN:SSA_RENDER_SOFTWARE;
        a[0]->smoke_presentation=t==3;
        a[0]->render_width=t>=2?600:360;a[0]->render_height=t>=2?400:240;
        SceneRenderRequest request=scene_request(a[0],a[0]->game,a[0]->presentation_alpha);
        CHECK(render_scene(a[0],&request) && display_readback(a[0]));
        CHECK(a[0]->screen_width==(t==1?240:t>=2?600:360));
        if(t==3)CHECK(a[0]->renderer.hardware && a[0]->settings.renderer==SSA_RENDER_VULKAN);
        live=t==1?a[0]->game->rgb888:a[0]->renderer.pixels;count=(size_t)a[0]->screen_width*a[0]->screen_height;
        expected=malloc(count*sizeof(*expected));CHECK(expected);
        CHECK(ssa_intermission_overlay(a[0]->intermission,live,a[0]->screen_width,a[0]->screen_height,expected)==1);
        if(t==3){
            HDC dc=GetDC(a[0]->window);SsaVulkanTiming before=ssa_vulkan_timing(a[0]->vulkan);
            CHECK(dc && render(a[0]) && a[0]->renderer.device_frame==SSA_PC_FRAME_DEVICE && present(a[0],dc));
            SsaVulkanTiming after=ssa_vulkan_timing(a[0]->vulkan);
            CHECK(after.materialize_bytes==before.materialize_bytes && after.present_upload_bytes==before.present_upload_bytes);
            CHECK(after.resident_frames==before.resident_frames+1);ReleaseDC(a[0]->window,dc);
        }else CHECK(render(a[0]));
        CHECK(display_readback(a[0]) && !memcmp(expected,display_pixels(a[0]),count*sizeof(*expected)));free(expected);
    }
    a[0]->smoke_presentation=0;photo(a[0],L"build/net-check/multiplayer-pause.bmp");
    pause_key(a[0],VK_ESCAPE);CHECK(multiplayer_tick(a[0])>=0 && !a[0]->screen_active && a[0]->arena);
    CHECK(!memcmp(&music,&a[0]->audio.mixer.players[0],sizeof music) && !memcmp(&music_state,&a[0]->audio.mixer.music,sizeof music_state));
    {int16_t pcm[1600];CHECK(ssa_audio_render(&a[0]->audio.mixer,pcm,800)==1 && !a[0]->audio.mixer.players[0].paused && a[0]->audio.mixer.frames==800);}
    /* Withhold the other player's commands. The production arena poll must
     * leave this client's music/SFX transport free to run at its own rate. */
    {unsigned frames=a[0]->arena_test_frames,tick=a[0]->arena_ticks;uint64_t done=a[0]->arena_test_done;
        uint64_t cursor=a[0]->audio.mixer.frames;int16_t pcm[1600];
        a[0]->arena_test_frames=0;a[0]->arena_test_done=0;
        /* arena_session permits four submitted commands ahead of simulation.
         * Drain that existing pipeline before measuring the stationary wait. */
        uint64_t settle=GetTickCount64()+50;
        while(GetTickCount64()<settle){int result=multiplayer_tick(a[0]);
            if(result<0 || a[0]->arena_ticks>a[1]->arena_ticks+4)fprintf(stderr,"audio wait settle: result=%d ticks=%u baseline=%u peer=%u state=%u failure=%s\n",
                result,a[0]->arena_ticks,tick,a[1]->arena_ticks,ssa_arena_info(a[0]->arena).state,ssa_arena_failure_message(a[0]->arena));
            CHECK(result>=0 && a[0]->arena_ticks<=a[1]->arena_ticks+4);Sleep(1);}
        tick=a[0]->arena_ticks;
        for(unsigned block=0;block<120;++block){
            CHECK(multiplayer_tick(a[0])>=0 && a[0]->arena_ticks==tick);
            CHECK(ssa_audio_render(&a[0]->audio.mixer,pcm,800)==1 && !a[0]->audio.mixer.players[0].paused);
        }
        CHECK(a[0]->audio.mixer.frames==cursor+96000);
        a[0]->arena_test_frames=frames;a[0]->arena_test_done=done;
        puts("PASS deathmatch local audio: 96000 frames during withheld peer commands");
    }
    a[0]->audio.synchronized=0;DeleteCriticalSection(&a[0]->audio.mutex);
    large_mouse_motion(a);
    /* Opening also works for dead players and after a match result. */
    {int health=a[0]->game->players[0].inventory.health;unsigned finished=a[0]->game->finished;
        a[0]->game->players[0].inventory.health=0;a[0]->game->finished=1;
        pause_key(a[0],'P');CHECK(a[0]->screen_active);
        a[0]->game->players[0].inventory.health=health;a[0]->game->finished=finished;
    }
    pause_key(a[0],VK_DOWN);CHECK(intermission_tick(a[0]));
    pause_key(a[0],VK_RETURN);CHECK(intermission_tick(a[0]) && a[0]->intermission->pause.selection==3);
    pause_key(a[0],VK_ESCAPE);CHECK(intermission_tick(a[0]) && !a[0]->intermission->pause.selection);
    pause_key(a[0],VK_DOWN);CHECK(intermission_tick(a[0]));pause_key(a[0],VK_RETURN);CHECK(intermission_tick(a[0]));
    pause_key(a[0],VK_UP);CHECK(intermission_tick(a[0]));pause_key(a[0],VK_RETURN);CHECK(multiplayer_tick(a[0])==0);
    CHECK(!a[0]->arena && a[0]->menu_active && ssa_settings_equal(&a[0]->settings,&settings));
    CHECK(!a[0]->screen_active && !a[0]->screen_pixels && !a[0]->intermission);
    /* A disconnect clears an open local menu too. */
    pause_key(a[1],'P');CHECK(a[1]->screen_active);
    deadline=GetTickCount64()+2000;
    while(GetTickCount64()<deadline && ssa_arena_info(a[1]->arena).state!=SSA_ARENA_FAILED){(void)ssa_arena_poll(a[1]->arena,GetTickCount64());Sleep(1);}
    CHECK(ssa_arena_info(a[1]->arena).failure==SSA_ARENA_FAILURE_LEFT);
    CHECK(multiplayer_leave(a[1],ssa_arena_failure_message(a[1]->arena)));
    CHECK(!strcmp(a[1]->menu->net_status,"A player disconnected.") && a[1]->menu->page==SSA_MENU_MULTIPLAYER);
    CHECK(!a[1]->screen_active && !a[1]->screen_pixels && !a[1]->intermission);
    /* Minimum one enables solo Start, but still requires a click/countdown. */
    page_row(a[0],SSA_MENU_HOST,6);a[0]->menu->multiplayer.players=16;a[0]->menu->multiplayer.min_players=1;
    key(a[0],VK_RETURN);CHECK(a[0]->menu_active && !a[0]->arena_transition && a[0]->menu->net_can_start && !a[0]->menu->net_countdown);
    key(a[0],VK_RETURN);CHECK(a[0]->menu_active && a[0]->menu->net_countdown==10 && !a[0]->arena_transition);
    CHECK(multiplayer_leave(a[0],NULL));
    /* Reach the win hook through a controlled frag-limit state. Results replace
     * local pause, remain open without Tab, and keep contributing neutral ticks. */
    for(i=0;i<2;++i){App *p=a[i];SsaSettings saved=p->settings;int32_t x,y;unsigned frame;
        p->arena_test_frames=0;p->arena_test_done=0;p->no_music=1;
        p->arena=ssa_arena_host(0,SSA_ARENA_PROTOCOL,1,12,1,GetTickCount64());CHECK(p->arena);
        CHECK(ssa_arena_set_name(p->arena,"ZynChroMaTiK")==1 && ssa_arena_set_color(p->arena,4)==1);
        CHECK(multiplayer_load(p) && p->arena);
        deadline=GetTickCount64()+5000;
        while(GetTickCount64()<deadline && p->arena_ticks<31){CHECK(multiplayer_tick(p)>=0);Sleep(1);}
        CHECK(p->arena_ticks>=31 && !p->arena_transition);
        pause_key(p,'P');CHECK(p->screen_active);
        p->game->frags[0]=1;p->game->damage.winner=1;
        deadline=GetTickCount64()+5000;
        while(GetTickCount64()<deadline && !p->arena_results){CHECK(multiplayer_tick(p)>=0);Sleep(1);}
        CHECK(p->arena_results && p->game->finished && (p->game->frame_game.flags&1));
        CHECK(!p->screen_active && !p->screen_pixels && !p->intermission && !p->captured);
        pause_key(p,VK_TAB);pause_key(p,'P');SendMessageW(p->window,WM_LBUTTONDOWN,0,0);
        CHECK(p->arena_results && !p->arena_score_keys && !p->screen_active && !p->captured);
        x=p->game->players[0].entity.body.x;y=p->game->players[0].entity.body.y;frame=p->arena_ticks;
        deadline=GetTickCount64()+5000;
        while(GetTickCount64()<deadline && p->arena_ticks<frame+5){CHECK(multiplayer_tick(p)>=0);Sleep(1);}
        CHECK(p->arena_ticks>=frame+5 && p->game->players[0].entity.body.x==x && p->game->players[0].entity.body.y==y);
        CHECK(!p->game->arena_input[0].enabled && !p->game->arena_input[0].held && !p->game->arena_weapon[0]);
        for(t=0;t<(p->vulkan?3u:2u);++t){
            p->original_renderer=t==0;p->settings.renderer=t==0?SSA_RENDER_GBA:t==2?SSA_RENDER_VULKAN:SSA_RENDER_SOFTWARE;
            p->smoke_presentation=t==2;photo(p,t==0?L"build/net-check/multiplayer-results-gba.bmp":t==1?L"build/net-check/multiplayer-results-software.bmp":L"build/net-check/multiplayer-results-vulkan.bmp");
        }
        p->smoke_presentation=0;
        if(!i){SsaNetricsaScore rows[16]={0};uint32_t pixels[38400]={0};BITMAPINFO bitmap=p->bitmap;unsigned j;
            for(j=0;j<16;++j){rows[j].player=j;rows[j].color=j;rows[j].kills=16-j;rows[j].deaths=j;
                snprintf(rows[j].name,sizeof rows[j].name,"Player %u",j+1);}
            memcpy(rows[0].name,"WWWWWWWWWWWWWWWWWWWWWWWW",25);
            CHECK(ssa_netricsa_match_results(p->netricsa,rows,16,0,0,pixels,240,160)==-1);
            CHECK(ssa_netricsa_match_results(p->netricsa,rows,16,0,17,pixels,240,160)==-1);
            CHECK(ssa_netricsa_match_results(p->netricsa,rows,16,0,1,pixels,240,160)==1);
            bitmap.bmiHeader.biWidth=240;bitmap.bmiHeader.biHeight=-160;
            CHECK(snapshot_surface(L"build/net-check/multiplayer-results-16.bmp",&bitmap,pixels));
        }
        pause_key(p,i?VK_ESCAPE:VK_RETURN);CHECK(p->arena_leave_requested && multiplayer_poll(p));
        CHECK(!p->arena && !p->arena_results && p->menu_active && p->menu->page==SSA_MENU_MULTIPLAYER);
        CHECK(ssa_settings_equal(&p->settings,&saved));
    }
    for(i=0;i<2;++i){release(a[i]);DestroyWindow(a[i]->window);a[i]->window=NULL;ssa_native_game_free(a[i]->game);free(a[i]->game);ssa_pc_renderer_free(&a[i]->renderer);
        ssa_vulkan_close(a[i]->vulkan);free(a[i]->menu);free(a[i]->netricsa);if(a[i]->back_dc){SelectObject(a[i]->back_dc,a[i]->back_original);DeleteObject(a[i]->back_bitmap);DeleteDC(a[i]->back_dc);}free(a[i]);}
    UnregisterClassW(CLASS_NAME,wc.hInstance);free(rom);printf("Resident arena checks: %u\n",resident_checks);puts("PASS hidden Windows multiplayer menus: host/join/cancel, solo/two-player start, identity/colors, 300 synchronized ticks including live local pause, resize/resume/quit/disconnect");return 0;
}
