/* Editable source preparation uses the bundled compiler as a child process.
 * Arguments never pass through cmd.exe; cached bytes still enter native checks. */
static int source_mod_path(const wchar_t *path){
    DWORD attributes=GetFileAttributesW(path);const wchar_t *extension=wcsrchr(path,L'.');
    return (attributes!=INVALID_FILE_ATTRIBUTES && (attributes&FILE_ATTRIBUTE_DIRECTORY)) ||
        (extension && (!_wcsicmp(extension,L".gro") || !_wcsicmp(extension,L".ssm") || !_wcsicmp(extension,L".ssaproj") || !_wcsicmp(extension,L".json")));
}
static int source_argument(wchar_t *line,size_t *used,const wchar_t *value){
    size_t n=*used,slashes=0,i;
    if(n+3>=32768)return 0;
    if(n)line[n++]=L' ';line[n++]=L'"';
    for(;;++value){
        if(*value==L'\\'){++slashes;continue;}
        if(!*value || *value==L'"')slashes*=2;
        if(n+slashes+3>=32768)return 0;
        for(i=0;i<slashes;++i)line[n++]=L'\\';slashes=0;
        if(!*value)break;
        if(*value==L'"')line[n++]=L'\\';line[n++]=*value;
    }
    line[n++]=L'"';line[n]=0;*used=n;return 1;
}
static int prepare_source_content(const wchar_t *source,const wchar_t *rom,const wchar_t *cache,const wchar_t *campaign,const wchar_t *arena,
                              wchar_t out[32768],unsigned *kind,unsigned *level){
    wchar_t executable[32768],script[32768],python[32768],temp[MAX_PATH],receipt[MAX_PATH],log_path[MAX_PATH]={0};
    wchar_t *line=NULL,*slash,lease_pid[32];const wchar_t *args[20];unsigned count=0,i;size_t used=0;
    STARTUPINFOW startup={0};PROCESS_INFORMATION process={0};DWORD code=1,wait,read;HANDLE file=INVALID_HANDLE_VALUE,log=INVALID_HANDLE_VALUE;
    SECURITY_ATTRIBUTES security={sizeof(security),NULL,TRUE};
    uint8_t *bytes=NULL;LARGE_INTEGER size;int ok=0;
    DWORD length=GetModuleFileNameW(NULL,executable,32768);
    if(!length || length>=32768 || !(slash=wcsrchr(executable,L'\\')))return 0;
    *slash=0;
    if(_snwprintf(script,32768,L"%ls\\mod-tools\\source_mod.py",executable)<0 || GetFileAttributesW(script)==INVALID_FILE_ATTRIBUTES){
        fprintf(stderr,"Missing mod source compiler. Rebuild/package the game.\n");return 0;}
    length=GetEnvironmentVariableW(L"SSA_PYTHON",python,32768);
    if(length>=32768)return 0;
    if(!length)wcscpy_s(python,32768,L"python");
    length=GetTempPathW(MAX_PATH,temp);
    if(!length || length>=MAX_PATH || !GetTempFileNameW(temp,L"ssm",0,receipt))return 0;
    if(!GetTempFileNameW(temp,L"ssl",0,log_path))goto done;
    log=CreateFileW(log_path,GENERIC_WRITE,FILE_SHARE_READ,&security,CREATE_ALWAYS,FILE_ATTRIBUTE_TEMPORARY,NULL);
    if(log==INVALID_HANDLE_VALUE)goto done;
    line=calloc(32768,sizeof(*line));if(!line)goto done;
    args[count++]=python;args[count++]=L"-E";args[count++]=L"-s";args[count++]=L"-X";args[count++]=L"utf8";args[count++]=script;args[count++]=source;
    args[count++]=L"--rom";args[count++]=rom;args[count++]=L"--receipt";args[count++]=receipt;
    _snwprintf(lease_pid,32,L"%lu",GetCurrentProcessId());args[count++]=L"--lease-pid";args[count++]=lease_pid;
    if(cache){args[count++]=L"--cache-dir";args[count++]=cache;}
    if(campaign){args[count++]=L"--campaign-id";args[count++]=campaign;}
    if(arena){args[count++]=L"--arena-id";args[count++]=arena;}
    for(i=0;i<count;++i)if(!source_argument(line,&used,args[i]))goto done;
    startup.cb=sizeof(startup);startup.dwFlags=STARTF_USESHOWWINDOW|STARTF_USESTDHANDLES;startup.wShowWindow=SW_HIDE;
    startup.hStdOutput=log;startup.hStdError=log;startup.hStdInput=GetStdHandle(STD_INPUT_HANDLE);
    if(!CreateProcessW(NULL,line,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,NULL,&startup,&process)){
        fprintf(stderr,"Cannot start Python 3 for source mods; install Python or set SSA_PYTHON.\n");goto done;}
    wait=WaitForSingleObject(process.hProcess,120000);
    if(wait!=WAIT_OBJECT_0){TerminateProcess(process.hProcess,1);WaitForSingleObject(process.hProcess,5000);}
    else GetExitCodeProcess(process.hProcess,&code);
    CloseHandle(process.hThread);CloseHandle(process.hProcess);
    CloseHandle(log);log=INVALID_HANDLE_VALUE;
    {FILE *diagnostics=_wfopen(log_path,L"rb");char block[4096];size_t n,total=0;
        if(diagnostics){while(total<1024u*1024u && (n=fread(block,1,sizeof(block),diagnostics))!=0){fwrite(block,1,n,stderr);total+=n;}fclose(diagnostics);}}
    if(code){fprintf(stderr,"Mod source preparation failed; no cached fallback was launched.\n");goto done;}
    file=CreateFileW(receipt,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE || !GetFileSizeEx(file,&size) || size.QuadPart<18 || size.QuadPart>65552 || (size.QuadPart&1))goto done;
    bytes=malloc((size_t)size.QuadPart);if(!bytes || !ReadFile(file,bytes,(DWORD)size.QuadPart,&read,NULL) || read!=size.QuadPart)goto done;
    if(memcmp(bytes,"SSASRC01",8))goto done;
    memcpy(kind,bytes+8,4);memcpy(level,bytes+12,4);
    if(arena?(*kind!=4 || *level!=0):((*kind!=1 && *kind!=2 && *kind!=3) || (*level!=0 && *level!=6)))goto done;
    length=(read-16)/2;memcpy(out,bytes+16,length*2);
    if(out[length-1] || wcslen(out)!=length-1)goto done;
    ok=1;
done:if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);if(log!=INVALID_HANDLE_VALUE)CloseHandle(log);
    DeleteFileW(receipt);if(log_path[0])DeleteFileW(log_path);free(bytes);free(line);return ok;
}
static int prepare_source_mod(const wchar_t *source,const wchar_t *rom,const wchar_t *cache,const wchar_t *campaign,
                              wchar_t out[32768],unsigned *kind,unsigned *level){
    return prepare_source_content(source,rom,cache,campaign,NULL,out,kind,level);
}
