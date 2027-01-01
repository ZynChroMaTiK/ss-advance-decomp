#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "achievements_win32.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"achievement storage line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
int main(void){
    wchar_t directory[MAX_PATH],path[MAX_PATH],lock_path[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH,directory));CHECK(GetTempFileNameW(directory,L"ach",0,path));CHECK(DeleteFileW(path));
    static SsaAchievementStore a,b,c;CHECK(ssa_win32_achievements_open(&a,path,1));CHECK(ssa_win32_achievements_open(&b,path,1));
    CHECK(ssa_win32_achievements_store(&a) && GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES);
    a.data.counters[SSA_ACH_KILLS]=70;b.data.counters[SSA_ACH_KILLS]=40;
    CHECK(ssa_win32_achievements_store(&a));CHECK(ssa_win32_achievements_store(&b));CHECK(b.data.counters[SSA_ACH_KILLS]==110);
    a.data.counters[SSA_ACH_KILLS]+=5;CHECK(ssa_win32_achievements_store(&a));CHECK(a.data.counters[SSA_ACH_KILLS]==115);
    CHECK(ssa_win32_achievements_store(&a));CHECK(ssa_win32_achievements_open(&c,path,1) && c.data.counters[SSA_ACH_KILLS]==115);
    CHECK(swprintf(lock_path,MAX_PATH,L"%ls.lock",path)>0);
    HANDLE lock=CreateFileW(lock_path,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_ALWAYS,FILE_FLAG_DELETE_ON_CLOSE,NULL);CHECK(lock!=INVALID_HANDLE_VALUE);
    ++a.data.counters[SSA_ACH_FRAGS];DWORD before=GetTickCount();CHECK(!ssa_win32_achievements_store(&a));CHECK(GetTickCount()-before<1000 && a.data.counters[SSA_ACH_FRAGS]==1 && !a.committed.counters[SSA_ACH_FRAGS]);
    CHECK(CloseHandle(lock));CHECK(ssa_win32_achievements_store(&a));CHECK(ssa_win32_achievements_open(&c,path,1) && c.data.counters[SSA_ACH_FRAGS]==1);
    /* Loading credits chapters, preserves retired boss/session bits, and does not write. */
    SsaAchievements old={0};old.unlocked=UINT64_C(1)|(UINT64_C(1)<<5)|(UINT64_C(1)<<22)|(UINT64_C(1)<<SSA_ACH_WOLFIATOR)|(UINT64_C(1)<<SSA_ACH_PARTY_ONE)|(UINT64_C(1)<<SSA_ACH_PARTICIPATION);old.base_levels=0x03f;old.enemy_types=1u<<10;
    old.counters[SSA_ACH_LEGACY_LEVELS]=6;uint8_t original[64],after[64];CHECK(ssa_achievements_encode(&old,original,sizeof original));
    HANDLE legacy_file=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);DWORD legacy_bytes;
    CHECK(legacy_file!=INVALID_HANDLE_VALUE && WriteFile(legacy_file,original,sizeof original,&legacy_bytes,NULL) && legacy_bytes==sizeof original);CHECK(CloseHandle(legacy_file));
    CHECK(ssa_win32_achievements_open(&c,path,1) && !memcmp(&c.committed,&old,sizeof old));
    CHECK(c.data.unlocked==(old.unlocked|(UINT64_C(1)<<SSA_ACH_EGYPT)) && ssa_achievement_count(&c.data)==1);
    legacy_file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    CHECK(legacy_file!=INVALID_HANDLE_VALUE && ReadFile(legacy_file,after,sizeof after,&legacy_bytes,NULL) && legacy_bytes==sizeof after && !memcmp(original,after,sizeof after));CHECK(CloseHandle(legacy_file));
    CHECK(ssa_win32_achievements_store(&c));CHECK(ssa_win32_achievements_open(&a,path,1) && !memcmp(&a.data,&c.data,sizeof a.data));
    CHECK(a.data.counters[SSA_ACH_LEGACY_LEVELS]==6 && a.data.base_levels==0x03f && a.data.enemy_types==(1u<<10));
    /* The first qualified map migrates V1, concurrent sessions union timed maps. */
    CHECK(!a.data.par_levels && !((a.data.unlocked>>SSA_ACH_PAR_LEVELS)&1));
    CHECK(ssa_win32_achievements_open(&b,path,1));a.data.par_levels=0x555;b.data.par_levels=0xaaa;
    CHECK(ssa_win32_achievements_store(&a) && ssa_win32_achievements_store(&b));
    CHECK(ssa_win32_achievements_open(&c,path,1) && c.data.par_levels==0xfff && ((c.data.unlocked>>SSA_ACH_PAR_LEVELS)&1));
    CHECK(c.data.base_levels==old.base_levels && c.data.enemy_types==old.enemy_types && (c.data.unlocked&old.unlocked)==old.unlocked && c.data.counters[SSA_ACH_LEGACY_LEVELS]==6);
    legacy_file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    CHECK(legacy_file!=INVALID_HANDLE_VALUE && ReadFile(legacy_file,after,sizeof after,&legacy_bytes,NULL) && legacy_bytes==sizeof after && !memcmp(after,"SSACHV02",8));CHECK(CloseHandle(legacy_file));
    CHECK(ssa_win32_achievements_open(&a,path,1) && ssa_win32_achievements_open(&b,path,1));
    a.data.unlocked|=UINT64_C(1)<<SSA_ACH_BOSS_PRION;b.data.unlocked|=UINT64_C(1)<<SSA_ACH_BLANK;
    CHECK(ssa_win32_achievements_store(&a) && ssa_win32_achievements_store(&b));
    CHECK(ssa_win32_achievements_open(&c,path,1) && ((c.data.unlocked>>SSA_ACH_BOSS_PRION)&1) && ((c.data.unlocked>>SSA_ACH_BLANK)&1));
    /* Fresh partial progress survives reopen and concurrent delta merging. */
    CHECK(DeleteFileW(path));CHECK(ssa_win32_achievements_open(&a,path,1));CHECK(ssa_win32_achievements_open(&b,path,1));
    a.data.time_strike_blanks=4;b.data.time_strike_blanks=5;
    CHECK(ssa_win32_achievements_store(&a) && ssa_win32_achievements_store(&b));
    CHECK(ssa_win32_achievements_open(&c,path,1) && c.data.time_strike_blanks==9 && !((c.data.unlocked>>SSA_ACH_BLANK)&1));
    ++a.data.time_strike_blanks;CHECK(ssa_win32_achievements_store(&a));
    CHECK(ssa_win32_achievements_open(&c,path,1) && c.data.time_strike_blanks==10 && ((c.data.unlocked>>SSA_ACH_BLANK)&1));
    CHECK(ssa_win32_achievements_store(&a));CHECK(ssa_win32_achievements_open(&c,path,1) && c.data.time_strike_blanks==10);
    legacy_file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    CHECK(legacy_file!=INVALID_HANDLE_VALUE && ReadFile(legacy_file,after,sizeof after,&legacy_bytes,NULL) && legacy_bytes==64 && !memcmp(after,"SSACHV03",8));CHECK(CloseHandle(legacy_file));
    CHECK(ssa_win32_achievements_open(&a,path,1) && ssa_win32_achievements_open(&b,path,1));
    a.data.cannon_gunrillas=4;b.data.cannon_gunrillas=6;a.data.mental_levels=0x555;b.data.mental_levels=0xaaa;
    a.data.unlocked|=UINT64_C(1)<<SSA_ACH_TOMMY_WINDOW;
    CHECK(ssa_win32_achievements_store(&a) && ssa_win32_achievements_store(&b));
    CHECK(ssa_win32_achievements_open(&c,path,1) && c.data.cannon_gunrillas==10 && c.data.mental_levels==0xfff && ((c.data.unlocked>>SSA_ACH_CANNON_GUNRILLAS)&1) && ((c.data.unlocked>>SSA_ACH_TOMMY_WINDOW)&1));
    CHECK(ssa_win32_achievements_store(&a) && ssa_win32_achievements_open(&c,path,1) && c.data.cannon_gunrillas==10);
    a.data.unlocked|=UINT64_C(1)<<SSA_ACH_WEREBULL_PRION;
    b.data.unlocked|=UINT64_C(1)<<SSA_ACH_ROCKET_CRAB;
    CHECK(ssa_win32_achievements_store(&a) && ssa_win32_achievements_store(&b));
    CHECK(ssa_win32_achievements_open(&c,path,1) && ((c.data.unlocked>>SSA_ACH_WEREBULL_PRION)&1));
    CHECK((c.data.unlocked>>SSA_ACH_ROCKET_CRAB)&1);
    CHECK(c.data.cannon_gunrillas==10 && c.data.mental_levels==0xfff && ((c.data.unlocked>>SSA_ACH_TOMMY_WINDOW)&1));
    /* Clear replaces both disk and pending progress, rather than unioning it. */
    CHECK(!ssa_win32_achievements_clear(NULL));
    SsaAchievements empty={0};c.data.counters[SSA_ACH_KILLS]=999;c.data.par_levels=0xfff;
    CHECK(ssa_win32_achievements_store(&c));
    ++c.data.counters[SSA_ACH_KILLS];SsaAchievements pending=c.data,committed=c.committed;
    lock=CreateFileW(lock_path,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_ALWAYS,FILE_FLAG_DELETE_ON_CLOSE,NULL);CHECK(lock!=INVALID_HANDLE_VALUE);
    before=GetTickCount();CHECK(!ssa_win32_achievements_clear(&c) && GetTickCount()-before<1000);
    CHECK(!memcmp(&c.data,&pending,sizeof pending) && !memcmp(&c.committed,&committed,sizeof committed));
    CHECK(CloseHandle(lock));
    CHECK(SetFileAttributesW(path,FILE_ATTRIBUTE_READONLY));CHECK(!ssa_win32_achievements_clear(&c));
    CHECK(!memcmp(&c.data,&pending,sizeof pending) && !memcmp(&c.committed,&committed,sizeof committed));
    CHECK(SetFileAttributesW(path,FILE_ATTRIBUTE_NORMAL));
    CHECK(ssa_win32_achievements_clear(&c) && !memcmp(&c.data,&empty,sizeof empty) && !memcmp(&c.committed,&empty,sizeof empty));
    CHECK(ssa_win32_achievements_open(&a,path,1) && !memcmp(&a.data,&empty,sizeof empty));
    CHECK(ssa_win32_achievements_store(&c) && ssa_win32_achievements_open(&a,path,1) && !memcmp(&a.data,&empty,sizeof empty));
    c.data.counters[SSA_ACH_KILLS]=1;CHECK(ssa_win32_achievements_store(&c));
    CHECK(ssa_win32_achievements_open(&a,path,1) && a.data.counters[SSA_ACH_KILLS]==1 && !a.data.unlocked && !a.data.mental_levels);
    /* A malformed profile is never silently overwritten. */
    HANDLE f=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);DWORD written;CHECK(f!=INVALID_HANDLE_VALUE && WriteFile(f,"damaged",7,&written,NULL) && written==7);CloseHandle(f);
    CHECK(!ssa_win32_achievements_open(&c,path,1) && c.read_only);c.data.counters[SSA_ACH_KILLS]=1000;CHECK(!ssa_win32_achievements_store(&c));
    f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);char bytes[8]={0};CHECK(f!=INVALID_HANDLE_VALUE && ReadFile(f,bytes,8,&written,NULL) && written==7 && !memcmp(bytes,"damaged",7));CloseHandle(f);
    /* Only an explicit reset may replace corruption and resume recording. */
    CHECK(ssa_win32_achievements_clear(&c) && !c.read_only && !memcmp(&c.data,&empty,sizeof empty));
    CHECK(ssa_win32_achievements_open(&a,path,1) && !memcmp(&a.data,&empty,sizeof empty));
    CHECK(DeleteFileW(path));CHECK(ssa_win32_achievements_open(&c,path,0));c.data.counters[0]=5;CHECK(ssa_win32_achievements_store(&c) && GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES);
    CHECK(ssa_win32_achievements_clear(&c) && !memcmp(&c.data,&empty,sizeof empty) && !memcmp(&c.committed,&empty,sizeof empty) && GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES);
    printf("PASS achievement storage: %u checks; atomic reload/reset, concurrent deltas, contention retry, corruption preservation\n",checks);return 0;
}
