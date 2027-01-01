/* Hidden native windows drive the same menu and owner as the launcher. */
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <commdlg.h>
#include <wchar.h>
#include "ssa/coop_preview.h"
#include "ssa/runtime_mod.h"
#include "ssa/native_game.h"
#include "ssa/pc_renderer.h"
static int guarded_native_draw(SsaNativeGame *);
static int guarded_pc_draw(SsaPcRenderer *,const SsaNativeGame *);
static int frontend_preview_load(void *,SsaCoopPreview *,const void *,size_t);
static int frontend_preview_controlled(void *,SsaCoopPreview *,const void *,size_t,const SsaLoadControl *);
static int frontend_mod_load(void *,SsaRuntimeMod *,const void *,size_t,const uint8_t *,size_t,const SsaLoadControl *);
static int frontend_prepare(void *,const SsaCampaignPreview *,const SsaSoundBank *,const SsaMusicReplacements *,unsigned,unsigned,uint8_t **,size_t *,const SsaLoadControl *);
static int frontend_original(void *,const uint8_t *,size_t,unsigned,uint8_t **,size_t *,const SsaLoadControl *);
static wchar_t **arguments;
#define ssa_coop_preview_load(out,data,size) frontend_preview_load(a,out,data,size)
#define ssa_coop_preview_load_controlled(out,data,size,control) frontend_preview_controlled(a,out,data,size,control)
#define ssa_runtime_mod_load_controlled(out,data,size,rom,rom_size,control) frontend_mod_load(a,out,data,size,rom,rom_size,control)
#define ssa_coop_preview_prepare(c,s,m,n,start,out,size,control) frontend_prepare(a,c,s,m,n,start,out,size,control)
#define ssa_coop_preview_original(rom,size,n,out,length,control) frontend_original(a,rom,size,n,out,length,control)
static HWND controls_test_focus;
static HWND controls_test_foreground(void){return controls_test_focus?controls_test_focus:GetForegroundWindow();}
#define GetForegroundWindow controls_test_foreground
#define wmain embedded_coop_frontend
#define ssa_native_game_draw guarded_native_draw
#define ssa_pc_renderer_draw guarded_pc_draw
#include "../platform/win32/game.c"
#undef wmain
#undef GetForegroundWindow
#undef ssa_coop_preview_load
#undef ssa_coop_preview_load_controlled
#undef ssa_runtime_mod_load_controlled
#undef ssa_coop_preview_prepare
#undef ssa_coop_preview_original
#undef ssa_native_game_draw
#undef ssa_pc_renderer_draw
#define CHECK(x) do{if(!(x)){fprintf(stderr,"frontend line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static App *draw_app;
static SsaNativeGame *draw_world,*draw_parked;
static unsigned draw_menu,borrow_checks,fail_native;
static double draw_alpha;
static void check_draw_owner(const SsaNativeGame *world)
{
    if(!draw_app)return;
    CHECK(world==draw_world && draw_app->game==draw_parked);
    CHECK(draw_app->menu_active==draw_menu && draw_app->presentation_alpha==draw_alpha);
    ++borrow_checks;
}
static int guarded_native_draw(SsaNativeGame *world)
{check_draw_owner(world);return fail_native?-1:ssa_native_game_draw(world);}
static int guarded_pc_draw(SsaPcRenderer *renderer,const SsaNativeGame *world)
{check_draw_owner(world);return ssa_pc_renderer_draw(renderer,world);}
static App *lobby_apps[2];
static unsigned slow_catalog,slow_injected,progression_only;
static int lobby_load_progress(void *context){
    /* These two frontends share a test thread. Keep their independent socket
     * owners serviced during synchronous package validation, as separate game
     * processes would be. Never advance either game or consume checked input. */
    for(unsigned j=0;j<2;++j)if(lobby_apps[j] && lobby_apps[j]!=context && lobby_apps[j]->coop.lobby)
        CHECK(ssa_coop_lobby_poll(lobby_apps[j]->coop.lobby,GetTickCount64())>=0);
    return 1;
}
typedef struct FrontendLoad {void *app;const SsaLoadControl *parent;} FrontendLoad;
static int frontend_load_continue(void *context){FrontendLoad *load=context;
    return lobby_load_progress(load->app) && ssa_load_continue(load->parent);
}
static int frontend_preview_controlled(void *app,SsaCoopPreview *out,const void *data,size_t size,const SsaLoadControl *parent){
    FrontendLoad load={app,parent};SsaLoadControl control={frontend_load_continue,&load};
    if(slow_catalog && !slow_injected && app==lobby_apps[1] && lobby_apps[1]->coop.lobby){
        slow_injected=1;uint64_t start=GetTickCount64();
        while(GetTickCount64()-start<11000){CHECK(frontend_load_continue(&load));Sleep(10);}
        fprintf(stderr,"Slow guest admission: %llu ms; guest state %u; host connected %u\n",
            (unsigned long long)(GetTickCount64()-start),ssa_coop_lobby_info(lobby_apps[1]->coop.lobby).state,
            ssa_coop_lobby_info(lobby_apps[0]->coop.lobby).connected);
    }
    int result=ssa_coop_preview_load_controlled(out,data,size,&control);
    CHECK(lobby_load_progress(app));return result;
}
static int frontend_preview_load(void *app,SsaCoopPreview *out,const void *data,size_t size){return frontend_preview_controlled(app,out,data,size,NULL);}
static int frontend_mod_load(void *app,SsaRuntimeMod *out,const void *data,size_t size,const uint8_t *rom,size_t rom_size,const SsaLoadControl *parent){
    FrontendLoad load={app,parent};SsaLoadControl control={frontend_load_continue,&load};
    return ssa_runtime_mod_load_controlled(out,data,size,rom,rom_size,&control);
}
static int frontend_prepare(void *app,const SsaCampaignPreview *campaign,const SsaSoundBank *sound,const SsaMusicReplacements *music,unsigned players,unsigned start,uint8_t **out,size_t *size,const SsaLoadControl *parent){
    FrontendLoad load={app,parent};SsaLoadControl control={frontend_load_continue,&load};
    return ssa_coop_preview_prepare(campaign,sound,music,players,start,out,size,&control);
}
static int frontend_original(void *app,const uint8_t *rom,size_t size,unsigned players,uint8_t **out,size_t *length,const SsaLoadControl *parent){
    FrontendLoad load={app,parent};SsaLoadControl control={frontend_load_continue,&load};
    return ssa_coop_preview_original(rom,size,players,out,length,&control);
}
static void press(App *p,unsigned k){
    SendMessageW(p->window,WM_KEYDOWN,k,0);SendMessageW(p->window,WM_KEYUP,k,0);
}
static void menu_key(App *p,unsigned k){
    CHECK(!p->coop.owner);
    press(p,k);
    CHECK(ssa_menu_step_input(p->menu,p->menu_pressed,0)==1);p->menu_pressed=0;
    CHECK(menu_action(p));
    if(!p->coop.owner)CHECK(ssa_menu_step(p->menu,0)==1 && render(p));
}
static void photo(App *p,const wchar_t *suffix){
    if(!arguments[5])return;
    wchar_t path[32768];_snwprintf(path,32768,L"%s.%s.bmp",arguments[5],suffix);
    CHECK(ssa_menu_step(p->menu,0)==1 && render(p));
    CHECK(display_source(p)==DISPLAY_NATIVE && display_pixels(p)==p->game->rgb888);
    CHECK(snapshot(p,path));
}
static unsigned renderer_checks,resident_checks;
static void session_prompts(App *p){
    CoopFrontend *c=&p->coop;
    SsaCoopCheckedInfo saved=c->info;
    unsigned playing=c->playing,dead=c->dead;
    uint64_t progress=c->progress_at;
    SsaMenu *menu=malloc(sizeof *menu);CHECK(menu);*menu=*p->menu;
    for(unsigned j=0;j<7;++j){
        c->playing=j!=0;c->info.state=j==0?SSA_CHECKED_ADMITTING:j==1?SSA_CHECKED_FATAL:
            j<4?SSA_CHECKED_EXIT:j==4?SSA_CHECKED_COMPLETE:SSA_CHECKED_INPUT;
        c->info.voted=j==3;c->info.current.map=j==3?p->menu->coop.maps-1:0;
        c->info.rejected=j==2;c->progress_at=GetTickCount64();c->dead=j==5;
        c->error=j==6?"Peer timed out. Check address and port.":NULL;
        CHECK(window_status(p)==1 && !memcmp(menu,p->menu,sizeof *menu));
        const SsaUiOverlay *layer=&p->status_layer;
        unsigned opaque=0,white=0,green=0;
        for(unsigned at=0;at<38400;++at){
            unsigned pixel=layer->pixels[at];
            opaque+=!!(pixel&0x1000000);white+=(pixel&0xffffff)==0xffffff;
            green+=((pixel>>8)&255)>128 && ((pixel>>16)&255)<64;
        }
        CHECK(opaque==224*(j==5?32:80) && (white || green));
        if(arguments[5]){
            wchar_t path[32768];BITMAPINFO info=p->bitmap;
            info.bmiHeader.biWidth=240;info.bmiHeader.biHeight=-160;
            _snwprintf(path,32768,L"%s.prompt-%u.bmp",arguments[5],j);
            CHECK(snapshot_surface(path,&info,layer->pixels));
        }
    }
    free(menu);c->error=NULL;c->info=saved;c->playing=playing;c->dead=dead;c->progress_at=progress;
}
static int renderer_matrix(void *context,SsaNativeGame *world){
    App *p=context;SsaSettings saved=p->settings;uint32_t tick=world->frame_game.counter;
    unsigned balance=world->damage.alternate_balance;
    unsigned appearance=p->coop.colors[0];
    p->coop.launch_fade=0;
    if(!renderer_checks){
        session_prompts(p);
        unsigned state=p->coop.info.state,playing=p->coop.playing,scores=p->coop.score_keys;
        p->coop.playing=1;p->coop.info.state=SSA_CHECKED_INPUT;
        SendMessageW(p->window,WM_KEYDOWN,VK_TAB,0);CHECK(p->coop.score_keys&1);
        p->coop.info.state=SSA_CHECKED_EXIT;SendMessageW(p->window,WM_KEYUP,VK_TAB,0);CHECK(!(p->coop.score_keys&1));
        p->coop.info.state=SSA_CHECKED_INPUT;SendMessageW(p->window,WM_KEYDOWN,'N',0);CHECK(p->coop.score_keys&2);
        p->coop.info.state=SSA_CHECKED_FATAL;SendMessageW(p->window,WM_KEYUP,'N',0);CHECK(!(p->coop.score_keys&2));
        p->coop.info.state=state;p->coop.playing=playing;p->coop.score_keys=scores;
    }
    draw_app=p;draw_world=world;draw_parked=p->game;draw_menu=p->menu_active;draw_alpha=p->presentation_alpha;
    uint32_t parked_digest=ssa_native_game_arena_checksum(draw_parked),world_digest=ssa_native_game_arena_checksum(world);
    for(unsigned effects=0;effects<2;++effects)for(unsigned r=0;r<(p->vulkan?3u:2u);++r){
        p->settings.renderer=r;p->original_renderer=r==SSA_RENDER_GBA;
        p->settings.surface_decals=p->settings.water_reflections=p->settings.godrays=p->settings.sprite_shadows=effects;
        p->settings.weapon_bobbing=p->settings.mipmaps=p->settings.keep_corpses=effects;
        p->settings.alternate_balance=effects;
        p->settings.hud_style=effects;p->settings.fov_offset=effects?30:10;
        p->settings.vulkan_antialiasing=p->settings.vulkan_anisotropic=p->settings.vulkan_ambient_occlusion=effects;
        p->settings.vulkan_motion_blur=0; /* Real-time blur is not an exact cross-run oracle. */
        p->coop.colors[0]=(uint8_t)(effects?16:3);
        CHECK(coop_draw(p,world));CHECK(world->frame_game.counter==tick);
        CHECK(world->player_colors[0]==(effects?16:3));
        CHECK(world->damage.alternate_balance==balance);
        CHECK(world->surface_decals_enabled==effects && world->water_reflections==effects && world->godrays_enabled==effects);
        CHECK(world->sprite_shadows_enabled==effects && world->weapon_bobbing==effects && world->keep_corpses==effects);
        CHECK(world->mipmaps==(effects || r==SSA_RENDER_GBA) && world->hud_style==effects && world->fov_offset==p->settings.fov_offset);
        CHECK(world->vulkan_features==(r==SSA_RENDER_VULKAN && effects?7u:0u));
        CHECK(p->game==draw_parked && p->menu_active==draw_menu && p->presentation_alpha==draw_alpha);
        CHECK(ssa_native_game_arena_checksum(world)==world_digest && ssa_native_game_arena_checksum(draw_parked)==parked_digest);
        CHECK(p->bitmap.bmiHeader.biWidth==(r==SSA_RENDER_GBA?240:320));
        CHECK(display_source(p)==(r==SSA_RENDER_GBA?DISPLAY_NATIVE:DISPLAY_PC));
        if(r==SSA_RENDER_GBA){
            CHECK(display_source(p)==DISPLAY_NATIVE && !memcmp(draw_parked->rgb888,world->rgb888,sizeof world->rgb888));
            fail_native=1;CHECK(!coop_draw(p,world));fail_native=0;
            CHECK(p->game==draw_parked && p->menu_active==draw_menu && p->presentation_alpha==draw_alpha);
        }
        if(r==SSA_RENDER_VULKAN){
            CHECK(p->renderer.hardware && p->settings.renderer==SSA_RENDER_VULKAN);
            size_t count=(size_t)p->renderer.width*p->renderer.height;uint32_t *reference=malloc(count*4);CHECK(reference);
            memcpy(reference,p->renderer.pixels,count*4);unsigned smoke=p->smoke_presentation;
            uint32_t checksum=ssa_native_game_arena_checksum(world);HDC dc=GetDC(p->window);CHECK(dc);
            p->smoke_presentation=1;
            for(unsigned n=0;n<4;++n){
                SsaVulkanTiming before=ssa_vulkan_timing(p->vulkan);uint64_t presents=p->swapchain_presents;
                if(GetTickCount64()>p->coop.progress_at+1500)fprintf(stderr,"Frozen renderer matrix elapsed beyond wait banner: %llu ms\n",(unsigned long long)(GetTickCount64()-p->coop.progress_at));
                p->coop.progress_at=GetTickCount64();
                CHECK(coop_draw(p,world) && p->renderer.device_frame==2 && present(p,dc));
                SsaVulkanTiming after=ssa_vulkan_timing(p->vulkan);
                CHECK(p->swapchain_presents==presents+1 && after.resident_frames==before.resident_frames+1);
                CHECK(after.scene_readback_bytes-before.scene_readback_bytes==after.effects_metadata_bytes-before.effects_metadata_bytes);
                if(after.materialize_bytes!=before.materialize_bytes || after.present_upload_bytes!=before.present_upload_bytes)
                    fprintf(stderr,"resident diagnostic effects%u playing%u dead%u silent%u error%s state%u menu%u screen%u elapsed%llu material%llu upload%llu\n",effects,p->coop.playing,p->coop.dead,p->coop.silent,p->coop.error?p->coop.error:"none",p->coop.info.state,p->menu_active,p->screen_active,(unsigned long long)(GetTickCount64()-p->coop.progress_at),(unsigned long long)(after.materialize_bytes-before.materialize_bytes),(unsigned long long)(after.present_upload_bytes-before.present_upload_bytes));
                CHECK(after.materialize_bytes==before.materialize_bytes && after.present_upload_bytes==before.present_upload_bytes);
                CHECK(ssa_native_game_arena_checksum(world)==checksum);++resident_checks;
            }
            CHECK(ssa_pc_renderer_readback(&p->renderer)==1 && !memcmp(reference,p->renderer.pixels,count*4));
            /* The shared scene request keeps entry fades resident and exact. */
            {uint64_t old_now=p->coop.frame_now,old_at=p->coop.launch_at;
                unsigned playing=p->coop.playing;p->coop.playing=1;
                for(unsigned phase=0;phase<2;++phase){
                    p->coop.launch_fade=2;p->coop.launch_at=1000;p->coop.frame_now=1000+phase*250;
                    p->coop.progress_at=GetTickCount64();
                    SsaVulkanTiming before=ssa_vulkan_timing(p->vulkan);
                    CHECK(coop_draw(p,world) && p->renderer.device_frame==2 && p->renderer.frame_fade_applied && present(p,dc));
                    SsaVulkanTiming after=ssa_vulkan_timing(p->vulkan);
                    if(after.materialize_bytes!=before.materialize_bytes || after.present_upload_bytes!=before.present_upload_bytes)
                    fprintf(stderr,"resident diagnostic effects%u playing%u dead%u silent%u error%s state%u menu%u screen%u elapsed%llu material%llu upload%llu\n",effects,p->coop.playing,p->coop.dead,p->coop.silent,p->coop.error?p->coop.error:"none",p->coop.info.state,p->menu_active,p->screen_active,(unsigned long long)(GetTickCount64()-p->coop.progress_at),(unsigned long long)(after.materialize_bytes-before.materialize_bytes),(unsigned long long)(after.present_upload_bytes-before.present_upload_bytes));
                CHECK(after.materialize_bytes==before.materialize_bytes && after.present_upload_bytes==before.present_upload_bytes);
                    CHECK(display_readback(p));unsigned gain=phase?127:0;
                    for(size_t at=0;at<count;++at){uint32_t rgb=reference[at];
                        uint32_t expected=((((rgb>>16)&255)*gain/255)<<16)|((((rgb>>8)&255)*gain/255)<<8)|((rgb&255)*gain/255);
                        CHECK(p->renderer.pixels[at]==expected);
                    }
                }
                p->coop.launch_fade=0;p->coop.frame_now=old_now;p->coop.launch_at=old_at;p->coop.playing=playing;
            }
            for(unsigned overlay=0;overlay<4;++overlay){
                unsigned dead=p->coop.dead,silent=p->coop.silent,leave=p->coop.confirm_leave;uint64_t progress=p->coop.progress_at;
                CHECK(coop_draw(p,world) && p->renderer.device_frame==2);
                if(!overlay)p->coop.progress_at=GetTickCount64()-1501;
                else if(overlay==1)p->coop.dead=1;
                else if(overlay==2)p->coop.silent=1;
                else p->coop.confirm_leave=1;
                SsaVulkanTiming before=ssa_vulkan_timing(p->vulkan);CHECK(present(p,dc));
                SsaVulkanTiming after=ssa_vulkan_timing(p->vulkan);
                if(overlay==3)CHECK(after.materialize_bytes==before.materialize_bytes && after.present_upload_bytes==before.present_upload_bytes);
                else CHECK(after.materialize_bytes==before.materialize_bytes+count*4 && after.present_upload_bytes>before.present_upload_bytes);
                CHECK(ssa_native_game_arena_checksum(world)==checksum);
                p->coop.dead=dead;p->coop.silent=silent;p->coop.confirm_leave=leave;p->coop.progress_at=progress;
            }
            p->smoke_presentation=smoke;free(reference);ReleaseDC(p->window,dc);
        }
        p->coop.score_keys=1;CHECK(coop_draw(p,world));
        CHECK(ssa_native_game_arena_checksum(world)==world_digest && !p->renderer.overlay);
        if(r==SSA_RENDER_VULKAN){
            size_t count=(size_t)p->renderer.width*p->renderer.height;uint32_t *copy=malloc(count*4);CHECK(copy);
            CHECK(display_readback(p));memcpy(copy,p->renderer.pixels,count*4);
            unsigned smoke=p->smoke_presentation;p->smoke_presentation=1;
            SsaVulkanTiming before=ssa_vulkan_timing(p->vulkan);HDC dc=GetDC(p->window);CHECK(dc);
            p->coop.progress_at=GetTickCount64();
            CHECK(coop_draw(p,world) && p->renderer.device_frame==2 && present(p,dc));
            SsaVulkanTiming after=ssa_vulkan_timing(p->vulkan);
            CHECK(after.materialize_bytes==before.materialize_bytes && after.present_upload_bytes==before.present_upload_bytes);
            CHECK(display_readback(p) && !memcmp(copy,p->renderer.pixels,count*4));
            p->smoke_presentation=smoke;free(copy);ReleaseDC(p->window,dc);++resident_checks;
        }
        if(renderer_checks<6 && arguments[5]){wchar_t path[32768];
            _snwprintf(path,32768,L"%s.board-e%u-r%u.bmp",arguments[5],effects,r);CHECK(snapshot(p,path));}
        p->coop.score_keys=0;
        CHECK(coop_draw(p,world) && display_readback(p));
        size_t count=(size_t)p->bitmap.bmiHeader.biWidth*(unsigned)-p->bitmap.bmiHeader.biHeight;
        uint32_t *background=malloc(count*4),*expected=malloc(count*4);CHECK(background && expected);
        memcpy(background,display_pixels(p),count*4);
        p->coop.confirm_leave=1;if(p->coop.pause)p->coop.pause->loaded=0;
        CHECK(coop_draw(p,world) && p->frame_source==(r==SSA_RENDER_GBA?DISPLAY_NATIVE:DISPLAY_PC) &&
              p->coop.pause && !p->coop.pause->game);
        CHECK(p->coop.pause->classic==(world->hud_style==SSA_HUD_CLASSIC));
        p->coop.pause->game=world;
        for(unsigned frame=0;frame<60;++frame)CHECK(ssa_intermission_step(p->coop.pause,0,0,1)==1);
        p->coop.pause->game=NULL;
        unsigned saved_smoke=p->smoke_presentation;
        if(r==SSA_RENDER_VULKAN)p->smoke_presentation=1;
        SsaVulkanTiming timing={0};
        if(r==SSA_RENDER_VULKAN)timing=ssa_vulkan_timing(p->vulkan);
        CHECK(coop_draw(p,world) && !p->coop.pause->game && !p->renderer.overlay);
        if(r==SSA_RENDER_VULKAN){
            HDC dc=GetDC(p->window);CHECK(dc && p->renderer.device_frame==SSA_PC_FRAME_DEVICE && present(p,dc));
            SsaVulkanTiming after=ssa_vulkan_timing(p->vulkan);
            CHECK(after.materialize_bytes==timing.materialize_bytes && after.present_upload_bytes==timing.present_upload_bytes);
            CHECK(after.resident_frames==timing.resident_frames+1);
            ReleaseDC(p->window,dc);++resident_checks;
        }
        p->smoke_presentation=saved_smoke;
        CHECK(p->coop.pause->hud.game_flags&0x200);
        CHECK(count==(size_t)p->screen_width*p->screen_height && display_readback(p));
        p->coop.pause->game=world;
        CHECK(ssa_intermission_overlay(p->coop.pause,background,p->screen_width,p->screen_height,expected)==1);
        p->coop.pause->game=NULL;
        CHECK(!memcmp(expected,display_pixels(p),count*4));
        unsigned glyphs=0;
        for(size_t at=0;at<count;++at)glyphs+=expected[at]!=((background[at]>>1)&0x7f7f7fu);
        CHECK(glyphs>20);free(background);free(expected);
        if(renderer_checks<6 && arguments[5]){wchar_t path[32768];
            _snwprintf(path,32768,L"%s.pause-e%u-r%u.bmp",arguments[5],effects,r);CHECK(snapshot(p,path));}
        p->coop.confirm_leave=0;p->coop.pause->loaded=0;
        CHECK(ssa_native_game_arena_checksum(world)==world_digest && ssa_native_game_arena_checksum(draw_parked)==parked_digest);
        ++renderer_checks;
    }
    p->coop.colors[0]=(uint8_t)appearance;
    p->settings=saved;p->original_renderer=saved.renderer==SSA_RENDER_GBA;
    int result=coop_draw(p,world);draw_app=NULL;return result;
}
static void type_text(App *p,const wchar_t *s){
    while(*s)SendMessageW(p->window,WM_CHAR,*s++,0);
}
static void place_player(SsaNativeGame *g,unsigned slot,int x,int y){
    SsaPlayerSpawn *p=&g->players[slot];
    CHECK(ssa_world_remove(&g->world,&p->entity)==1);
    p->entity.body.x=x*65536;p->entity.body.y=y*65536;
    p->entity.body.velocity_x=p->entity.body.velocity_y=p->entity.body.velocity_z=0;
    CHECK(ssa_world_insert(&g->world,&p->entity)==1);
    p->entity.body.z=p->entity.body.floor*65536;p->motion.velocity_z=0;
    p->motion.x=p->entity.body.x;p->motion.y=p->entity.body.y;p->motion.z=p->entity.body.z;
}
static void setup(App *p,unsigned guest,wchar_t **argv){
    p->game=calloc(1,sizeof *p->game);CHECK(p->game);
    p->difficulty=1;p->startup_test=1;p->settings=(SsaSettings)SSA_SETTINGS_DEFAULT;
    p->settings.renderer=guest?SSA_RENDER_GBA:SSA_RENDER_SOFTWARE;p->original_renderer=guest;
    p->settings.music_volume=p->settings.sound_volume=0;
    p->render_width=320;p->render_height=240;ssa_multiplayer_defaults(&p->multiplayer);
    CHECK(ssa_native_game_init_campaign(p->game,p->rom,p->rom_size,0,1,NULL)==1);
    p->bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    p->bitmap.bmiHeader.biWidth=240;p->bitmap.bmiHeader.biHeight=-160;
    p->bitmap.bmiHeader.biPlanes=1;p->bitmap.bmiHeader.biBitCount=32;
    p->window=CreateWindowExW(0,CLASS_NAME,L"Hidden co-op frontend",WS_OVERLAPPEDWINDOW,0,0,640,480,
                              NULL,NULL,GetModuleHandleW(NULL),p);CHECK(p->window);
    if(!guest)CHECK(ssa_win32_audio_open(&p->audio,p->rom,p->rom_size,0,0,1));
    else p->mute=1;
    p->vulkan=ssa_vulkan_open();
    CHECK(begin_menu(p));SsaMenu *m=p->menu;
    CHECK(p->coop.catalog.count==1 && p->coop.catalog.campaigns[0].count==12 &&
        !strcmp(p->coop.catalog.campaigns[0].title,"Serious Sam Advance"));
    for(unsigned level=0;level<12;++level)CHECK(!strcmp(p->coop.catalog.campaigns[0].levels[level],ssa_menu_level_name(m,level)));
    CHECK(coop_catalog_add_authored(p,argv[2]) && coop_catalog_add_authored(p,argv[3]));
    m->page=m->draw_page=SSA_MENU_MAIN;m->fading=m->fade_volume=m->selection=0;
    menu_key(p,VK_DOWN);menu_key(p,VK_RETURN);CHECK(m->page==SSA_MENU_MULTIPLAYER);
    {unsigned saved=p->settings.renderer,count=p->vulkan?3:2;SsaMultiplayerConfig rules=m->multiplayer;SsaCoopSetup coop=m->coop;
        m->page=m->draw_page=SSA_MENU_GRAPHICS;m->selection=1;
        for(unsigned r=0;r<count;++r){menu_key(p,VK_RIGHT);settings_change(p);CHECK(!p->failed);
            CHECK(p->original_renderer==(p->settings.renderer==SSA_RENDER_GBA));}
        CHECK(p->settings.renderer==saved && !memcmp(&coop,&m->coop,sizeof coop) && ssa_multiplayer_equal(&rules,&m->multiplayer));
        photo(p,guest?L"renderer-guest":L"renderer-host");m->page=m->draw_page=SSA_MENU_MULTIPLAYER;m->selection=0;
    }
    if(guest){
        menu_key(p,VK_RETURN);CHECK(m->page==SSA_MENU_JOIN);
        type_text(p,L"127.0.0.1");menu_key(p,VK_DOWN);type_text(p,argv[4]);menu_key(p,VK_DOWN);
        CHECK(m->selection==2 && !m->coop.friendly_fire && !p->coop.package);
    }else{
        menu_key(p,VK_DOWN);menu_key(p,VK_RETURN);CHECK(m->page==SSA_MENU_HOST_MODE);photo(p,L"host-mode");
        menu_key(p,VK_DOWN);menu_key(p,VK_RETURN);CHECK(m->page==SSA_MENU_COOP);
        CHECK(m->coop_catalog && m->coop_catalog->count==3 && m->coop.players==2);
        menu_key(p,VK_RETURN);CHECK(m->page==SSA_MENU_COOP_CAMPAIGNS);photo(p,L"campaigns");
        menu_key(p,VK_RETURN);CHECK(m->page==SSA_MENU_COOP_LEVELS);photo(p,L"advance-top");
        for(unsigned level=0;level<6;++level)menu_key(p,VK_DOWN);
        CHECK(m->selection==6 && m->level_scroll==0);photo(p,L"advance-middle");
        SendMessageW(p->window,WM_MOUSEWHEEL,MAKEWPARAM(0,(WORD)(short)(-5*WHEEL_DELTA)),0);
        CHECK(m->selection==6 && m->level_scroll==5 && !m->coop.map);photo(p,L"advance-bottom");
        SendMessageW(p->window,WM_MOUSEWHEEL,MAKEWPARAM(0,(WORD)(short)(5*WHEEL_DELTA)),0);
        CHECK(m->level_scroll==0 && m->selection==6 && !m->coop.map);
        menu_key(p,VK_ESCAPE);CHECK(m->page==SSA_MENU_COOP_CAMPAIGNS && !m->coop.map);
        menu_key(p,VK_DOWN);menu_key(p,VK_RETURN);CHECK(m->page==SSA_MENU_COOP_LEVELS);photo(p,L"levels");
        menu_key(p,VK_DOWN);menu_key(p,VK_ESCAPE);CHECK(m->page==SSA_MENU_COOP_CAMPAIGNS && !m->coop.campaign);
        menu_key(p,VK_RETURN);menu_key(p,VK_RETURN);CHECK(m->page==SSA_MENU_COOP && m->coop.campaign==1 && !m->coop.map);
        CHECK(coop_catalog_prepare(p,1,2,0));uint8_t *sealed=p->coop.package;
        CHECK(m->coop.difficulty==1);m->coop.difficulty=3;
        CHECK(!coop_catalog_prepare(p,1,2,0) && sealed==p->coop.package && m->coop.difficulty==3);m->coop.difficulty=1;
        CHECK(!coop_catalog_prepare(p,0,17,0) && sealed==p->coop.package);
        CHECK(!coop_catalog_prepare(p,0,2,12) && sealed==p->coop.package);
        CHECK(coop_catalog_prepare(p,0,2,6) && p->coop.package && m->coop.campaign==0 && p->coop.launch_map==6);
        CHECK(coop_catalog_prepare(p,1,2,0));sealed=p->coop.package;
        CHECK(!coop_select(p,argv[1]) && sealed==p->coop.package);
        CHECK(!coop_catalog_add_authored(p,argv[1]) && p->coop.catalog.count==3 && sealed==p->coop.package);
        CHECK(!coop_catalog_prepare(p,2,2,0) && sealed==p->coop.package);
        menu_key(p,VK_ESCAPE);CHECK(m->page==SSA_MENU_HOST_MODE && m->coop.campaign==1);
        menu_key(p,VK_DOWN);menu_key(p,VK_RETURN);CHECK(m->page==SSA_MENU_COOP && m->coop.campaign==1);
        menu_key(p,VK_DOWN);menu_key(p,VK_DOWN);menu_key(p,VK_LEFT);CHECK(m->coop.players==1);
        menu_key(p,VK_LEFT);CHECK(m->coop.players==16);
        menu_key(p,VK_RIGHT);CHECK(m->coop.players==1);menu_key(p,VK_RIGHT);CHECK(m->coop.players==2);
        menu_key(p,VK_UP);type_text(p,L"2");menu_key(p,VK_DOWN);
        menu_key(p,VK_DOWN);type_text(p,L"0");menu_key(p,VK_DOWN);menu_key(p,VK_RETURN);CHECK(m->page==SSA_MENU_COOP_SETTINGS);
        menu_key(p,VK_DOWN);
        menu_key(p,VK_RIGHT);CHECK(m->coop.friendly_fire);photo(p,L"coop-settings");menu_key(p,VK_ESCAPE);
        menu_key(p,VK_DOWN);menu_key(p,VK_RETURN);CHECK(!p->coop.lobby && strstr(m->net_status,"port"));
        menu_key(p,VK_UP);menu_key(p,VK_UP);type_text(p,argv[4]);menu_key(p,VK_DOWN);menu_key(p,VK_DOWN);photo(p,L"host-coop");
    }
    if(guest && argv[5])CHECK(snapshot(p,argv[5]));
}
static void launch(App *p){
    SsaMenu *m=p->menu;
    if(m->page==SSA_MENU_MULTIPLAYER){
        if(p->mute){menu_key(p,VK_RETURN);menu_key(p,VK_DOWN);menu_key(p,VK_DOWN);}
        else{menu_key(p,VK_DOWN);menu_key(p,VK_RETURN);menu_key(p,VK_DOWN);menu_key(p,VK_RETURN);
            for(unsigned row=0;row<5;++row)menu_key(p,VK_DOWN);}
    }
    if(!p->mute)strcpy(m->multiplayer.address,"invalid"); /* A stale Join field cannot gate hosting. */
    menu_key(p,VK_RETURN);CHECK(p->coop.lobby && !p->coop.owner);
}
static void lobby_start(App **a){
    launch(a[0]);launch(a[1]);unsigned ready=0;
    for(unsigned n=0;n<6000 && !ready;++n){uint64_t now=GetTickCount64();
        for(unsigned j=0;j<2;++j){CHECK(coop_lobby_service(a[j],now));
            if(!a[j]->coop.lobby || a[j]->coop.owner)fprintf(stderr,"Lobby loss slot%u: %s\n",j,a[j]->menu->net_status);
            CHECK(a[j]->coop.lobby && !a[j]->coop.owner);}
        SsaMenu *m=a[1]->menu;
        if(m->page==SSA_MENU_COOP_LOBBY){
            CHECK(m->coop.join && m->coop.slot==1 && m->coop.friendly_fire==1 && !a[1]->arena);
            CHECK(m->coop_content_ready && a[1]->coop.package && m->coop.campaign==1);
        }
        ready=a[0]->menu->net_can_start;Sleep(1);
    }
    CHECK(ready);photo(a[0],L"host-lobby");photo(a[1],L"guest-lobby");
    SsaMenu *g=a[1]->menu;g->selection=1;
    menu_key(a[1],VK_RETURN);menu_key(a[1],VK_LEFT);menu_key(a[1],VK_RIGHT);
    CHECK(!a[1]->coop.owner && !g->net_action && g->coop.friendly_fire==1 && g->coop.slot==1);
    for(unsigned n=0;n<30;++n){for(unsigned j=0;j<2;++j)CHECK(coop_lobby_service(a[j],GetTickCount64()) && !a[j]->coop.owner);Sleep(1);}
    unsigned capacity=a[0]->menu->coop.players;
    CoopAdmission previous_admission=coop_admission(a[0]);
    a[0]->menu->selection=1;menu_key(a[0],VK_RETURN);
    if(capacity==2)CHECK(!a[0]->coop.owner && a[0]->coop.lobby && ssa_coop_lobby_info(a[0]->coop.lobby).countdown==10);
    else CHECK(!a[0]->coop.owner && a[0]->coop.lobby && ssa_coop_lobby_info(a[0]->coop.lobby).sealing);
    if(capacity>2)CHECK(!coop_admission_continue(&previous_admission));
    for(unsigned n=0;n<15000 && (!a[0]->coop.owner || !a[1]->coop.owner);++n){
        for(unsigned j=0;j<2;++j){if(a[j]->coop.owner)CHECK(coop_service(a[j],GetTickCount64()));
            else {CHECK(coop_lobby_service(a[j],GetTickCount64()));
                if(!a[j]->coop.owner && !a[j]->coop.lobby)fprintf(stderr,"handoff cancelled %u: %s\n",j,a[j]->menu->net_status);
                CHECK(a[j]->coop.owner || a[j]->coop.lobby);}}Sleep(1);
    }
    if(!(a[0]->coop.owner && a[1]->coop.owner && a[1]->coop.info.current.observer==1 && a[1]->coop.info.current.friendly_fire==1))
        for(unsigned j=0;j<2;++j)fprintf(stderr,"handoff %u owner %u lobby %u state %u failure %u slot %u FF %u status %s error %s\n",j,
            a[j]->coop.owner!=NULL,a[j]->coop.lobby!=NULL,a[j]->coop.info.state,a[j]->coop.info.failure,
            a[j]->coop.info.current.observer,a[j]->coop.info.current.friendly_fire,a[j]->menu->net_status,a[j]->coop.error?a[j]->coop.error:"");
    CHECK(a[0]->coop.owner && a[1]->coop.owner && a[1]->coop.info.current.observer==1 && a[1]->coop.info.current.friendly_fire==1);
    CHECK(!coop_admission_continue(&previous_admission));
    for(unsigned j=0;j<2;++j)CHECK(a[j]->menu->coop.players==capacity && a[j]->menu->coop.min_players==2);
}
static void pause_draw(App *p,uint64_t now){
    SsaCoopFrame f={0};int result=ssa_coop_checked_frame(p->coop.owner,now,coop_draw,p,&f);
    if(result<0 || f.draw_failed){SsaCoopCheckedInfo i;ssa_coop_checked_info(p->coop.owner,&i);
        SsaNativeGame *g=ssa_coop_checked_game(p->coop.owner);
        fprintf(stderr,"pause draw result%d failed%u state%u failure%u world_error%d pause_error%u loaded%u flags%x selection%u\n",
            result,f.draw_failed,i.state,i.failure,g?g->error_line:-1,p->coop.pause?p->coop.pause->error_line:0,
            p->coop.pause?p->coop.pause->loaded:0,p->coop.pause?p->coop.pause->pause.flags:0,p->coop.pause?p->coop.pause->pause.selection:0);}
    CHECK(result>=0 && !f.draw_failed);
    CHECK(!p->coop.pause || !p->coop.pause->game);
    if(!p->coop.confirm_leave)CHECK(ssa_coop_checked_overlay(p->coop.owner,0)==1);
}
static void back(App *p,uint64_t now){
    /* The preceding peer may already have left. Surface its disconnect through
     * the normal owner service before choosing the local pause/error route. */
    CHECK(coop_service(p,now));
    press(p,VK_ESCAPE);
    if(p->coop.confirm_leave){
        pause_draw(p,now);press(p,VK_DOWN);pause_draw(p,now);press(p,VK_RETURN);pause_draw(p,now);
        CHECK(p->coop.pause->pause.selection==3);press(p,VK_UP);pause_draw(p,now);press(p,VK_RETURN);pause_draw(p,now);
        CHECK(p->coop.leave);
    }
    CHECK(coop_service(p,now) && !p->coop.owner && p->menu_active && p->menu->page==SSA_MENU_MULTIPLAYER &&
          p->menu->selection==0 && !p->captured && !p->audio.mixer.muted && menu_frozen(p));
}
static void run_flow(App **a,unsigned mode){
    lobby_start(a);
    uint64_t now=GetTickCount64();unsigned done=0,respawns=0,votes=0,started[2]={0};
    for(unsigned n=0;n<5000 && !done;++n,now+=5){
        for(unsigned j=0;j<2;++j){
            App *p=a[j];CoopFrontend *c=&p->coop;
            if(!c->owner)continue;
            SsaCoopSessionInfo before=c->info.current;
            CHECK(coop_service(p,now));SsaCoopCheckedInfo *i=&c->info;
            if(c->error){
                if(mode==2)fprintf(stderr,"error %u %u %s gen %u tick %u native %d at %u votes %u\n",
                    j,i->failure,c->error,i->current.generation,i->current.tick,ssa_coop_checked_game(c->owner)->error_line,n,votes);
                CHECK(mode!=2);
                if(mode==0 || !a[0]->coop.owner)done=1;
                continue;
            }
            if(mode==0)continue;
            if(!j && !p->mute){
                SsaCoopCheckedAudioInfo out;CHECK(ssa_coop_checked_audio_info(c->owner,&out)==1 && !out.device.error);
            }
            unsigned t=i->current.tick;
            if(c->playing && !started[j]){
                started[j]=1;
                {SsaCoopFrame frame={0};CHECK(ssa_coop_checked_frame(c->owner,now,renderer_matrix,p,&frame)>=0 && !frame.draw_failed);
                    CHECK(ssa_coop_checked_info(c->owner,&c->info)==1);}
                CHECK(ssa_coop_checked_focus(c->owner,1)==1);
                if(mode==1){press(p,'H');SendMessageW(p->window,WM_KEYDOWN,'W',0);}
            }
            if(mode==1){
                if(!j && t>=6){
                    CHECK(ssa_coop_checked_game(c->owner)->player.view.third_person);
                    SendMessageW(p->window,WM_KILLFOCUS,0,0);
                    press(p,VK_ESCAPE);CHECK(c->confirm_leave);pause_draw(p,now);
                    press(p,VK_ESCAPE);pause_draw(p,now);CHECK(!c->confirm_leave);
                    back(p,now);
                }
                continue;
            }
            if(i->state==SSA_CHECKED_COMPLETE){
                if(a[1-j]->coop.info.state==SSA_CHECKED_COMPLETE)done=1;
                continue;
            }
            if(coop_deciding(i->state) && !i->voted && !c->vote){
                press(p,i->state==SSA_CHECKED_FATAL && !j && i->attempt==1?'N':VK_RETURN);
                CHECK(c->vote);++votes;
            }
            if(t==before.tick || !t)continue;
            SsaNativeGame *g=ssa_coop_checked_game(c->owner);CHECK(g);
            if(i->current.generation==3 && t==1){
                g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);
                g->map.data[g->map.sectors+10]=255;
                place_player(g,0,1280,128);place_player(g,1,128,128);
            }else if(i->current.generation==3 && t==2){
                CHECK(!g->players[1].inventory.health);g->map.data[g->map.sectors+10]=8;
            }else if(t==3){
                (j?&g->gameplay:&g->remote_gameplay[1])->lifecycle.death_ticks=301;
            }else if(t==7 && j)press(p,'R');
            else if(t==8){
                CHECK(i->respawned==2 && g->players[1].inventory.health>0);++respawns;
                g->map.data[g->map.sectors+10]=255;
                place_player(g,0,128,128);place_player(g,1,256,128);
            }else if(t==1 && i->current.generation>=5)place_player(g,0,3500,512);
        }
    }
    CHECK(done);
    if(mode==2)CHECK(votes==8 && respawns==2 && a[0]->coop.info.current.map==1 &&
        !memcmp(a[0]->coop.info.local.value,a[1]->coop.info.local.value,32));
    for(unsigned j=0;j<2;++j)if(a[j]->coop.owner)back(a[j],now);
}
static void selected_level(App **a){
    a[0]->menu->coop.map=1;lobby_start(a);
    CHECK(a[0]->coop.launch_map==1 && a[1]->coop.launch_map==1 && a[1]->menu->coop.map==1);
    uint64_t now=GetTickCount64();unsigned matched=0;
    for(unsigned n=0;n<5000 && !matched;++n,now+=5){
        for(unsigned j=0;j<2;++j)CHECK(coop_service(a[j],now) && !a[j]->coop.error && a[j]->coop.info.current.map==1);
        matched=a[0]->coop.info.current.tick>=60 && a[0]->coop.info.current.tick==a[1]->coop.info.current.tick &&
            !memcmp(a[0]->coop.info.local.value,a[1]->coop.info.local.value,32);
    }
    CHECK(matched);photo(a[0],L"selected-level-host");
    for(unsigned j=0;j<2;++j)back(a[j],now);
}
static void catalog_balance_revisions(App *app){
    SsaCoopPreview *p=calloc(1,sizeof *p);CHECK(p && ssa_coop_preview_load(p,app->coop.package,app->coop.size)==1 && !p->balance_revision);
    for(unsigned map=0;map<p->campaign.count;++map)for(unsigned d=0;d<6;++d)for(unsigned rules=16;rules<32;++rules){
        uint8_t legacy[32],modern[32],old_se1[32],old_blast[32],old_size[32],old_chain[32],old_werebull[32],old_impact[32],old_shotgun[32],candidate[32];
        if(d<3)CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_LEGACY,legacy,NULL,NULL)==1);
        CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_SE1,modern,NULL,NULL)==1 && (d>=3 || memcmp(legacy,modern,32)));
        CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+65+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,modern,32));
        CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_SE1_OLD,old_se1,NULL,NULL)==1 && memcmp(old_se1,modern,32));
        CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+COOP_CATALOG_OLD_SE1+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,old_se1,32));
        CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_SE1_BLAST_OLD,old_blast,NULL,NULL)==1 && memcmp(old_blast,modern,32) && memcmp(old_blast,old_se1,32));
        CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+COOP_CATALOG_OLD_BLAST+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,old_blast,32));
        CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_SE1_SIZE_OLD,old_size,NULL,NULL)==1 && memcmp(old_size,modern,32) && memcmp(old_size,old_blast,32));
        CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+COOP_CATALOG_OLD_SIZE+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,old_size,32));
        CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_SE1_CHAIN_OLD,old_chain,NULL,NULL)==1 && memcmp(old_chain,modern,32) && memcmp(old_chain,old_size,32));
        CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+COOP_CATALOG_OLD_CHAIN+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,old_chain,32));
        CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_SE1_WEREBULL_OLD,old_werebull,NULL,NULL)==1 && memcmp(old_werebull,modern,32) && memcmp(old_werebull,old_chain,32));
        CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+COOP_CATALOG_OLD_WEREBULL+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,old_werebull,32));
        CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_SE1_IMPACT_OLD,old_impact,NULL,NULL)==1 && memcmp(old_impact,modern,32) && memcmp(old_impact,old_werebull,32));
        CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+COOP_CATALOG_OLD_IMPACT+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,old_impact,32));
        CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_SE1_SHOTGUN_OLD,old_shotgun,NULL,NULL)==1 && memcmp(old_shotgun,modern,32) && memcmp(old_shotgun,old_impact,32));
        CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+COOP_CATALOG_OLD_SHOTGUN+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,old_shotgun,32));
        {uint8_t stationary[32];
            CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD,stationary,NULL,NULL)==1 && memcmp(stationary,modern,32) && memcmp(stationary,old_shotgun,32));
            CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+COOP_CATALOG_OLD_STATIONARY+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,stationary,32));}
        {uint8_t tuned[32];
            CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_SE1_TUNED_OLD,tuned,NULL,NULL)==1 && memcmp(tuned,modern,32));
            CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+COOP_CATALOG_OLD_TUNED+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,tuned,32));}
        {uint8_t fast_prion[32];
            CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_SE1_FAST_PRION_OLD,fast_prion,NULL,NULL)==1 && memcmp(fast_prion,modern,32));
            CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+COOP_CATALOG_OLD_FAST_PRION+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,fast_prion,32));}
        {uint8_t slow_prion[32];
            CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_SE1_SLOW_PRION_OLD,slow_prion,NULL,NULL)==1 && memcmp(slow_prion,modern,32));
            CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+COOP_CATALOG_OLD_SLOW_PRION+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,slow_prion,32));}
        {uint8_t active_prion[32];
            CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_SE1_ACTIVE_PRION_OLD,active_prion,NULL,NULL)==1 && memcmp(active_prion,modern,32));
            CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+COOP_CATALOG_OLD_ACTIVE_PRION+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,active_prion,32));}
        {uint8_t prion[32];
            CHECK(ssa_coop_preview_launch_revision(p,map,rules,d,SSA_ENEMY_BALANCE_SE1_PRION_OLD,prion,NULL,NULL)==1 && memcmp(prion,modern,32));
            CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+COOP_CATALOG_OLD_PRION+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,prion,32));}
        if(d<3)CHECK(coop_catalog_candidate(p,map*COOP_CATALOG_LAUNCHES+COOP_CATALOG_CURRENT_LAUNCHES+d*16+rules-16,candidate,NULL,NULL)==1 && !memcmp(candidate,legacy,32));
        CHECK(!p->balance_revision);
    }
    ssa_coop_preview_free(p);free(p);
    puts("PASS catalog balance revisions: all policies, every map/difficulty/rule set, distinct identities and immutable probes");
}
static void host_rules(App **a){
    catalog_balance_revisions(a[0]);
    for(unsigned pass=0;pass<2;++pass){unsigned wanted=pass?31:0;App *host=a[0];SsaMenu *m=host->menu;
        menu_key(host,VK_DOWN);menu_key(host,VK_RETURN);menu_key(host,VK_DOWN);menu_key(host,VK_RETURN);
        for(unsigned row=0;row<4;++row)menu_key(host,VK_DOWN);menu_key(host,VK_RETURN);CHECK(m->page==SSA_MENU_COOP_SETTINGS);
        CHECK(m->selection==0);unsigned difficulty=pass?2:0;
        while(m->coop.difficulty!=difficulty)menu_key(host,VK_RIGHT);
        menu_key(host,VK_DOWN);menu_key(host,VK_DOWN);
        static const unsigned order[]={SSA_ARENA_ENHANCED_WEAPONS,SSA_ARENA_VERTICAL_AIM,SSA_ARENA_JUMP,SSA_ARENA_THIRDPERSON};
        for(unsigned row=0;row<4;++row){if((m->coop.rules^wanted)&order[row])menu_key(host,VK_RIGHT);menu_key(host,VK_DOWN);}
        CHECK(m->selection==6);if((m->coop.rules^wanted)&SSA_COOP_ALTERNATE_BALANCE)menu_key(host,VK_RIGHT);
        a[1]->settings.alternate_balance=!pass;
        a[1]->menu->coop.difficulty=1;a[1]->difficulty=1;
        CHECK(m->coop.rules==wanted && m->coop.friendly_fire==1);photo(host,pass?L"rules-on":L"rules-off");
        menu_key(host,VK_ESCAPE);menu_key(host,VK_DOWN);lobby_start(a);
        for(unsigned j=0;j<2;++j)CHECK(a[j]->menu->coop.rules==wanted && ssa_coop_checked_game(a[j]->coop.owner)->coop_rules==wanted &&
            a[j]->menu->coop.difficulty==(pass?ssa_balance_from_base(difficulty):difficulty) && ssa_coop_checked_game(a[j]->coop.owner)->damage.difficulty==difficulty &&
            ssa_coop_checked_game(a[j]->coop.owner)->damage.alternate_balance==pass*SSA_ENEMY_BALANCE_SE1);
        uint64_t now=GetTickCount64();unsigned injected[2]={0},matched=0;
        for(unsigned n=0;n<5000 && !matched;++n,now+=5){
            for(unsigned j=0;j<2;++j){CoopFrontend *c=&a[j]->coop;CHECK(coop_service(a[j],now) && !c->error);
                if(c->playing && !injected[j]){CHECK(ssa_coop_checked_focus(c->owner,1)==1);press(a[j],'H');
                    CHECK(ssa_coop_checked_relative_xy(c->owner,0,64)==1);injected[j]=1;}}
            matched=injected[0] && injected[1] && a[0]->coop.info.current.tick>=90 &&
                a[0]->coop.info.current.tick==a[1]->coop.info.current.tick && !memcmp(a[0]->coop.info.local.value,a[1]->coop.info.local.value,32);
        }
        CHECK(matched);
        for(unsigned j=0;j<2;++j){SsaNativeGame *g=ssa_coop_checked_game(a[j]->coop.owner);
            CHECK(g->player.view.third_person==pass && !!g->player.pitch==(pass && !a[j]->original_renderer));back(a[j],now);}
    }
    a[0]->menu->coop.rules=SSA_ARENA_THIRDPERSON|SSA_ARENA_JUMP;
    for(unsigned j=0;j<2;++j)a[j]->menu->coop.difficulty=1;
    puts("PASS host co-op settings: all-off/all-on host policy, guest adoption, pitch packets, local GBA autoaim and third-person gate");
}
static void loaded_campaign(App **a,const wchar_t *path){
    for(unsigned j=0;j<2;++j){App *p=a[j];SsaRuntimeMod *mod=calloc(1,sizeof *mod);CHECK(mod);
        CHECK(browser_load_package(p,path,mod) && mod->kind==SSA_MOD_CAMPAIGN);
        p->mod_library=calloc(1,sizeof *p->mod_library);CHECK(p->mod_library);ModLibrary *b=p->mod_library;b->app=p;
        b->view.mod_count=b->view.campaign_count=1;b->view.mods[0].available=b->view.mods[0].enabled=1;
        SsaBrowserCampaign *entry=&b->view.campaigns[0];entry->count=mod->campaign.count;
        snprintf(entry->title,64,"%.63s",mod->campaign.title);memcpy(entry->identity,mod->campaign.identity,32);
        for(unsigned map=0;map<entry->count;++map)snprintf(entry->levels[map],64,"Loaded level %u",map+1);
        CHECK(!wcscpy_s(b->campaigns[0],MOD_PATH,path));ssa_runtime_mod_free(mod);free(mod);
        coop_catalog_refresh(p);p->menu->coop.campaign=1;p->menu->coop.map=0;p->menu->coop.players=4;p->menu->coop.min_players=2;
        p->menu->coop.difficulty=j?0:2;
    }
    lobby_start(a);uint64_t now=GetTickCount64();unsigned matched=0;
    for(unsigned n=0;n<5000 && !matched;++n,now+=5){
        for(unsigned j=0;j<2;++j)CHECK(coop_service(a[j],now) && !a[j]->coop.error && !a[j]->coop.info.current.map);
        matched=a[0]->coop.info.current.tick>=120 && a[0]->coop.info.current.tick==a[1]->coop.info.current.tick &&
            !memcmp(a[0]->coop.info.local.value,a[1]->coop.info.local.value,32);
    }
    CHECK(matched);for(unsigned j=0;j<2;++j){
        CHECK(a[j]->menu->coop.difficulty==2 && ssa_coop_checked_game(a[j]->coop.owner)->damage.difficulty==2);
        back(a[j],now);
    }
    /* Refresh must discard a previously matched package when it is disabled. */
    a[1]->mod_library->view.mods[0].enabled=0;coop_catalog_refresh(a[1]);
    CHECK(a[1]->coop.catalog.count==1 && !a[1]->coop.package);
    launch(a[0]);launch(a[1]);unsigned missing=0;
    for(unsigned n=0;n<3000 && !missing;++n){
        for(unsigned j=0;j<2;++j)CHECK(coop_lobby_service(a[j],GetTickCount64()) && !a[j]->coop.owner);
        missing=a[1]->coop.match_attempted;Sleep(1);
    }
    CHECK(missing && !a[1]->menu->coop_content_ready && !a[1]->coop.package &&
        strstr(a[1]->menu->net_status,"not loaded") && !a[0]->menu->net_can_start);
    a[0]->menu->selection=1;menu_key(a[0],VK_RETURN);
    CHECK(!a[0]->coop.owner && !a[1]->coop.owner);
    for(unsigned j=0;j<2;++j){menu_key(a[j],VK_ESCAPE);CHECK(!a[j]->coop.lobby && a[j]->menu->page==SSA_MENU_MULTIPLAYER);}
    a[1]->mod_library->view.mods[0].enabled=1;coop_catalog_refresh(a[1]);
    CHECK(a[1]->coop.catalog.count==2 && coop_catalog_prepare(a[1],1,2,0));
    puts("PASS disabled loaded campaign: stale package discarded, automatic matching rejected, host start blocked");
    puts("PASS loaded runtime campaign: 2-of-4 roster, host selection, guest matching and 120 synchronized ticks");
}
#include "coop_frontend_controls.inc"
#include "coop_frontend_solo.inc"
#include "coop_frontend_original.inc"
int wmain(int argc,wchar_t **argv){
    App *a[2]={calloc(1,sizeof(App)),calloc(1,sizeof(App))};
    lobby_apps[0]=a[0];lobby_apps[1]=a[1];
    WNDCLASSEXW wc={0};wc.cbSize=sizeof wc;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(NULL);
    wc.lpszClassName=CLASS_NAME;CHECK(RegisterClassExW(&wc));
    CHECK((argc>=5 && argc<=8) && a[0] && a[1] && read_rom(a[0],argv[1]));
    if(argc==8){slow_catalog=!wcscmp(argv[7],L"slow-catalog");progression_only=!wcscmp(argv[7],L"difficulty-progression");CHECK(slow_catalog || progression_only);}
    a[1]->rom=a[0]->rom;a[1]->rom_size=a[0]->rom_size;
    arguments=argv;
    for(unsigned j=0;j<2;++j)setup(a[j],j,argv);
    if(progression_only)difficulty_progression(a);
    else if(!slow_catalog){
    launch(a[0]);menu_key(a[0],VK_ESCAPE);CHECK(!a[0]->coop.lobby && a[0]->menu->page==SSA_MENU_MULTIPLAYER);
    run_flow(a,1);run_flow(a,2);
    selected_level(a);host_rules(a);
    for(unsigned ff=0;ff<2;++ff){solo_flow(a[0],1,ff);solo_flow(a[0],2,ff);}
    original_flow(a,0,2,0);original_flow(a,6,4,1);original_flow(a,11,2,1);
    }
    if(argc>=7 && !progression_only)loaded_campaign(a,argv[6]);
    if(slow_catalog)CHECK(slow_injected);
    for(unsigned j=0;j<2;++j){
        App *p=a[j];CHECK(!p->arena && !p->coop.owner && p->coop.package && !p->game->frame_game.counter);
        CHECK(ssa_win32_audio_close(&p->audio));DestroyWindow(p->window);
        if(p->back_dc){SelectObject(p->back_dc,p->back_original);DeleteObject(p->back_bitmap);DeleteDC(p->back_dc);}
        ssa_pc_renderer_free(&p->renderer);ssa_vulkan_close(p->vulkan);ssa_native_game_free(p->game);free(p->game);
        browser_close(p);free(p->menu);free(p->coop.package);free(p->coop.pause);free(p->netricsa);free(p->screen_pixels);
    }
    free(a[0]->rom);free(a[0]);free(a[1]);
    if(!slow_catalog)CHECK(renderer_checks>=8 && borrow_checks>renderer_checks);
    fprintf(stderr,"Co-op renderer checks: %u; resident checks: %u; borrowed-world checks: %u\n",renderer_checks,resident_checks,borrow_checks);
    puts("PASS co-op launcher host mode lobby auto slots host rules content mismatch cancel leave respawn veto retry advance complete return");
    return 0;
}
