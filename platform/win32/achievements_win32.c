#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "achievements_win32.h"
static int read_achievements(const wchar_t *path,SsaAchievements *out){
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_NOT_FOUND;
    uint8_t bytes[SSA_ACH_BYTES+1];DWORD n;int ok=ReadFile(f,bytes,sizeof bytes,&n,NULL);CloseHandle(f);
    return ok && ssa_achievements_decode(out,bytes,n);
}
int ssa_win32_achievements_open(SsaAchievementStore *s,const wchar_t *path,unsigned enabled){
    if(!s || !path || enabled>1)return 0;
    memset(s,0,sizeof *s);s->enabled=enabled;
    DWORD n=GetFullPathNameW(path,32768,s->path,NULL);
    if(!n || n>=32768){s->read_only=1;return 0;}
    if(enabled && !read_achievements(s->path,&s->data)){s->read_only=1;return 0;}
    s->committed=s->data;
    if(enabled)ssa_achievements_refresh(&s->data);
    return 1;
}
static int write_achievements(SsaAchievementStore *s,unsigned clear){
    if(!s)return 0;
    if(!s->enabled){if(clear){memset(&s->data,0,sizeof s->data);s->read_only=0;}s->committed=s->data;return 1;}
    if(!clear && s->read_only)return 0;
    if(!clear && !memcmp(&s->data,&s->committed,sizeof s->data))return 1;
    wchar_t lock_path[32768],temporary[32768];HANDLE f=INVALID_HANDLE_VALUE;unsigned created=0;int ok=0;
    int n=_snwprintf(lock_path,32768,L"%ls.lock",s->path);if(n<0 || n>=32768)return 0;
    HANDLE lock=CreateFileW(lock_path,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_HIDDEN|FILE_FLAG_DELETE_ON_CLOSE,NULL);
    if(lock==INVALID_HANDLE_VALUE)return 0;
    SsaAchievements next={0};
    if(!clear){
        if(!read_achievements(s->path,&next)){s->read_only=1;goto done;}
        ssa_achievements_merge(&next,&s->data,&s->committed);
    }
    uint8_t bytes[SSA_ACH_BYTES];if(!ssa_achievements_encode(&next,bytes,sizeof bytes))goto done;
    for(unsigned i=0;i<32;++i){n=_snwprintf(temporary,32768,L"%ls.tmp-%lu-%u",s->path,(unsigned long)GetCurrentProcessId(),i);
        if(n<0 || n>=32768)goto done;
        f=CreateFileW(temporary,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        if(f!=INVALID_HANDLE_VALUE){created=1;break;}if(GetLastError()!=ERROR_FILE_EXISTS)goto done;}
    if(f==INVALID_HANDLE_VALUE)goto done;
    DWORD written;if(!WriteFile(f,bytes,sizeof bytes,&written,NULL) || written!=sizeof bytes || !FlushFileBuffers(f))goto done;
    CloseHandle(f);f=INVALID_HANDLE_VALUE;
    if(!MoveFileExW(temporary,s->path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))goto done;
    created=0;s->data=s->committed=next;if(clear)s->read_only=0;ok=1;
done:
    if(f!=INVALID_HANDLE_VALUE)CloseHandle(f);if(created)DeleteFileW(temporary);CloseHandle(lock);return ok;
}
int ssa_win32_achievements_store(SsaAchievementStore *s){return write_achievements(s,0);}
int ssa_win32_achievements_clear(SsaAchievementStore *s){return write_achievements(s,1);}
