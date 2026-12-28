/* One hidden Windows frontend per process. Only input events drive gameplay.
 * The game pointer is borrowed for read-only observations between service calls. */
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <wchar.h>
static const wchar_t *campaign;
#define wmain embedded_launcher
#include "../../platform/win32/game.c"
#undef wmain
#define REQUIRE(x) do{if(!(x)){fprintf(stderr,"acceptance line %d: %s\n",__LINE__,#x);exit(1);}}while(0)

static void tap(App *p,unsigned key){
    SendMessageW(p->window,WM_KEYDOWN,key,0);
    SendMessageW(p->window,WM_KEYUP,key,0);
}
static void menu_input(App *p,unsigned key){
    tap(p,key);
    REQUIRE(ssa_menu_step_input(p->menu,p->menu_pressed,0)==1);
    p->menu_pressed=0;
    REQUIRE(menu_action(p));
    if(!p->coop.owner)REQUIRE(ssa_menu_step(p->menu,0)==1 && render(p));
}
static void type_address(App *p,const wchar_t *text){
    while(*text)SendMessageW(p->window,WM_CHAR,*text++,0);
}
static void setup_peer(App *p,unsigned slot,unsigned players,unsigned ff,const wchar_t *port,unsigned mode){
    const wchar_t *capacity_text=_wgetenv(L"SSA_COOP_TEST_CAPACITY");
    unsigned capacity=capacity_text?(unsigned)_wtoi(capacity_text):players;
    REQUIRE(capacity>=players && capacity<=16);
    WNDCLASSEXW wc={0};wc.cbSize=sizeof wc;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(NULL);
    wc.lpszClassName=CLASS_NAME;REQUIRE(RegisterClassExW(&wc));
    p->game=calloc(1,sizeof *p->game);REQUIRE(p->game);
    p->difficulty=1;p->startup_test=1;p->settings=(SsaSettings)SSA_SETTINGS_DEFAULT;
    p->settings.renderer=mode;p->original_renderer=mode==SSA_RENDER_GBA;
    if(mode==SSA_RENDER_VULKAN){p->vulkan=ssa_vulkan_open();REQUIRE(p->vulkan);}
    if(mode==SSA_RENDER_VULKAN && GetEnvironmentVariableA("SSA_COOP_GPU_COMPOSE",NULL,0)){
        p->smoke_presentation=1;p->settings.vsync=0;
    }
    p->settings.music_volume=p->settings.sound_volume=0;
    p->render_width=320;p->render_height=240;ssa_multiplayer_defaults(&p->multiplayer);
    REQUIRE(ssa_native_game_init_campaign(p->game,p->rom,p->rom_size,0,1,NULL)==1);
    p->bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    p->bitmap.bmiHeader.biWidth=240;p->bitmap.bmiHeader.biHeight=-160;
    p->bitmap.bmiHeader.biPlanes=1;p->bitmap.bmiHeader.biBitCount=32;
    p->window=CreateWindowExW(0,CLASS_NAME,L"Campaign acceptance",WS_OVERLAPPEDWINDOW,0,0,640,480,
                              NULL,NULL,GetModuleHandleW(NULL),p);REQUIRE(p->window);
    if(!slot)REQUIRE(ssa_win32_audio_open(&p->audio,p->rom,p->rom_size,0,0,1));
    else p->mute=1;
    REQUIRE(begin_menu(p));SsaMenu *m=p->menu;
    REQUIRE(coop_catalog_add_authored(p,campaign));
    m->page=m->draw_page=SSA_MENU_MAIN;m->fading=m->fade_volume=m->selection=0;
    menu_input(p,VK_DOWN);menu_input(p,VK_RETURN);REQUIRE(m->page==SSA_MENU_MULTIPLAYER);
    if(!slot){
        menu_input(p,VK_DOWN);menu_input(p,VK_RETURN);REQUIRE(m->page==SSA_MENU_HOST_MODE);
        menu_input(p,VK_DOWN);menu_input(p,VK_RETURN);REQUIRE(m->page==SSA_MENU_COOP);
        menu_input(p,VK_RETURN);REQUIRE(m->page==SSA_MENU_COOP_CAMPAIGNS);
        menu_input(p,VK_DOWN);menu_input(p,VK_RETURN);REQUIRE(m->page==SSA_MENU_COOP_LEVELS);
        menu_input(p,VK_RETURN);REQUIRE(m->coop.campaign==1 && m->coop.maps==3);
        menu_input(p,VK_DOWN);menu_input(p,VK_DOWN);
        wchar_t count_text[8];_snwprintf(count_text,8,L"%u",capacity);type_address(p,count_text);menu_input(p,VK_RETURN);
        REQUIRE(m->coop.players==capacity && m->selection==3);menu_input(p,VK_UP);menu_input(p,VK_UP);
        _snwprintf(count_text,8,L"%u",players);type_address(p,count_text);
        menu_input(p,VK_RETURN);REQUIRE(m->coop.min_players==players && m->selection==2);
        menu_input(p,VK_DOWN);type_address(p,port);
        menu_input(p,VK_DOWN);menu_input(p,VK_RETURN);REQUIRE(m->page==SSA_MENU_COOP_SETTINGS);
        menu_input(p,VK_DOWN);
        if(ff)menu_input(p,VK_RIGHT);
        menu_input(p,VK_ESCAPE);menu_input(p,VK_DOWN);menu_input(p,VK_RETURN);
        REQUIRE(p->coop.lobby && !p->coop.owner);printf("READY 0\n");
    }else{
        menu_input(p,VK_RETURN);REQUIRE(m->page==SSA_MENU_JOIN);
        type_address(p,L"127.0.0.1");menu_input(p,VK_DOWN);type_address(p,port);
        menu_input(p,VK_DOWN);menu_input(p,VK_RETURN);REQUIRE(p->coop.lobby);
    }
    uint64_t deadline=GetTickCount64()+60000;unsigned located=0;
    while(!p->coop.owner){
        REQUIRE(GetTickCount64()<deadline && p->coop.lobby);
        REQUIRE(coop_lobby_service(p,GetTickCount64()));
        if(slot && !located && m->page==SSA_MENU_COOP_LOBBY){
            REQUIRE(m->coop.slot==slot && m->coop.friendly_fire==ff && m->coop.players==capacity && m->coop.min_players==players);
            REQUIRE(p->coop.package && m->coop_content_ready && m->coop.campaign==1);located=1;
            printf("LOBBY %u\n",slot);
        }
        if(!slot && m->net_can_start){m->selection=1;menu_input(p,VK_RETURN);}
        Sleep(1);
    }
    REQUIRE(p->coop.info.current.observer==slot && p->coop.info.current.friendly_fire==ff && p->coop.info.current.players==players);
    REQUIRE(ssa_coop_checked_focus(p->coop.owner,1)==1);
    if(slot)printf("READY %u\n",slot);
}

static void boundary(const SsaCoopCheckedInfo *info,const char *name){
    REQUIRE(info->verification.state==SSA_COOP_VERIFY_MATCHED);
    printf("%s %u %u %u ",name,info->current.map,info->current.generation,info->current.tick);
    for(unsigned i=0;i<32;++i)printf("%02x",info->local.value[i]);
    putchar('\n');
}
static void drive(App *p,unsigned slot,unsigned ff,unsigned mode){
    CoopFrontend *c=&p->coop;
    unsigned death=0,restored=0,wipe=0,exits=0,defeats=0,shots=0,forward=0,reverse=0,fire=0;
    unsigned previous_tick=0,previous_gen=0,requests=0,frames=0,hurt=0;
    SsaInventory inventory={0};
    uint64_t start=GetTickCount64(),complete=0;
    HANDLE timer=CreateWaitableTimerExW(NULL,NULL,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_ALL_ACCESS);
    for(;;){
        uint64_t now=GetTickCount64();
        REQUIRE(now-start<240000);
        REQUIRE(coop_service(p,now));
        SsaCoopCheckedInfo *i=&c->info;
        unsigned map=i->current.map,gen=i->current.generation,tick=i->current.tick;
        if(c->error){
            fprintf(stderr,"%s state=%u failure=%u map=%u gen=%u tick=%u\n",c->error,i->state,i->failure,map,gen,tick);
            exit(1);
        }
        REQUIRE(p->settings.renderer==mode);
        if(i->state==SSA_CHECKED_COMPLETE){
            if(!complete){
                boundary(i,"COMPLETE");
                REQUIRE(map==2 && gen==7+ff && wipe==1 && restored && exits==3 && defeats==3);
                complete=now;
            }
            if(now-complete>=750)break;
        }else if(coop_deciding(i->state)){
            if(!i->voted && !c->vote){
                if(i->state==SSA_CHECKED_FATAL){
                    boundary(i,"WIPE");REQUIRE(!map && gen==3+ff && restored && !wipe);
                    wipe=1;
                }else{
                    boundary(i,"EXIT");REQUIRE(map==exits && gen==4+ff+map && wipe);
                    ++exits;
                }
                tap(p,VK_RETURN);REQUIRE(c->vote==1);
            }
        }else if(c->playing && (gen!=previous_gen || tick!=previous_tick)){
            /* Hidden test windows cannot recapture foreground focus on their
             * own when a team decision releases the cursor. */
            if(previous_gen!=gen)REQUIRE(ssa_coop_checked_focus(c->owner,1)==1);
            const SsaNativeGame *g=ssa_coop_checked_game(c->owner);REQUIRE(g);
            const SsaInventory *guest=&g->players[1].inventory;
            const SsaInventory *host=&g->players[0].inventory;
            unsigned first=!map && !wipe;
            if(tick!=previous_tick && tick)++frames;
            if(gen!=previous_gen || tick%120==0){
                printf("TRACE %u %u %u host %d,%d hp %d guest %d,%d hp %d ammo %d,%d defeated %u,%u state %u\n",
                       map,gen,tick,g->players[0].entity.body.x/65536,g->players[0].entity.body.y/65536,
                       host->health,g->players[1].entity.body.x/65536,g->players[1].entity.body.y/65536,
                       guest->health,host->ammo[4],guest->ammo[4],g->custom.defeated[0],g->custom.defeated[1],
                       g->spawn.actors[g->custom.first_slot].activation.state);
            }
            REQUIRE(tick<1800);
            if(first && !guest->health && !death){
                death=tick;inventory=*guest;REQUIRE(host->health>0 && inventory.ammo[4]<100);
                printf("DEAD %u %d\n",death,inventory.ammo[4]);
            }
            if(first && !restored && i->respawned){
                REQUIRE(i->requested==2 && i->respawned==2 && gen==3+ff && death && tick>=death+301);
                REQUIRE(guest->health==100 && inventory.weapons==guest->weapons &&
                        !memcmp(inventory.ammo,guest->ammo,sizeof inventory.ammo));
                restored=tick;printf("RESTORED %u %d\n",restored,guest->ammo[4]);
            }
            if(first && slot==1 && death && !requests && tick>=death+306){
                ++requests;tap(p,'R');
            }
            if(!first && !map && gen==4+ff && previous_gen!=gen){
                REQUIRE(guest->health==10 && guest->ammo[4]==100 && host->health==10);
                printf("RETRY %u %d\n",tick,guest->ammo[4]);
            }
            if(map && host->health<200 && !(hurt&(1u<<map))){
                hurt|=1u<<map;
                printf("HIT %u %u %d\n",map,tick,host->health);
            }
            unsigned killed=map && g->custom.defeated[0] && (map==1 || g->custom.defeated[1]);
            if(killed && !(defeats&(1u<< (map-1)))){
                REQUIRE(g->custom.actors[0].type==13+map && host->ammo[5]<25 && guest->ammo[5]<25 && host->health>0);
                if(map==2)REQUIRE(g->custom.actors[1].type==7);
                defeats|=1u<<(map-1);shots+=50-host->ammo[5]-guest->ammo[5];
                printf("KILLS %u %u %d\n",map,tick,host->ammo[5]);
            }
            unsigned w=first && ((slot==1 && !death && tick>=75) || restored);
            unsigned s=!slot && wipe && tick>=5 && (!map || killed);
            /* The two sight lines converge on the boss. Stagger the guest's
             * opening shot by half a rocket interval so sprite-sized missiles
             * do not collide with one another on the approach. Input only;
             * retain ammo, damage, death and completion assertions below. */
            unsigned attack=(first && slot==1 && tick>=35 && tick<65) ||
                            (slot<2 && map && !killed && tick>=180+21*slot);
            if(w!=forward)SendMessageW(p->window,w?WM_KEYDOWN:WM_KEYUP,'W',0);
            if(s!=reverse)SendMessageW(p->window,s?WM_KEYDOWN:WM_KEYUP,'S',0);
            if(attack!=fire)SendMessageW(p->window,attack?WM_LBUTTONDOWN:WM_LBUTTONUP,0,0);
            forward=w;reverse=s;fire=attack;previous_tick=tick;previous_gen=gen;
        }
        if(timer){
            LARGE_INTEGER due;due.QuadPart=-10000;
            REQUIRE(SetWaitableTimer(timer,&due,0,NULL,NULL,FALSE));
            REQUIRE(WaitForSingleObject(timer,1000)==WAIT_OBJECT_0);
        }else Sleep(1);
    }
    if(timer)CloseHandle(timer);
    if(!slot){
        SsaCoopCheckedAudioInfo a;
        REQUIRE(ssa_coop_checked_audio_info(c->owner,&a)==1 && !a.device.error && a.device.submitted);
        printf("OUTPUT %llu\n",(unsigned long long)a.device.submitted);
    }
    REQUIRE(requests==(slot==1) && shots>0 && frames>300);
    tap(p,VK_RETURN);
    REQUIRE(coop_service(p,GetTickCount64()) && !c->owner && p->menu_active &&
            p->menu->page==SSA_MENU_MULTIPLAYER && !p->game->frame_game.counter);
    if(p->vulkan)REQUIRE(!ssa_vulkan_validation_errors(p->vulkan));
    if(mode==SSA_RENDER_VULKAN && p->smoke_presentation){SsaVulkanTiming t=ssa_vulkan_timing(p->vulkan);
        REQUIRE(t.resident_frames && p->swapchain_presents);
        printf("GPU %llu %llu %llu\n",(unsigned long long)t.resident_frames,(unsigned long long)p->swapchain_presents,(unsigned long long)t.materialize_bytes);
    }
    printf("PASS %u %u %u %u\n",slot,mode,frames,shots);
}
int wmain(int argc,wchar_t **argv){
    REQUIRE(argc==7);
    setvbuf(stdout,NULL,_IONBF,0);
    unsigned slot=_wtoi(argv[3]),players=_wtoi(argv[4]),ff=_wtoi(argv[5]);
    REQUIRE(slot<players && players>=2 && players<=16 && ff<=1);
    unsigned mode=slot==1?SSA_RENDER_GBA:slot==2 || (!slot && players==2 && ff)?SSA_RENDER_VULKAN:SSA_RENDER_SOFTWARE;
    App *p=calloc(1,sizeof *p);REQUIRE(p && read_rom(p,argv[1]));
    campaign=argv[2];timeBeginPeriod(1);
    setup_peer(p,slot,players,ff,argv[6],mode);
    drive(p,slot,ff,mode);
    REQUIRE(ssa_win32_audio_close(&p->audio));ssa_vulkan_present_reset(p->vulkan);DestroyWindow(p->window);
    if(p->back_dc){SelectObject(p->back_dc,p->back_original);DeleteObject(p->back_bitmap);DeleteDC(p->back_dc);}
    ssa_pc_renderer_free(&p->renderer);ssa_vulkan_close(p->vulkan);
    ssa_native_game_free(p->game);free(p->game);
    free(p->menu);free(p->coop.package);free(p->rom);free(p);
    timeEndPeriod(1);return 0;
}
