/* Highest completed difficulty is presentation/profile state, never wire or
 * simulation state. Reload under the lock and apply only this completion. */
static int level_progress_path(const SsaWin32Profile *p,wchar_t path[32768],const wchar_t *suffix){
    int n=_snwprintf(path,32768,L"%ls.difficulty%ls",p->path,suffix);return n>=0 && n<32768;
}
static int level_progress_read(const wchar_t *path,SsaLevelProgress *p){
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE){if(GetLastError()!=ERROR_FILE_NOT_FOUND)return 0;memset(p,0,sizeof *p);return 1;}
    uint8_t bytes[SSA_LEVEL_PROGRESS_BYTES+1];DWORD n;int ok=ReadFile(f,bytes,sizeof bytes,&n,NULL);CloseHandle(f);
    return ok && ssa_level_progress_decode(p,bytes,n);
}
int ssa_win32_level_progress_open(const SsaWin32Profile *profile,SsaLevelProgress *p){
    if(!profile || !p)return 0;
    wchar_t path[32768];memset(p,0,sizeof *p);
    return !profile->enabled || (level_progress_path(profile,path,L"") && level_progress_read(path,p));
}
int ssa_win32_level_progress_store(const SsaWin32Profile *profile,SsaLevelProgress *p,const uint8_t key[32],unsigned levels,unsigned level,unsigned revision,unsigned difficulty,unsigned clear){
    if(!profile || !p || clear>1)return 0;
    SsaLevelProgress next=*p;
    if(clear)memset(&next,0,sizeof next);else if(ssa_level_progress_complete(&next,key,levels,level,revision,difficulty)<0)return 0;
    if(!profile->enabled){*p=next;return 1;}
    wchar_t path[32768],lock_path[32768],temp[32768];HANDLE lock=INVALID_HANDLE_VALUE,f=INVALID_HANDLE_VALUE;int ok=0,created=0;
    if(!level_progress_path(profile,path,L"") || !level_progress_path(profile,lock_path,L".lock")){*p=next;return 0;}
    for(unsigned i=0;i<25;++i){lock=CreateFileW(lock_path,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_HIDDEN|FILE_FLAG_DELETE_ON_CLOSE,NULL);
        if(lock!=INVALID_HANDLE_VALUE)break;DWORD error=GetLastError();if(error!=ERROR_SHARING_VIOLATION && error!=ERROR_ACCESS_DENIED)break;Sleep(10);}
    if(lock==INVALID_HANDLE_VALUE){*p=next;return 0;}
    if(!clear){
        /* Failed reads preserve the pending result in memory and never replace
         * unreadable bytes. An explicit clear can repair a damaged sidecar. */
        if(!level_progress_read(path,&next))goto done;
        if(ssa_level_progress_complete(&next,key,levels,level,revision,difficulty)<0)goto done;
    }
    uint8_t bytes[SSA_LEVEL_PROGRESS_BYTES];size_t size=ssa_level_progress_encode(&next,bytes,sizeof bytes);if(!size)goto done;
    for(unsigned i=0;i<32;++i){int n=_snwprintf(temp,32768,L"%ls.tmp-%lu-%u",path,(unsigned long)GetCurrentProcessId(),i);
        if(n<0 || n>=32768)goto done;
        f=CreateFileW(temp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        if(f!=INVALID_HANDLE_VALUE){created=1;break;}if(GetLastError()!=ERROR_FILE_EXISTS)goto done;}
    if(f==INVALID_HANDLE_VALUE)goto done;
    DWORD written;if(!WriteFile(f,bytes,(DWORD)size,&written,NULL) || written!=size || !FlushFileBuffers(f))goto done;
    CloseHandle(f);f=INVALID_HANDLE_VALUE;
    if(!MoveFileExW(temp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))goto done;
    created=0;ok=1;
done:
    if(f!=INVALID_HANDLE_VALUE)CloseHandle(f);if(created)DeleteFileW(temp);CloseHandle(lock);*p=next;return ok;
}
