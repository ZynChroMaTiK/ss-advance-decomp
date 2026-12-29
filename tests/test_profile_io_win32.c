#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include "../platform/win32/profile_win32.h"
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"profile IO line%d: %s\n",__LINE__,#x);return 1;}}while(0)
static int level_io(SsaWin32Profile *profile){
    static SsaLevelProgress p,q;uint8_t custom[32]={99};wchar_t path[32768];DWORD n;uint8_t bad[3]={0};
    CHECK(ssa_win32_level_progress_store(profile,&p,NULL,0,0,0,0,1));
    CHECK(ssa_win32_level_progress_open(profile,&p) && ssa_win32_level_progress_open(profile,&q));
    CHECK(ssa_win32_level_progress_store(profile,&p,ssa_advance_progress_key,12,0,0,2,0));
    CHECK(ssa_win32_level_progress_store(profile,&q,ssa_advance_progress_key,12,0,SSA_ENEMY_BALANCE_SE1,0,0));
    CHECK(ssa_win32_level_progress_open(profile,&p));
    const SsaLevelRecord *r=ssa_level_progress_find(&p,ssa_advance_progress_key,12);
    CHECK(ssa_level_progress_best(r,0,0)==3 && ssa_level_progress_best(r,0,1)==1);
    CHECK(ssa_win32_level_progress_store(profile,&q,ssa_advance_progress_key,12,0,0,0,0));
    CHECK(ssa_level_progress_best(ssa_level_progress_find(&q,ssa_advance_progress_key,12),0,0)==3);
    CHECK(ssa_win32_level_progress_store(profile,&p,custom,2,1,SSA_ENEMY_BALANCE_SE1,5,0));
    CHECK(ssa_win32_level_progress_store(profile,&q,ssa_advance_progress_key,12,11,SSA_ENEMY_BALANCE_SE1,4,0));
    CHECK(ssa_win32_level_progress_open(profile,&p) && p.count==2);
    CHECK(swprintf(path,32768,L"%ls.difficulty",profile->path)>0);
    CHECK(SetFileAttributesW(path,FILE_ATTRIBUTE_READONLY));
    CHECK(!ssa_win32_level_progress_store(profile,&p,NULL,0,0,0,0,1));
    CHECK(SetFileAttributesW(path,FILE_ATTRIBUTE_NORMAL));
    CHECK(ssa_win32_level_progress_open(profile,&p) && p.count==2);
    CHECK(ssa_win32_level_progress_store(profile,&q,NULL,0,0,0,0,1));
    CHECK(ssa_win32_level_progress_store(profile,&p,custom,2,0,0,1,0));
    CHECK(!ssa_level_progress_find(&p,ssa_advance_progress_key,12));
    r=ssa_level_progress_find(&p,custom,2);CHECK(ssa_level_progress_best(r,0,0)==2 && !ssa_level_progress_best(r,1,1));
    HANDLE f=CreateFileW(path,GENERIC_WRITE,0,NULL,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);CHECK(f!=INVALID_HANDLE_VALUE);
    CHECK(WriteFile(f,bad,sizeof bad,&n,NULL) && n==sizeof bad);CloseHandle(f);
    CHECK(!ssa_win32_level_progress_open(profile,&q));
    CHECK(!ssa_win32_level_progress_store(profile,&p,custom,2,1,0,2,0));
    CHECK(ssa_level_progress_best(ssa_level_progress_find(&p,custom,2),1,0)==3);
    f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);CHECK(f!=INVALID_HANDLE_VALUE);
    CHECK(GetFileSize(f,NULL)==sizeof bad);CloseHandle(f);
    CHECK(ssa_win32_level_progress_store(profile,&p,NULL,0,0,0,0,1) && ssa_win32_level_progress_open(profile,&q) && !q.count);
    CHECK(ssa_win32_level_progress_store(profile,&p,custom,2,1,0,2,0));CHECK(DeleteFileW(path));
    CHECK(ssa_win32_level_progress_store(profile,&p,custom,2,0,0,0,0));
    CHECK(!ssa_level_progress_best(ssa_level_progress_find(&p,custom,2),1,0));
    CHECK(ssa_win32_level_progress_store(profile,&p,NULL,0,0,0,0,1));return 0;
}
int wmain(int argc,wchar_t **argv){
    SsaWin32Profile p={0},q={0};HANDLE blocker;DWORD n;uint8_t bad[3]={0};
    CHECK(argc==2);CHECK(ssa_win32_profile_open(&p,argv[1],1));
    CHECK(ssa_win32_profile_store(&p,SSA_SAVE_CLEAR,0));
    CHECK(ssa_win32_profile_store(&p,SSA_SAVE_COMPLETE,5));
    blocker=CreateFileW(argv[1],GENERIC_READ,FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(blocker!=INVALID_HANDLE_VALUE);
    CHECK(!ssa_win32_profile_store(&p,SSA_SAVE_LANGUAGE,2));
    CHECK(p.data.completed==32 && p.data.language==2 && p.last_error==ERROR_SHARING_VIOLATION);
    CloseHandle(blocker);
    CHECK(ssa_win32_profile_open(&q,argv[1],1) && q.data.completed==32 && !q.data.language);
    CHECK(ssa_win32_profile_store(&p,SSA_SAVE_LANGUAGE,2));
    CHECK(ssa_win32_profile_open(&q,argv[1],1) && q.data.completed==32 && q.data.language==2);
    /* Another writer's explicit clear must still win over stale session bits. */
    CHECK(ssa_win32_profile_store(&q,SSA_SAVE_CLEAR,0));
    CHECK(ssa_win32_profile_store(&p,SSA_SAVE_COMPLETE,1) && p.data.completed==2);
    blocker=CreateFileW(argv[1],GENERIC_WRITE,0,NULL,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(blocker!=INVALID_HANDLE_VALUE);CHECK(WriteFile(blocker,bad,sizeof bad,&n,NULL) && n==sizeof bad);CloseHandle(blocker);
    CHECK(ssa_win32_profile_store(&p,SSA_SAVE_LANGUAGE,1) && p.data.completed==2);
    CHECK(ssa_win32_profile_open(&q,argv[1],1) && q.data.completed==2 && q.data.language==1);
    CHECK(SetFileAttributesW(argv[1],FILE_ATTRIBUTE_READONLY));
    CHECK(!ssa_win32_profile_store(&p,SSA_SAVE_COMPLETE,3) && p.data.completed==10);
    CHECK(SetFileAttributesW(argv[1],FILE_ATTRIBUTE_NORMAL));
    CHECK(ssa_win32_profile_open(&q,argv[1],1) && q.data.completed==2);
    CHECK(ssa_win32_profile_store(&p,SSA_SAVE_CLEAR,0) && !p.data.completed);
    SsaSeriousProgress a={0},b={0};uint8_t other[32]={42};wchar_t sidecar[32768];
    CHECK(ssa_win32_serious_store(&p,&a,NULL,0,0,1));
    CHECK(ssa_win32_serious_open(&p,&a) && ssa_win32_serious_open(&p,&b));
    CHECK(ssa_win32_serious_store(&p,&a,ssa_advance_progress_key,12,11,0) && !ssa_serious_unlocked(&a,ssa_advance_progress_key,12));
    for(unsigned i=0;i<11;++i)CHECK(ssa_win32_serious_store(&p,&b,ssa_advance_progress_key,12,i,0));
    CHECK(ssa_win32_serious_open(&p,&a) && ssa_serious_unlocked(&a,ssa_advance_progress_key,12));
    CHECK(ssa_win32_serious_store(&p,&b,other,2,1,0) && !ssa_serious_unlocked(&b,other,2));
    CHECK(ssa_win32_serious_store(&p,&a,other,2,0,0) && ssa_serious_unlocked(&a,other,2));
    CHECK(swprintf(sidecar,32768,L"%ls.serious",p.path)>0);
    CHECK(SetFileAttributesW(sidecar,FILE_ATTRIBUTE_READONLY));
    CHECK(!ssa_win32_serious_store(&p,&a,NULL,0,0,1));CHECK(SetFileAttributesW(sidecar,FILE_ATTRIBUTE_NORMAL));
    CHECK(ssa_win32_serious_open(&p,&a) && ssa_serious_unlocked(&a,ssa_advance_progress_key,12));
    CHECK(ssa_win32_serious_store(&p,&b,NULL,0,0,1));
    CHECK(ssa_win32_serious_store(&p,&a,other,2,0,0) && !ssa_serious_unlocked(&a,other,2) && !ssa_serious_unlocked(&a,ssa_advance_progress_key,12));
    blocker=CreateFileW(sidecar,GENERIC_WRITE,0,NULL,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);CHECK(blocker!=INVALID_HANDLE_VALUE);
    CHECK(WriteFile(blocker,bad,sizeof bad,&n,NULL) && n==sizeof bad);CloseHandle(blocker);
    CHECK(!ssa_win32_serious_open(&p,&b) && !ssa_win32_serious_store(&p,&a,other,2,1,0));
    CHECK(ssa_win32_serious_store(&p,&a,NULL,0,0,1) && ssa_win32_serious_open(&p,&b) && !b.count);
    CHECK(!level_io(&p));
    printf("{\"result\":\"pass\",\"checks\":%u}\n",checks);return 0;
}
