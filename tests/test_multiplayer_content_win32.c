#define wmain embedded_multiplayer_content_entry
#include "../platform/win32/game.c"
#undef wmain
#include "ssa/pc_scene.h"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"matched pack line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint32_t image_hash(const SsaActorImage *im){return ssa_preview_crc32(im->pixels,(size_t)im->width*im->height);}
static void artwork(App *a){unsigned i;for(i=0;i<a->runtime_mod.graphics.count;++i){const SsaGraphicsRecord *r=&a->runtime_mod.graphics.records[i];
    if(r->kind==0){const SsaTextureImage *im=ssa_texture_assets_image(&a->game->textures,r->a,r->b/3,r->b%3);CHECK(im && !memcmp(im->pixels,r->pixels,r->size));}
    if(r->kind==1){const SsaActorImage *im=ssa_actor_assets_image(&a->game->actor_assets,r->a,r->b);CHECK(im && !memcmp(im->pixels,r->pixels,r->size));}}
    /* Fixture replaces the first white shirt image by transparent pixels. All
     * twelve generated colors must refresh too, preserving each allocation. */
    for(i=142;i<202;i+=5){const SsaActorImage *im=ssa_actor_assets_image(&a->game->actor_assets,i,1);CHECK(im);
        for(size_t j=0;j<(size_t)im->width*im->height;++j)CHECK(!im->pixels[j]);}
}
int wmain(int argc,wchar_t **argv){App *a=calloc(1,sizeof(*a)),*b=calloc(1,sizeof(*b));SsaRuntimeMod other={0};SsaMultiplayerContent id={0};
    SsaPcRenderer renderer={0};SsaVulkanRenderer *vk;SsaArenaSession *host,*guest;unsigned ticks[2]={0},submitted[2]={0};
    CHECK(argc==7 && a && b);CHECK(read_rom(a,argv[1]));b->rom=a->rom;b->rom_size=a->rom_size;
    CHECK(browser_load_package(a,argv[2],&a->runtime_mod) && browser_load_package(b,argv[3],&b->runtime_mod));
    CHECK(ssa_runtime_mod_multiplayer_content(&a->runtime_mod,&a->arena_content)==1 && ssa_runtime_mod_multiplayer_content(&b->runtime_mod,&b->arena_content)==1);
    CHECK(!memcmp(&a->arena_content,&b->arena_content,sizeof id) && a->arena_content.capabilities==7);
    CHECK(browser_load_package(a,argv[4],&other) && ssa_runtime_mod_multiplayer_content(&other,&id)==1 && memcmp(id.identity,a->arena_content.identity,32));ssa_runtime_mod_free(&other);
    CHECK(browser_load_package(a,argv[5],&other) && ssa_runtime_mod_multiplayer_content(&other,&id)==1 && id.capabilities==(SSA_MP_XM|SSA_MP_SOUNDS));ssa_runtime_mod_free(&other);
    CHECK(browser_load_package(a,argv[6],&other) && ssa_runtime_mod_multiplayer_content(&other,&id)==-1);ssa_runtime_mod_free(&other);
    a->game=calloc(1,sizeof(*a->game));b->game=calloc(1,sizeof(*b->game));CHECK(a->game && b->game);
    CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);vk=ssa_vulkan_open();CHECK(vk);
    for(unsigned level=12;level<16;++level){
        for(unsigned i=0;i<2;++i){App *p=i?b:a;uint32_t checksum,shirt;
            CHECK(ssa_native_game_init_arena(p->game,p->rom,p->rom_size,level,2,i,100)==1);checksum=ssa_native_game_arena_checksum(p->game);
            shirt=image_hash(ssa_actor_assets_image(&p->game->actor_assets,142,1));
            CHECK(ssa_graphics_overrides_apply(&p->runtime_mod.graphics,p->game)==-1);p->arena_mod_enabled=0;CHECK(browser_apply_walls(p,p->game));
            CHECK(shirt==image_hash(ssa_actor_assets_image(&p->game->actor_assets,142,1)));
            p->arena_mod_enabled=1;CHECK(browser_apply_walls(p,p->game));CHECK(checksum==ssa_native_game_arena_checksum(p->game));artwork(p);
            CHECK(shirt!=image_hash(ssa_actor_assets_image(&p->game->actor_assets,142,1)));
        }
        for(unsigned tick=0;tick<120;++tick){for(unsigned i=0;i<2;++i){SsaNativeGame *g=(i?b:a)->game;
            for(unsigned j=0;j<2;++j){g->arena_input[j].enabled=1;g->arena_input[j].keys=tick<60?0x40:0x80;g->arena_input[j].yaw_delta=(int)(j*3+2);g->arena_input[j].held=tick%30<15;}
            CHECK(ssa_native_game_tick(g)==1);}
            CHECK(ssa_native_game_arena_checksum(a->game)==ssa_native_game_arena_checksum(b->game));}
        CHECK(ssa_graphics_overrides_apply_arena(&a->runtime_mod.graphics,a->game)==-1);
        CHECK(ssa_native_game_draw(a->game)==1);CHECK(ssa_pc_scene_draw(&renderer,a->game)==1);renderer.hardware=ssa_vulkan_backend(vk);
        CHECK(ssa_pc_scene_draw(&renderer,b->game)==1);renderer.hardware=NULL;
        ssa_native_game_free(a->game);ssa_native_game_free(b->game);
    }
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);ssa_pc_renderer_free(&renderer);
    host=ssa_arena_host_content(0,SSA_ARENA_PROTOCOL,2,12,20,0,&a->arena_content,0);CHECK(host);
    guest=ssa_arena_join_content("127.0.0.1",ssa_arena_port(host),SSA_ARENA_PROTOCOL,0,&b->arena_content);CHECK(guest);a->arena=host;b->arena=guest;
    /* Real threaded PCM/XM banks; default arenas remain isolated even when the
     * same local runtime package is present. */
    CHECK(ssa_win32_audio_open(&a->audio,a->rom,a->rom_size,12,1,0));a->arena_mod_enabled=0;CHECK(browser_music(a));
    CHECK(!a->audio.original_tracks[1] && !a->audio.original_sounds.count);a->arena_mod_enabled=1;CHECK(browser_music(a));
    CHECK(a->audio.original_tracks[1] && a->audio.original_sounds.count==1);
    /* The existing replacement contract covers songs 110..133. The title
     * controller uses 111; arena 12 uses 135 and must retain its ROM fallback. */
    ssa_win32_audio_menu_command(&a->audio,8,12,1);Sleep(30);
    EnterCriticalSection(&a->audio.mutex);CHECK(a->audio.mixer.original_xm==a->audio.original_tracks[1] && !a->audio.mixer.errors);
    CHECK(ssa_audio_play(&a->audio.mixer,7)==1);unsigned pcm=0;
    for(unsigned i=1;i<SSA_AUDIO_PLAYERS;++i)pcm+=a->audio.mixer.players[i].pcm==&a->audio.original_sounds.sounds[7];CHECK(pcm==1);
    LeaveCriticalSection(&a->audio.mutex);
    CHECK(ssa_win32_audio_begin_level(&a->audio,12));
    EnterCriticalSection(&a->audio.mutex);CHECK(!a->audio.mixer.original_xm && a->audio.mixer.players[0].song==135 && !a->audio.mixer.errors);LeaveCriticalSection(&a->audio.mutex);
    for(uint64_t now=0;now<10000 && (ticks[0]<120 || ticks[1]<120);now+=5){for(unsigned i=0;i<2;++i){App *p=i?b:a;SsaArenaInfo info;SsaArenaCommand out[SSA_MAX_PLAYERS];int result;
        CHECK(ssa_arena_poll(p->arena,now)==0);info=ssa_arena_info(p->arena);
        if(info.state==SSA_ARENA_LOADING && !p->game->loaded){CHECK(ssa_native_game_init_arena(p->game,p->rom,p->rom_size,info.map,2,i,info.frag_limit)==1);CHECK(browser_apply_walls(p,p->game));CHECK(ssa_arena_ready(p->arena)==1);}
        if(info.state!=SSA_ARENA_RUNNING)continue;CHECK(info.content_required && info.content_verified);
        if(submitted[i]<120 && ssa_arena_can_submit(p->arena)){SsaArenaCommand c={0};c.input.enabled=1;c.input.keys=0x40;c.input.yaw_delta=(int)(2+i);CHECK(ssa_arena_submit(p->arena,&c)==1);++submitted[i];}
        while((result=ssa_arena_next(p->arena,out))>0){for(unsigned j=0;j<2;++j)p->game->arena_input[j]=out[j].input;CHECK(ssa_native_game_tick(p->game)==1);++ticks[i];CHECK(ssa_arena_verify(p->arena,ssa_native_game_arena_checksum(p->game))==0);}CHECK(result==0);
    }}CHECK(ticks[0]==120 && ticks[1]==120);
    /* Reload is disallowed for multiplayer, even for image-only edits. */
    a->reload_preview=L"not-a-source";live_reload(a,0);CHECK(!a->reload_clock_reset);
    CHECK(ssa_win32_audio_close(&a->audio));ssa_arena_close(host);ssa_arena_close(guest);a->arena=b->arena=NULL;
    /* Re-entering Host/Join in this process must retain the agreement gate;
     * it must never inherit replacements into an ordinary unmatched lobby. */
    for(unsigned i=0;i<2;++i){App *p=i?b:a;p->menu=calloc(1,sizeof(*p->menu));CHECK(p->menu);
        ssa_multiplayer_defaults(&p->multiplayer);p->multiplayer.players=2;p->multiplayer.min_players=2;
        if(!i)snprintf(p->multiplayer.port,sizeof p->multiplayer.port,"0");
        else snprintf(p->multiplayer.port,sizeof p->multiplayer.port,"%u",ssa_arena_port(a->arena));
        snprintf(p->multiplayer.address,sizeof p->multiplayer.address,"127.0.0.1");p->menu->multiplayer=p->multiplayer;
        p->menu->net_action=i?SSA_MENU_NET_JOIN:SSA_MENU_NET_HOST;CHECK(multiplayer_action(p) && p->arena && ssa_arena_info(p->arena).content_required);
    }
    {uint64_t until=GetTickCount64()+5000;unsigned verified=0;
        while(GetTickCount64()<until){verified=0;for(unsigned i=0;i<2;++i){App *p=i?b:a;CHECK(ssa_arena_poll(p->arena,GetTickCount64())==0);
            SsaArenaInfo info=ssa_arena_info(p->arena);multiplayer_lobby_status(p,info);verified+=info.content_verified;CHECK(strstr(p->menu->net_status,"Pack "));}
            if(verified==2)break;Sleep(1);}
        CHECK(verified==2);
    }
    ssa_arena_close(a->arena);ssa_arena_close(b->arena);free(a->menu);free(b->menu);
    ssa_native_game_free(a->game);ssa_native_game_free(b->game);ssa_runtime_mod_free(&a->runtime_mod);ssa_runtime_mod_free(&b->runtime_mod);
    free(a->game);free(b->game);free(a->rom);free(a);free(b);
    puts("PASS matched package identity/repacked ZIP; native original-only rejection; four arenas; graphics/shirt refresh; Original/Software/Vulkan; threaded XM/PCM; stock isolation; synchronized gameplay; live reload excluded");return 0;
}
