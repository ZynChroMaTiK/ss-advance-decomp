/* Real worker/native catalogue admission; arena selection UI is a later step. */
#define wmain embedded_arena_discovery_entry
#include "../platform/win32/game.c"
#undef wmain
#define CHECK(x) do{if(!(x)){fprintf(stderr,"arena discovery line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void wait_browser(App *a,unsigned page){uint64_t deadline=GetTickCount64()+90000;
    while(a->mods_loading && GetTickCount64()<deadline){CHECK(ssa_menu_step(a->menu,0)==1);++a->menu_wait_ticks;CHECK(browser_poll(a));Sleep(2);}
    CHECK(!a->mods_loading && a->mod_library->ok && a->menu->page==page && a->menu->mods);
}
static void inventory(App *a,unsigned count){ModLibrary *b=a->mod_library;
    fprintf(stderr,"catalogue mods=%u arenas=%u expected=%u campaigns=%u\n",b->view.mod_count,b->view.arena_count,count,b->view.campaign_count);
    for(unsigned i=0;i<b->view.mod_count;++i)fprintf(stderr,"mod%u %s available%u enabled%u deferred%u status=%s\n",i,b->view.mods[i].title,b->view.mods[i].available,b->view.mods[i].enabled,b->view.mods[i].deferred,b->view.mods[i].status);
    CHECK(b->view.mod_count==3 && b->view.arena_count==count && !b->view.campaign_count);
    for(unsigned i=0;i<b->view.mod_count;++i)CHECK(!b->textures[i][0] && !b->kinds[i] && !b->families[i]);
    for(unsigned i=0;i<count;++i){SsaRuntimeMod mod={0};CHECK(b->view.arenas[i].mod<3 && b->view.arenas[i].player_limit==16);
        CHECK(browser_load_package(a,b->arenas[i],&mod) && mod.kind==SSA_MOD_ARENA && !memcmp(mod.identity,b->view.arenas[i].identity,32));
        CHECK(!mod.campaign.count && !mod.graphics.count && !mod.textures.count);ssa_runtime_mod_free(&mod);}
    CHECK(!a->runtime_mod.kind && !a->arena_preview && !a->arena && !a->custom_campaign_enabled);
}
static void receipt_tests(App *a,const wchar_t *path){FILE *f=_wfopen(path,L"rb");long n;uint8_t *data;wchar_t tmp[MAX_PATH],file[MAX_PATH];unsigned mods;size_t at;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>16 && n<1024*1024);rewind(f);data=malloc(n);CHECK(data && fread(data,1,n,f)==(size_t)n);fclose(f);
    memcpy(&mods,data+8,4);at=16+196*mods;CHECK(at+5196<(size_t)n && data[at+4]==SSA_MOD_ARENA);
    CHECK(GetTempPathW(MAX_PATH,tmp) && GetTempFileNameW(tmp,L"arb",0,file));
    for(unsigned test=0;test<7;++test){ModLibrary *b=calloc(1,sizeof(*b));size_t length=(size_t)n;uint8_t *copy=malloc(n+1);CHECK(b && copy);memcpy(copy,data,n);copy[n]=0;
        b->app=a;b->cancel=a->mod_library->cancel;
        if(test==1)copy[7]='3';if(test==2)copy[at+8]=1;if(test==3)copy[at+4172]=1;if(test==4)--length;if(test==5)++length;
        if(test==6)copy[16]^=1;
        f=_wfopen(file,L"wb");CHECK(f && fwrite(copy,1,length,f)==length && !fclose(f));
        CHECK(browser_parse(b,file)==(test==0 || test==6));if(!test)CHECK(b->view.arena_count==3 && !b->view.campaign_count);
        if(test==6)CHECK(b->view.arena_count==1 && strstr(b->view.mods[0].status,"identity changed") && !b->view.mods[0].available);
        free(copy);free(b);
    }
    CHECK(DeleteFileW(file));free(data);
}
int wmain(int argc,wchar_t **argv){App *a=calloc(1,sizeof(*a));WNDCLASSEXW wc={0};unsigned source=99,bad=0;
    CHECK(argc==5 && a);a->rom_path=argv[1];a->mods_directory=argv[2];CHECK(read_rom(a,argv[1]));
    a->game=calloc(1,sizeof(*a->game));a->settings=(SsaSettings)SSA_SETTINGS_DEFAULT;a->settings.renderer=SSA_RENDER_SOFTWARE;a->difficulty=1;a->startup_test=1;
    CHECK(a->game && ssa_native_game_init_campaign(a->game,a->rom,a->rom_size,0,1,NULL)==1);
    CHECK(ssa_win32_audio_open(&a->audio,a->rom,a->rom_size,0,1,0));
    wcscpy_s(a->profile.path,32768,argv[3]);a->render_width=320;a->render_height=240;
    a->bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);a->bitmap.bmiHeader.biWidth=240;a->bitmap.bmiHeader.biHeight=-160;a->bitmap.bmiHeader.biPlanes=1;a->bitmap.bmiHeader.biBitCount=32;
    wc.cbSize=sizeof wc;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(NULL);wc.lpszClassName=CLASS_NAME;CHECK(RegisterClassExW(&wc));
    a->window=CreateWindowExW(0,CLASS_NAME,L"Hidden arena discovery test",WS_OVERLAPPEDWINDOW,0,0,640,480,NULL,NULL,wc.hInstance,a);CHECK(a->window);
    CHECK(begin_menu(a) && browser_begin(a));wait_browser(a,SSA_MENU_TITLE);inventory(a,3);receipt_tests(a,argv[4]);
    ModLibrary *b=a->mod_library;
    for(unsigned i=0;i<3;++i){if(!strcmp(b->view.mods[i].title,"arena"))source=i;
        if(b->view.mods[i].status[0]){CHECK(!b->view.mods[i].available && !b->view.mods[i].enabled);++bad;}}
    CHECK(source<3 && bad==1);
    {unsigned owners[64];for(unsigned i=0;i<3;++i)owners[i]=b->view.arenas[i].mod;
        browser_swap(b,0,2);for(unsigned i=0;i<3;++i)CHECK(b->view.arenas[i].mod==(owners[i]==0?2:owners[i]==2?0:owners[i]));browser_swap(b,0,2);}
    b->view.mods[source].enabled=0;a->menu->mod_changed=1;CHECK(browser_actions(a));
    CHECK(browser_reload(a,SSA_MENU_MODS,0));wait_browser(a,SSA_MENU_MODS);inventory(a,1);
    for(unsigned i=0;i<3;++i)if(!strcmp(b->view.mods[i].title,"arena"))source=i;
    CHECK(b->view.mods[source].deferred && !b->view.mods[source].enabled);
    b->view.mods[source].enabled=1;a->menu->mod_changed=1;CHECK(browser_actions(a) && a->mods_loading);wait_browser(a,SSA_MENU_MODS);inventory(a,3);
    CHECK(render(a) && !IsWindowVisible(a->window));browser_close(a);CHECK(ssa_win32_audio_close(&a->audio));release(a);DestroyWindow(a->window);
    ssa_native_game_free(a->game);free(a->game);ssa_pc_renderer_free(&a->renderer);free(a->menu);free(a->rom);
    if(a->back_dc){SelectObject(a->back_dc,a->back_original);DeleteObject(a->back_bitmap);DeleteDC(a->back_dc);}free(a);UnregisterClassW(CLASS_NAME,wc.hInstance);
    puts("PASS arena catalogue: real worker, source/runtime native admission, capacity/identity capture, invalid-pack isolation, owner reordering, disabled deferred/re-enabled scans, five malformed receipts, changed package ID rejection, no active gameplay consumer");return 0;
}
