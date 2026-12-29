/* Main-game mod catalogue. Worker owns discovery/preparation; UI thread owns
 * settings, simulation and all campaign transitions after the worker joins. */
#include "../../src/preview_digest.h"
enum {MOD_STATE_RECORDS=128,MOD_PATH=2048};
typedef struct ModStateRecord {uint8_t key[32];uint32_t kind,value;} ModStateRecord;
struct ModLibrary {
    SsaRuntimeMod active_graphics;unsigned active_graphics_index;
    SsaModBrowser view;
    wchar_t campaigns[SSA_MOD_BROWSER_CAMPAIGNS][MOD_PATH],textures[SSA_MOD_BROWSER_MODS][MOD_PATH];
    wchar_t arenas[SSA_MOD_BROWSER_CAMPAIGNS][MOD_PATH];
    wchar_t sources[SSA_MOD_BROWSER_CAMPAIGNS][MOD_PATH],choices[SSA_MOD_BROWSER_CAMPAIGNS][128];
    unsigned families[SSA_MOD_BROWSER_MODS],kinds[SSA_MOD_BROWSER_MODS];
    ModStateRecord records[MOD_STATE_RECORDS];unsigned record_count;
    wchar_t state_path[32768];
    HANDLE worker,cancel;App *app;unsigned ok,ticks,ready_ticks;
    ULONGLONG validation_deadline;
    unsigned return_page,return_selection;
    SRWLOCK progress_lock;SsaModLoadingProgress progress;
};
static void browser_progress(ModLibrary *b,unsigned percent,unsigned stage,unsigned current,unsigned total,unsigned resources,const char *title,const char *detail){
    AcquireSRWLockExclusive(&b->progress_lock);
    if(stage==1 && b->progress.stage==1 && percent<b->progress.percent)percent=b->progress.percent;
    b->progress.percent=percent;b->progress.stage=stage;b->progress.current=current;
    b->progress.total=total;b->progress.resources=resources;
    snprintf(b->progress.title,sizeof b->progress.title,"%s",title);
    snprintf(b->progress.detail,sizeof b->progress.detail,"%s",detail);
    ReleaseSRWLockExclusive(&b->progress_lock);
}
static void browser_progress_read(ModLibrary *b,const wchar_t *path){
    uint8_t data[149];DWORD n;uint32_t done,total,fraction=0;const char *detail="Preparing content";
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE)return;
    int ok=ReadFile(f,data,sizeof data,&n,NULL);CloseHandle(f);
    if(!ok || !((n==80 && !memcmp(data,"SSAPRG01",8)) || (n==144 && !memcmp(data,"SSAPRG02",8)) || (n==148 && !memcmp(data,"SSAPRG03",8))) || !memchr(data+16,0,64))return;
    memcpy(&done,data+8,4);memcpy(&total,data+12,4);if(total>32 || done>total)return;
    for(unsigned i=16;i<80 && data[i];++i)if(data[i]<32 || data[i]>126)return;
    if(n>=144){
        if(!memchr(data+80,0,64))return;
        for(unsigned i=80;i<144 && data[i];++i)if(data[i]<32 || data[i]>126)return;
        detail=(const char *)data+80;
    }
    if(n==148){memcpy(&fraction,data+144,4);if(fraction>10000 || (done==total && fraction))return;}
    browser_progress(b,total?(done*10000+fraction)*75/(total*10000):75,1,done<total?done+1:total,total,0,(const char *)data+16,detail);
}
static SsaModBrowser *browser_catalog(App *a){return a->mod_library && !a->mods_loading?&a->mod_library->view:NULL;}
static uint32_t browser_sum(const void *data,size_t n){const uint8_t *p=data;uint32_t h=2166136261u;while(n--)h=(h^*p++)*16777619u;return h;}
static int browser_validation_continue(void *context){ModLibrary *b=context;
    return WaitForSingleObject(b->cancel,0)!=WAIT_OBJECT_0 && GetTickCount64()<b->validation_deadline;}
static int browser_load_package_controlled(App *a,const wchar_t *path,SsaRuntimeMod *mod,const SsaLoadControl *admission){
    FILE *f=_wfopen(path,L"rb");long n;uint8_t *data;int ok;
    if(!f)return 0;
    if(fseek(f,0,SEEK_END) || (n=ftell(f))<=0 || n>SSA_MOD_MAX_BYTES){fclose(f);return 0;}
    rewind(f);data=malloc((size_t)n);if(!data){fclose(f);return 0;}
    ok=1;for(size_t offset=0;offset<(size_t)n;){size_t chunk=(size_t)n-offset;if(chunk>1048576)chunk=1048576;
        if(!ssa_load_continue(admission) || fread(data+offset,1,chunk,f)!=chunk){ok=0;break;}offset+=chunk;}
    fclose(f);
    if(ok){SsaLoadControl control={browser_validation_continue,a->mod_library};
        ok=ssa_runtime_mod_load_controlled(mod,data,(size_t)n,a->rom,a->rom_size,
            admission?admission:a->mods_loading && a->mod_library?&control:NULL)==1;}
    free(data);return ok;
}
static int browser_load_package(App *a,const wchar_t *path,SsaRuntimeMod *mod){return browser_load_package_controlled(a,path,mod,NULL);}
static void browser_arena_menu(App *a){SsaMenu *m=a->menu;ModLibrary *b=a->mod_library;unsigned choice=a->browser_arena_choice;
    if(!m)return;m->net_arena_choice=choice;m->net_custom_arena=choice || a->arena_preview!=NULL;m->net_arena_title[0]=0;
    if(!b || (!choice && !b->view.arena_count))return;
    if(!choice)snprintf(m->net_arena_title,sizeof m->net_arena_title,"Original arenas");
    else if(choice<=b->view.arena_count && b->view.mods[b->view.arenas[choice-1].mod].enabled)
        snprintf(m->net_arena_title,sizeof m->net_arena_title,"%s",b->view.arenas[choice-1].title);
    else snprintf(m->net_arena_title,sizeof m->net_arena_title,"Choose an enabled arena again");
}
static void browser_arena_forget(App *a,unsigned invalid){unsigned selected=a->browser_arena_choice;
    if(a->arena)return;
    if(a->browser_arena_owned){free(a->arena_preview);a->arena_preview=NULL;a->arena_preview_size=0;
        memset(&a->arena_content,0,sizeof a->arena_content);a->browser_arena_owned=0;}
    a->browser_arena_choice=invalid && selected?UINT_MAX:0;browser_arena_menu(a);
}
static int browser_arena_prepare(App *a,unsigned players){ModLibrary *b=a->mod_library;unsigned choice=a->browser_arena_choice;SsaRuntimeMod mod={0};
    if(!choice){if(a->browser_arena_owned)browser_arena_forget(a,0);return 1;}
    if(!b || a->mods_loading || choice>b->view.arena_count || !b->view.mods[b->view.arenas[choice-1].mod].enabled){
        snprintf(a->menu->net_status,sizeof a->menu->net_status,"Choose an enabled arena again.");return 0;}
    if(players>b->view.arenas[choice-1].player_limit){
        snprintf(a->menu->net_status,sizeof a->menu->net_status,"Custom arena allows up to %u players.",b->view.arenas[choice-1].player_limit);return 0;}
    if(a->browser_arena_owned && !memcmp(a->arena_content.identity,b->view.arenas[choice-1].identity,32))return 1;
    if(!browser_load_package(a,b->arenas[choice-1],&mod) || mod.kind!=SSA_MOD_ARENA ||
       memcmp(mod.identity,b->view.arenas[choice-1].identity,32) || mod.arena_content.player_limit!=b->view.arenas[choice-1].player_limit){
        ssa_runtime_mod_free(&mod);snprintf(a->menu->net_status,sizeof a->menu->net_status,"Arena changed or unavailable. Reload mods.");return 0;}
    browser_arena_forget(a,0);a->browser_arena_choice=choice;a->browser_arena_owned=1;
    a->arena_preview=mod.arena_storage;a->arena_preview_size=mod.arena_size;a->arena_content=mod.arena_content;
    mod.arena_storage=NULL;mod.arena_size=0;ssa_runtime_mod_free(&mod);browser_arena_menu(a);return 1;
}
static ModStateRecord *browser_record(ModLibrary *b,const uint8_t key[32],unsigned kind,unsigned create){
    unsigned i;for(i=0;i<b->record_count;++i)if(b->records[i].kind==kind && !memcmp(key,b->records[i].key,32))return &b->records[i];
    if(!create || i==MOD_STATE_RECORDS)return NULL;
    memcpy(b->records[i].key,key,32);b->records[i].kind=kind;b->records[i].value=0;++b->record_count;return &b->records[i];
}
static int browser_store(ModLibrary *b){
    uint8_t data[16+MOD_STATE_RECORDS*40];uint32_t crc;wchar_t temp[32768];HANDLE f;DWORD n;size_t size=12+b->record_count*40;int ok;
    memcpy(data,"SSAMODS2",8);memcpy(data+8,&b->record_count,4);memcpy(data+12,b->records,b->record_count*40);
    crc=browser_sum(data,size);memcpy(data+size,&crc,4);size+=4;
    if(_snwprintf(temp,32768,L"%ls.tmp-%lu",b->state_path,GetCurrentProcessId())<0)return 0;
    f=CreateFileW(temp,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);if(f==INVALID_HANDLE_VALUE)return 0;
    ok=WriteFile(f,data,(DWORD)size,&n,NULL) && n==size && FlushFileBuffers(f);CloseHandle(f);
    if(ok)ok=MoveFileExW(temp,b->state_path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    if(!ok)DeleteFileW(temp);return ok;
}
static void browser_read_state(ModLibrary *b){
    uint8_t data[17+MOD_STATE_RECORDS*40];FILE *f=_wfopen(b->state_path,L"rb");size_t n;uint32_t count,crc;unsigned i,j;
    if(!f)return;n=fread(data,1,sizeof data,f);fclose(f);
    if(n<16 || (memcmp(data,"SSAMODS1",8) && memcmp(data,"SSAMODS2",8)))return;
    memcpy(&count,data+8,4);if(count>MOD_STATE_RECORDS || n!=16+40*count)return;
    memcpy(&crc,data+n-4,4);if(crc!=browser_sum(data,n-4))return;
    memcpy(b->records,data+12,count*40);
    for(i=0;i<count;++i){if(b->records[i].kind>2 || (b->records[i].kind==0?b->records[i].value>1:b->records[i].kind==1?b->records[i].value>65535:b->records[i].value>=SSA_MOD_BROWSER_MODS))return;
        for(j=0;j<i;++j)if(b->records[i].kind==b->records[j].kind && !memcmp(b->records[i].key,b->records[j].key,32))return;}
    b->record_count=count;
}
/* Catalogue indices remain stable across campaign ownership by remapping them
 * whenever a source moves. Never reorder campaign content or identities. */
static void browser_swap(ModLibrary *b,unsigned a,unsigned c){
    SsaBrowserMod mod=b->view.mods[a];wchar_t path[MOD_PATH];unsigned value,i;
    b->view.mods[a]=b->view.mods[c];b->view.mods[c]=mod;
    memcpy(path,b->textures[a],sizeof path);memcpy(b->textures[a],b->textures[c],sizeof path);memcpy(b->textures[c],path,sizeof path);
    value=b->families[a];b->families[a]=b->families[c];b->families[c]=value;
    value=b->kinds[a];b->kinds[a]=b->kinds[c];b->kinds[c]=value;
    for(i=0;i<b->view.campaign_count;++i){unsigned *owner=&b->view.campaigns[i].mod;if(*owner==a)*owner=c;else if(*owner==c)*owner=a;}
    for(i=0;i<b->view.arena_count;++i){unsigned *owner=&b->view.arenas[i].mod;if(*owner==a)*owner=c;else if(*owner==c)*owner=a;}
    b->active_graphics_index=0;
}
static void browser_preferences(ModLibrary *b){
    unsigned i,j,rank[SSA_MOD_BROWSER_MODS];
    for(i=0;i<b->view.mod_count;++i){SsaBrowserMod *m=&b->view.mods[i];ModStateRecord *r=browser_record(b,m->key,0,0);
        m->enabled=m->available && !m->deferred && (!r || r->value);
        r=browser_record(b,m->key,2,0);rank[i]=r?r->value:SSA_MOD_BROWSER_MODS+m->discovery_order;
    }
    for(i=1;i<b->view.mod_count;++i)for(j=i;j && rank[j]<rank[j-1];--j){unsigned r=rank[j];rank[j]=rank[j-1];rank[j-1]=r;browser_swap(b,j,j-1);}
    b->active_graphics_index=0;
    for(i=0;i<b->view.campaign_count;++i){SsaBrowserCampaign *c=&b->view.campaigns[i];ModStateRecord *r=browser_record(b,c->identity,1,0);c->completed=r?r->value:0;}
}
static void browser_notice(App *a,const char *text){a->menu_notice=text;a->menu_notice_ticks=300;}
static int browser_refresh_graphics(App *a){
    const SsaGraphicsOverrides *p;SsaMenu *base=calloc(1,sizeof *base);
    if(!base)return 0;
    if(ssa_menu_init(base,a->rom,a->rom_size,!a->no_music)!=1 || !browser_graphics(a,&p)){free(base);return 0;}
    ssa_graphics_overrides_menu(p,base);
    memcpy(a->menu->tiles,base->tiles,sizeof base->tiles);memcpy(a->menu->logo,base->logo,sizeof base->logo);
    memcpy(a->menu->grid,base->grid,sizeof base->grid);memcpy(a->menu->canvas.fonts,base->canvas.fonts,sizeof base->canvas.fonts);free(base);return browser_music(a);
}
static int browser_reload(App *a,unsigned page,unsigned selection);
static void browser_clear(App *a){ModLibrary *b=a->mod_library;unsigned deferred=0;if(!b)return;
    for(unsigned i=0;i<b->view.mod_count;++i)deferred|=b->view.mods[i].deferred;
    b->record_count=0;browser_preferences(b);
    if(!browser_store(b))browser_notice(a,"Could not clear mod preferences and progress.");
    if(deferred){if(!browser_reload(a,SSA_MENU_SETTINGS,9))browser_notice(a,"Could not reload mods. Restart the game.");return;}
    if(!browser_refresh_graphics(a))browser_notice(a,"Could not refresh mod graphics. Restart the game.");}
static int browser_parse(ModLibrary *b,const wchar_t *receipt){
    App *a=b->app;FILE *f=_wfopen(receipt,L"rb");uint8_t header[16],entry[12+64+4096+1024];unsigned mods,count,i,resources=0,version2,version3,version4;
    if(!f)return 0;b->validation_deadline=GetTickCount64()+300000;
    if(fread(header,1,16,f)!=16 || (memcmp(header,"SSAMENU1",8) && memcmp(header,"SSAMENU2",8) && memcmp(header,"SSAMENU3",8) && memcmp(header,"SSAMENU4",8))){fclose(f);return 0;}
    version4=!memcmp(header,"SSAMENU4",8);version3=version4 || !memcmp(header,"SSAMENU3",8);version2=version3 || !memcmp(header,"SSAMENU2",8);
    memcpy(&mods,header+8,4);memcpy(&count,header+12,4);
    if(mods>SSA_MOD_BROWSER_MODS || count>SSA_MOD_BROWSER_CAMPAIGNS){fclose(f);return 0;}
    b->view.mod_count=mods;
    for(i=0;i<mods;++i){SsaBrowserMod *m=&b->view.mods[i];
        unsigned size=version2?196:192,flag=0;
        if(fread(entry,1,size,f)!=size || !memchr(entry+32,0,64) || !memchr(entry+96,0,96)){fclose(f);return 0;}
        m->discovery_order=i;memcpy(m->key,entry,32);memcpy(m->title,entry+32,64);memcpy(m->status,entry+96,96);
        if(version2)memcpy(&flag,entry+192,4);
        ModStateRecord *r=browser_record(b,m->key,0,0);
        if(flag>1 || (flag && (!r || r->value || m->status[0]))){fclose(f);return 0;}
        m->deferred=flag;m->available=flag;
    }
    for(i=0;i<count;++i){unsigned owner,kind,levels,j;wchar_t path[MOD_PATH],source[MOD_PATH]={0},choice[128]={0};char encoded[128];SsaRuntimeMod mod={0};
        if(!browser_validation_continue(b)){fclose(f);return 0;}
        if(fread(entry,1,sizeof entry,f)!=sizeof entry){fclose(f);return 0;}
        if(version3){
            if(fread(source,1,sizeof source,f)!=sizeof source || !wmemchr(source,0,MOD_PATH) || !source[0] ||
               fread(encoded,1,sizeof encoded,f)!=sizeof encoded || !memchr(encoded,0,sizeof encoded) ||
               !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,encoded,-1,choice,128)){fclose(f);return 0;}}
        memcpy(&owner,entry,4);memcpy(&kind,entry+4,4);memcpy(&levels,entry+8,4);memcpy(path,entry+76,4096);
        if(owner>=mods || b->view.mods[owner].deferred || (kind!=1 && kind!=2 && kind!=3 && !(version4 && kind==SSA_MOD_ARENA)) || levels>16 || !wmemchr(path,0,MOD_PATH) || !memchr(entry+12,0,64)){fclose(f);return 0;}
        if(kind==SSA_MOD_ARENA){if(levels){fclose(f);return 0;}
            for(j=4172;j<sizeof entry;++j)if(entry[j]){fclose(f);return 0;}}
        for(j=0;j<16;++j)if(!memchr(entry+4172+j*64,0,64)){fclose(f);return 0;}
        browser_progress(b,75+(count?i*24/count:0),2,owner+1,mods,resources,b->view.mods[owner].title,"Validating game content");
        if(!browser_load_package(a,path,&mod) || mod.kind!=kind || (kind==1 && mod.campaign.count!=levels)){
            ssa_runtime_mod_free(&mod);snprintf(b->view.mods[owner].status,96,"Runtime validation failed");continue;}
        if(kind==SSA_MOD_ARENA){uint8_t key[32];ssa_preview_sha256((const uint8_t *)mod.id,strlen(mod.id),key);
            if(memcmp(key,b->view.mods[owner].key,32)){ssa_runtime_mod_free(&mod);snprintf(b->view.mods[owner].status,96,"Runtime package identity changed");continue;}}
        if(kind==SSA_MOD_ARENA){unsigned index=b->view.arena_count++;
            b->view.arenas[index].mod=owner;b->view.arenas[index].player_limit=mod.arena_content.player_limit;
            memcpy(b->view.arenas[index].identity,mod.identity,32);
            if(choice[0])memcpy(b->view.arenas[index].title,entry+12,64);
            else snprintf(b->view.arenas[index].title,64,"%.63s",mod.title);
            wcscpy_s(b->arenas[index],MOD_PATH,path);
        }else if(kind==1){unsigned index=b->view.campaign_count++;SsaBrowserCampaign *c=&b->view.campaigns[index];
            c->mod=owner;c->count=levels;memcpy(c->title,entry+12,64);memcpy(c->levels,entry+4172,1024);memcpy(c->identity,mod.campaign.identity,32);
            wcscpy_s(b->campaigns[index],MOD_PATH,path);
            wcscpy_s(b->sources[index],MOD_PATH,source);wcscpy_s(b->choices[index],128,choice);
        }else{wcscpy_s(b->textures[owner],MOD_PATH,path);b->kinds[owner]=kind;
            b->families[owner]=kind==SSA_MOD_GRAPHICS?ssa_graphics_overrides_family_mask(&mod.graphics):1u<<mod.textures.family;}
        if(kind==SSA_MOD_ARENA)++resources;
        else if(kind==SSA_MOD_GRAPHICS)resources+=mod.graphics.count;
        else if(kind==SSA_MOD_TEXTURES)resources+=mod.textures.count*3;
        else{resources+=mod.campaign.count+mod.campaign.panel_count;
            if(mod.campaign.event_music)resources+=mod.campaign.event_music_count;
            else for(j=0;j<mod.campaign.count;++j)resources+=mod.campaign.music_sizes[j]!=0;}
        for(j=0;j<SSA_MUSIC_COUNT;++j)resources+=mod.music_replacements.sizes[j]!=0;
        resources+=mod.sound_replacements.count+mod.campaign.sounds.count;
        browser_progress(b,75+(count?(i+1)*24/count:24),2,owner+1,mods,resources,b->view.mods[owner].title,"Content validated");
        b->view.mods[owner].available=1;ssa_runtime_mod_free(&mod);
    }
    i=fgetc(f)==EOF;fclose(f);
    for(unsigned j=0;j<mods;++j)if(b->view.mods[j].status[0])b->view.mods[j].available=0;
    return (int)i;
}
static DWORD WINAPI browser_worker(void *context){
    ModLibrary *b=context;App *a=b->app;wchar_t exe[32768],script[32768],python[32768],tmp[MAX_PATH],receipt[MAX_PATH],progress[MAX_PATH+16],disabled[MAX_PATH+16],*slash,*line;
    wchar_t lease_pid[32];const wchar_t *args[20];unsigned count=0,i;size_t used=0;STARTUPINFOW start={0};PROCESS_INFORMATION process={0};DWORD code=1,n;
    {DWORD attr=GetFileAttributesW(a->mods_directory?a->mods_directory:L"mods");
        if(attr==INVALID_FILE_ATTRIBUTES && (GetLastError()==ERROR_FILE_NOT_FOUND || GetLastError()==ERROR_PATH_NOT_FOUND)){b->ok=1;return 0;}}
    {WIN32_FIND_DATAW found;HANDLE search;unsigned candidates=0;
        const wchar_t *directory=a->mods_directory?a->mods_directory:L"mods";
        if(_snwprintf(script,32768,L"%ls\\*",directory)<0)return 1;
        search=FindFirstFileW(script,&found);
        if(search!=INVALID_HANDLE_VALUE){do{const wchar_t *ext=wcsrchr(found.cFileName,L'.');
            if(found.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){
                if(wcscmp(found.cFileName,L".") && wcscmp(found.cFileName,L"..") &&
                   _snwprintf(script,32768,L"%ls\\%ls\\mod.json",directory,found.cFileName)>0 && GetFileAttributesW(script)!=INVALID_FILE_ATTRIBUTES)++candidates;
            }else if(ext && (!_wcsicmp(ext,L".gro") || !_wcsicmp(ext,L".ssm") || !_wcsicmp(ext,L".ssaproj") || !_wcsicmp(ext,L".json") || !_wcsicmp(ext,L".ssamod")))++candidates;
        }while(FindNextFileW(search,&found));FindClose(search);}
        if(!candidates){b->ok=1;return 0;}}
    n=GetModuleFileNameW(NULL,exe,32768);if(!n || n>=32768 || !(slash=wcsrchr(exe,L'\\')))return 1;*slash=0;
    if(_snwprintf(script,32768,L"%ls\\mod-tools\\mod_browser.py",exe)<0)return 1;
    n=GetEnvironmentVariableW(L"SSA_PYTHON",python,32768);if(n>=32768)return 1;if(!n)wcscpy_s(python,32768,L"python");
    n=GetTempPathW(MAX_PATH,tmp);if(!n || n>=MAX_PATH || !GetTempFileNameW(tmp,L"smb",0,receipt))return 1;
    if(_snwprintf(progress,MAX_PATH+16,L"%ls.progress",receipt)<0){DeleteFileW(receipt);return 1;}
    line=calloc(32768,sizeof(*line));if(!line){DeleteFileW(receipt);return 1;}
    if(_snwprintf(disabled,MAX_PATH+16,L"%ls.disabled",receipt)<0){DeleteFileW(receipt);free(line);return 1;}
    {uint8_t data[12+MOD_STATE_RECORDS*32];unsigned keys=0;FILE *f;
        memcpy(data,"SSADIS01",8);
        for(i=0;i<b->record_count;++i)if(!b->records[i].kind && !b->records[i].value){memcpy(data+12+32*keys,b->records[i].key,32);++keys;}
        memcpy(data+8,&keys,4);f=_wfopen(disabled,L"wb");if(!f)goto done;
        int ok=fwrite(data,1,12+32*keys,f)==12+32*keys;if(fclose(f))ok=0;if(!ok)goto done;}
    args[count++]=python;args[count++]=L"-E";args[count++]=L"-s";args[count++]=L"-X";args[count++]=L"utf8";
    args[count++]=script;args[count++]=a->mods_directory?a->mods_directory:L"mods";args[count++]=L"--rom";args[count++]=a->rom_path;
    args[count++]=L"--receipt";args[count++]=receipt;args[count++]=L"--progress";args[count++]=progress;
    args[count++]=L"--disabled-keys";args[count++]=disabled;
    args[count++]=L"--reload-sources";
    args[count++]=L"--arenas";
    _snwprintf(lease_pid,32,L"%lu",GetCurrentProcessId());args[count++]=L"--lease-pid";args[count++]=lease_pid;
    for(i=0;i<count;++i)if(!source_argument(line,&used,args[i]))goto done;
    start.cb=sizeof start;start.dwFlags=STARTF_USESHOWWINDOW;start.wShowWindow=SW_HIDE;
    if(CreateProcessW(NULL,line,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,NULL,&start,&process)){
        HANDLE handles[2]={process.hProcess,b->cancel};DWORD wait;ULONGLONG deadline=GetTickCount64()+300000;
        do{wait=WaitForMultipleObjects(2,handles,FALSE,50);browser_progress_read(b,progress);}
        while(wait==WAIT_TIMEOUT && GetTickCount64()<deadline);
        if(wait==WAIT_OBJECT_0)GetExitCodeProcess(process.hProcess,&code);
        else{TerminateProcess(process.hProcess,1);WaitForSingleObject(process.hProcess,5000);}
        CloseHandle(process.hThread);CloseHandle(process.hProcess);
        if(!code)b->ok=browser_parse(b,receipt);
    }
done:DeleteFileW(receipt);DeleteFileW(progress);DeleteFileW(disabled);free(line);return code;
}
static int browser_reload(App *a,unsigned page,unsigned selection){
    ModLibrary *b=a->mod_library;if(!b || b->worker)return 0;
    browser_arena_forget(a,1); /* Catalogue indices cannot survive a rescan. */
    /* Detach the UI before the worker mutates catalogue ownership. */
    a->menu->mods=NULL;a->mods_loading=1;ResetEvent(b->cancel);
    b->ok=b->ticks=b->ready_ticks=0;b->return_page=page;b->return_selection=selection;
    memset(&b->view,0,sizeof b->view);memset(b->campaigns,0,sizeof b->campaigns);memset(b->textures,0,sizeof b->textures);
    memset(b->arenas,0,sizeof b->arenas);
    memset(b->families,0,sizeof b->families);memset(b->kinds,0,sizeof b->kinds);
    b->active_graphics_index=0;ssa_runtime_mod_free(&b->active_graphics);
    browser_progress(b,0,0,0,0,0,"Scanning mods","Finding installed mods");memset(&a->menu->mod_loading,0,sizeof a->menu->mod_loading);
    a->menu->page=a->menu->draw_page=SSA_MENU_MODS_LOADING;a->menu->fade_volume=a->menu->fading=0;a->menu_wait_ticks=0;
    b->worker=CreateThread(NULL,0,browser_worker,b,0,NULL);
    if(!b->worker){a->mods_loading=0;a->menu->mods=&b->view;a->menu->page=a->menu->draw_page=page;return 0;}return 1;
}
static int browser_begin(App *a){
    if(a->arena_preview)return 1; /* This process owns one sealed custom-arena selection. */
    ModLibrary *b;if(a->mod_library)return 1;
    b=calloc(1,sizeof(*b));if(!b)return 0;a->mod_library=b;b->app=a;InitializeSRWLock(&b->progress_lock);
    browser_progress(b,0,0,0,0,0,"Scanning mods","Finding installed mods");memset(&a->menu->mod_loading,0,sizeof a->menu->mod_loading);
    if(_snwprintf(b->state_path,32768,L"%ls.mods",a->profile.path[0]?a->profile.path:L"save.dat")<0)return 0;
    browser_read_state(b);b->cancel=CreateEventW(NULL,TRUE,FALSE,NULL);if(!b->cancel)return 0;
    b->return_page=SSA_MENU_TITLE;
    a->menu->page=a->menu->draw_page=SSA_MENU_MODS_LOADING;a->menu->logo_y=-64;a->menu->fade_volume=a->menu->fading=0;
    a->menu->mods=NULL;a->mods_loading=1;
    b->worker=CreateThread(NULL,0,browser_worker,b,0,NULL);return b->worker!=NULL;
}
static int browser_poll(App *a){
    ModLibrary *b=a->mod_library;++b->ticks;
    AcquireSRWLockShared(&b->progress_lock);a->menu->mod_loading=b->progress;ReleaseSRWLockShared(&b->progress_lock);
    if(WaitForSingleObject(b->worker,0)!=WAIT_OBJECT_0 || a->menu_wait_ticks<30)return 1;
    if(b->ok)a->menu->mod_loading.percent=100;a->menu->mod_loading.stage=b->ok?3:4;
    if(++b->ready_ticks<6)return 1;
    CloseHandle(b->worker);b->worker=NULL;a->mods_loading=0;
    if(!b->ok){memset(&b->view,0,sizeof b->view);browser_notice(a,"Mod loading failed. Check Python and the mods folder.");}
    browser_preferences(b);a->menu->mods=&b->view;coop_catalog_refresh(a);
    browser_arena_menu(a);
    {const SsaGraphicsOverrides *p;if(!browser_graphics(a,&p))return 0;ssa_graphics_overrides_menu(p,a->menu);}
    if(!browser_music(a))return 0;
    a->menu->page=a->menu->draw_page=b->return_page;a->menu->marker=65535;a->menu->counter=0;
    a->menu->selection=b->return_selection;a->menu->offset=0;
    if(b->return_page==SSA_MENU_MODS){
        if(a->menu->selection>=b->view.mod_count)a->menu->selection=0;
    }
    return 1;
}
static void browser_close(App *a){ModLibrary *b=a->mod_library;if(!b)return;
    if(b->worker){SetEvent(b->cancel);WaitForSingleObject(b->worker,INFINITE);CloseHandle(b->worker);}
    if(b->cancel)CloseHandle(b->cancel);ssa_runtime_mod_free(&b->active_graphics);free(b);a->mod_library=NULL;}
/* Merge validated packages in displayed order. The cache owns deep copies,
 * so transient packages can be freed before any game starts. */
static int browser_graphics(App *a,const SsaGraphicsOverrides **out){
    ModLibrary *b=a->mod_library;unsigned i;*out=NULL;
    if(a->runtime_mod.kind==SSA_MOD_GRAPHICS || (!a->browser_session && a->runtime_mod.combined_graphics)){
        if(a->runtime_mod.graphics.count)*out=&a->runtime_mod.graphics;return 1;}
    if(!b || a->mods_loading)return 1;
    if(!b->active_graphics_index){SsaRuntimeMod next={0};
        for(i=0;i<b->view.mod_count;++i)if(b->view.mods[i].enabled && b->textures[i][0]){
            SsaRuntimeMod layer={0};int ok=browser_load_package(a,b->textures[i],&layer);
            if(ok && layer.kind==SSA_MOD_GRAPHICS){
                if(layer.graphics.count)ok=ssa_graphics_overrides_merge(&next.graphics,&layer.graphics)==1;
                if(ok)ok=ssa_music_replacements_merge(&next.music_replacements,&layer.music_replacements)==1;
                if(ok)ok=ssa_sound_bank_merge(&next.sound_replacements,&layer.sound_replacements)==1;
            }
            else if(ok && layer.kind==SSA_MOD_TEXTURES){
                SsaGraphicsRecord records[121*3];SsaGraphicsOverrides view={0};unsigned j,m;
                view.storage=layer.textures.storage;view.records=records;
                for(j=0;j<layer.textures.count;++j){const SsaTextureOverrideRecord *r=&layer.textures.records[j];const uint8_t *pixels=r->pixels;
                    for(m=0;m<3;++m){SsaGraphicsRecord *d=&records[view.count++];
                        *d=(SsaGraphicsRecord){0,layer.textures.family,r->index*3+m,r->width>>m,r->height>>m,0,pixels};
                        d->size=(size_t)d->width*d->height;pixels+=d->size;}}
                ok=ssa_graphics_overrides_merge(&next.graphics,&view)==1;
            }else ok=0;
            ssa_runtime_mod_free(&layer);if(!ok){ssa_runtime_mod_free(&next);return 0;}
        }
        ssa_runtime_mod_free(&b->active_graphics);b->active_graphics=next;b->active_graphics_index=1;
    }
    if(b->active_graphics.graphics.count)*out=&b->active_graphics.graphics;return 1;
}
static int browser_music(App *a){
    const SsaMusicReplacements *bank=NULL;
    const SsaSoundBank *sounds=NULL;
    if(a->arena && a->arena_mod_enabled){
        bank=&a->runtime_mod.music_replacements;sounds=&a->runtime_mod.sound_replacements;
    }else if(!a->arena){
        if(a->runtime_mod.kind==SSA_MOD_GRAPHICS || (!a->browser_session && a->runtime_mod.original_xm))bank=&a->runtime_mod.music_replacements;
        else if(a->mod_library && !a->mods_loading)bank=&a->mod_library->active_graphics.music_replacements;
        if(a->runtime_mod.kind==SSA_MOD_GRAPHICS || (!a->browser_session && a->runtime_mod.original_sounds))sounds=&a->runtime_mod.sound_replacements;
        else if(a->mod_library && !a->mods_loading)sounds=&a->mod_library->active_graphics.sound_replacements;
    }
    return (!a->arena || ssa_win32_audio_campaign_sounds(&a->audio,NULL)) &&
        ssa_win32_audio_original_music(&a->audio,bank) && ssa_win32_audio_original_sounds(&a->audio,sounds);
}
static int browser_apply_graphics(App *a,SsaNativeGame *g){
    const SsaGraphicsOverrides *graphics;if(g->arena_mode){
        return !a->arena_mod_enabled || !a->runtime_mod.graphics.count ||
            ssa_graphics_overrides_apply_arena(&a->runtime_mod.graphics,g)==1;
    }
    if(!browser_graphics(a,&graphics))return 0;
    if(graphics){if(ssa_graphics_overrides_apply(graphics,g)!=1)return 0;if(!g->room_preview)a->browser_modified=1;}
    return 1;
}
static int browser_apply_walls(App *a,SsaNativeGame *g){
    if(g->room_preview){if(!a->runtime_mod.combined_graphics && (!a->browser_session || !a->mod_library))return 1;
        return browser_apply_graphics(a,g);}
    return browser_apply_graphics(a,g);
}
static int browser_return(App *a){
    a->mod_screen_active=a->mod_story_exit_ready=0;
    ssa_win32_audio_end_custom_music(&a->audio);
    if(!ssa_win32_audio_campaign_sounds(&a->audio,NULL))return 0;
    release(a);a->custom_campaign_enabled=0;
    if(a->browser_session)a->browser_session=2;
    a->screen_active=a->death_active=a->reload=a->advance=a->net_active=a->map_active=a->story_active=a->level_revealing=0;
    if(!begin_menu(a))return 0;
    a->menu->page=a->menu->draw_page=SSA_MENU_MAIN;a->menu->selection=0;a->menu->offset=0;a->menu->marker=0;
    ssa_win32_audio_menu_command(&a->audio,8,a->level,!a->no_music);return render(a);
}
static int browser_bind_game(App *a,SsaNativeGame *next){
    a->mod_story_exit_ready=0;
    if(!level_options(a,next))return 0;
    release(a);ssa_pc_renderer_free(&a->renderer);ssa_native_game_free(a->game);free(a->game);a->game=next;
    if(ssa_win32_audio_active(&a->audio)){SsaNativeAudioOps ops={ssa_win32_audio_play,ssa_win32_audio_stop,&a->audio,ssa_win32_audio_play_at,ssa_win32_audio_listen,ssa_win32_audio_move,ssa_win32_audio_music,ssa_win32_audio_source};
        if(!ssa_win32_audio_screen(&a->audio,0,21) || ssa_native_game_bind_audio(next,&ops)<0)return 0;
    }
    a->menu_active=a->menu_pressed=a->screen_active=a->net_active=a->map_active=a->story_active=a->death_active=a->reload=a->advance=0;
    a->level=0;a->browser_modified=0;a->level_revealing=a->level_fade=0;
    capture(a);return render(a);
}
static int browser_start(App *a,unsigned index,unsigned level){
    ModLibrary *b=a->mod_library;SsaRuntimeMod mod={0};SsaNativeGame *next;SsaBrowserCampaign *c;
    if(!b || index>=b->view.campaign_count)return 0;c=&b->view.campaigns[index];
    if(!b->view.mods[c->mod].enabled || level>=c->count || (level && !(c->completed&(1u<<(level-1)))))return 0;
    if(!browser_load_package(a,b->campaigns[index],&mod) || mod.kind!=SSA_MOD_CAMPAIGN || memcmp(mod.campaign.identity,c->identity,32)){
        ssa_runtime_mod_free(&mod);browser_notice(a,"Mod data changed. Restart the game to reload mods.");return 1;}
    next=calloc(1,sizeof(*next));if(!next){ssa_runtime_mod_free(&mod);return 0;}
    mod.campaign.index=level;
    if(ssa_campaign_preview_begin(&mod.campaign,next,a->rom,a->rom_size)!=1 || !browser_apply_graphics(a,next) || !level_options(a,next) ||
       ssa_native_game_balance(next,next->damage.alternate_balance,ssa_combat_difficulty(&next->damage),1)!=1 ||
       ssa_campaign_preview_checkpoint(&mod.campaign,next)!=1){ssa_native_game_free(next);free(next);ssa_runtime_mod_free(&mod);return 0;}
    /* Retire the previous game before releasing the old immutable campaign. */
    if(!browser_bind_game(a,next)){ssa_runtime_mod_free(&mod);return 0;}
    browser_arena_forget(a,0);
    memset(&a->statistics,0,sizeof a->statistics);memset(&a->statistics_rows,0,sizeof a->statistics_rows);
    a->completion_recorded=a->tally_recorded=a->completion_setting=0;
    reload_signature(&mod,a->reload_extras);
    ssa_campaign_preview_free(&a->custom_campaign);a->custom_campaign=mod.campaign;memset(&mod.campaign,0,sizeof mod.campaign);ssa_runtime_mod_free(&mod);
    a->custom_checkpoint_enabled=0;a->custom_campaign_enabled=1;a->browser_session=1;a->browser_campaign=index;a->serious_disqualified=0;
    return custom_presentation_enter(a,level==0);
}
static int browser_retry(App *a){
    unsigned lives=a->game->game.life_game.continue_flag;SsaNativeGame *next=calloc(1,sizeof(*next));
    if(!next)return 0;
    if(ssa_campaign_preview_begin(&a->custom_campaign,next,a->rom,a->rom_size)!=1){ssa_native_game_free(next);free(next);return 0;}
    if(!browser_apply_walls(a,next)){ssa_native_game_free(next);free(next);return 0;}
    if(!browser_bind_game(a,next) || !custom_campaign_music(a))return 0;
    next->game.life_game.continue_flag=next->gameplay.life_game.continue_flag=(uint8_t)lives;a->serious_disqualified=0;return 1;
}
static void serious_menu_refresh(App *a){
    if(a->menu){a->menu->mental_unlocked=ssa_serious_unlocked(&a->serious_progress,ssa_advance_progress_key,12);
        a->menu->level_progress=&a->level_progress;}
    ModLibrary *b=a->mod_library;
    if(b)for(unsigned i=0;i<b->view.campaign_count;++i){SsaBrowserCampaign *c=&b->view.campaigns[i];
        c->mental_unlocked=ssa_serious_unlocked(&a->serious_progress,c->identity,c->count);}
    for(unsigned i=0;i<a->coop.catalog.count;++i){SsaBrowserCampaign *c=&a->coop.catalog.campaigns[i];
        const uint8_t *key=a->coop.catalog_kinds[i]==2?ssa_advance_progress_key:a->coop.catalog_kinds[i]==1?c->progress_identity:c->identity;
        c->mental_unlocked=ssa_serious_unlocked(&a->serious_progress,key,c->count);}
}
static void browser_completed(App *a,unsigned level){
    ModLibrary *b=a->mod_library;SsaBrowserCampaign *c=&b->view.campaigns[a->browser_campaign];ModStateRecord *r;
    if(!a->serious_disqualified)serious_complete(a,c->identity,c->count,level,a->settings.alternate_balance?SSA_ENEMY_BALANCE_SE1:0,a->settings.alternate_balance?a->balance_difficulty:a->difficulty);
    c->completed|=1u<<level;r=browser_record(b,c->identity,1,1);if(r)r->value=c->completed;
    if(!r || !browser_store(b))browser_notice(a,"Could not save custom campaign progress.");
    a->serious_disqualified=0;
}
static int browser_actions(App *a){ModLibrary *b=a->mod_library;unsigned i;if(!b || a->mods_loading)return 1;
    if(a->menu->net_arena_changed){unsigned choice=a->menu->net_arena_choice;a->menu->net_arena_changed=0;
        if(!a->arena && (!choice || (choice<=b->view.arena_count && b->view.mods[b->view.arenas[choice-1].mod].enabled))){
            if(!choice)browser_arena_forget(a,0);else a->browser_arena_choice=choice;
            a->menu->net_status[0]=0;browser_arena_menu(a);
        }else snprintf(a->menu->net_status,sizeof a->menu->net_status,"Choose an enabled arena.");}
    if(a->menu->mod_changed || a->menu->mod_move){unsigned stored=1,reload=0;
        if(a->menu->mod_move){unsigned index=a->menu->selection;int other=(int)index+a->menu->mod_move;
            if(index<b->view.mod_count && other>=0 && (unsigned)other<b->view.mod_count){browser_swap(b,index,(unsigned)other);a->menu->selection=(unsigned)other;}
            a->menu->mod_move=0;
        }
        b->active_graphics_index=0;
        for(i=0;i<b->view.mod_count;++i){ModStateRecord *r=browser_record(b,b->view.mods[i].key,0,1);if(r)r->value=b->view.mods[i].enabled;else stored=0;
            reload|=b->view.mods[i].enabled && b->view.mods[i].deferred;
            r=browser_record(b,b->view.mods[i].key,2,1);if(r)r->value=i;else stored=0;}
        if(!stored || !browser_store(b))browser_notice(a,"Could not save mod preferences.");a->menu->mod_changed=0;
        if(a->browser_arena_choice && a->browser_arena_choice<=b->view.arena_count &&
           !b->view.mods[b->view.arenas[a->browser_arena_choice-1].mod].enabled)browser_arena_forget(a,1);
        if(reload)return browser_reload(a,SSA_MENU_MODS,a->menu->selection);
        if(!browser_refresh_graphics(a))return 0;
        coop_catalog_refresh(a);
    }
    if(a->menu->custom_start){a->menu->custom_start=0;
        if(a->settings.alternate_balance){a->balance_difficulty=a->menu->difficulty;a->difficulty=ssa_balance_base(SSA_ENEMY_BALANCE_SE1,a->balance_difficulty);}
        return browser_start(a,a->menu->custom_campaign,a->menu->custom_level);}
    return 1;
}
