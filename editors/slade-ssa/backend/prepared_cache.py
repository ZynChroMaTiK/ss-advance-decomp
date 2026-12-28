"""Owned prepared generations with process-lifetime reader/writer leases.

Only .prepared-v2 participates. Legacy caches have no lease contract and are
never adopted or removed. Unknown process state conservatively keeps a lease.
"""
import os,re,stat,time
from pathlib import Path
from asset_cache import plain
from png_profile import require

OWNER=b'SSA managed prepared cache v2\n'
MAX_BYTES=2*1024*1024*1024
MAX_GENERATIONS=128
MAX_AGE=30*24*60*60
GRACE=60
MAX_SCAN=4096
MAX_LEASES=128
KEY=re.compile('[0-9a-f]{64}')
IDENTITY=re.compile('[a-z][a-z0-9_-]{0,47}')
LEASE=re.compile('lease-([1-9][0-9]{0,9})\\.json')
BIRTH=re.compile(r'(win-[0-9a-f]{16}|linux-[0-9a-f-]{36}-[0-9]{1,20})')


def process_token(pid):
    """Return birth identity, False for exited/missing, None if unverifiable."""
    if type(pid) is not int or not 1<=pid<=0xffffffff:return None
    if os.name=='nt':
        import ctypes
        from ctypes import wintypes as w
        api=ctypes.WinDLL('kernel32',use_last_error=True)
        api.OpenProcess.argtypes=[w.DWORD,w.BOOL,w.DWORD];api.OpenProcess.restype=w.HANDLE
        api.CloseHandle.argtypes=[w.HANDLE];api.CloseHandle.restype=w.BOOL
        api.WaitForSingleObject.argtypes=[w.HANDLE,w.DWORD];api.WaitForSingleObject.restype=w.DWORD
        api.GetProcessTimes.argtypes=[w.HANDLE,*([ctypes.POINTER(w.FILETIME)]*4)];api.GetProcessTimes.restype=w.BOOL
        handle=api.OpenProcess(0x100000|0x1000,False,pid) # SYNCHRONIZE | QUERY_LIMITED_INFORMATION
        if not handle:return False if ctypes.get_last_error()==87 else None
        try:
            status=api.WaitForSingleObject(handle,0)
            if status==0:return False
            if status!=258:return None
            values=[w.FILETIME() for _ in range(4)]
            if not api.GetProcessTimes(handle,*(ctypes.byref(v) for v in values)):return None
            birth=(values[0].dwHighDateTime<<32)|values[0].dwLowDateTime
            return f'win-{birth:016x}'
        finally:api.CloseHandle(handle)
    if Path('/proc/sys/kernel/random/boot_id').is_file():
        try:
            boot=Path('/proc/sys/kernel/random/boot_id').read_text().strip()
            fields=Path(f'/proc/{pid}/stat').read_text().rsplit(')',1)[1].split()
            if fields[0] in ('Z','X'):return False
            return 'linux-'+boot+'-'+fields[19]
        except FileNotFoundError:return False
        except (OSError,IndexError):return None
    return None


def bounded_json(path,tool,limit=1024):
    plain(path)
    with path.open('rb') as stream:data=stream.read(limit+1)
    require(len(data)<=limit,'oversized prepared cache metadata')
    return tool.parse_json(data.decode('utf-8'))


def owned_root(cache,tool):
    root=Path(cache)/'.prepared-v2'
    for parent in reversed([root,*root.parents]):plain(parent)
    root.mkdir(parents=True,exist_ok=True)
    for path in (root/'owner',root/'state.lock'):plain(path)
    return root


def check_owner(root,tool,create=False):
    marker=root/'owner';plain(marker)
    if marker.exists():
        with marker.open('rb') as stream:require(stream.read(len(OWNER)+1)==OWNER,'unknown prepared cache owner')
    else:
        require(create and all(p.name=='state.lock' for p in root.iterdir()),'refusing to adopt prepared cache contents')
        tool.write_atomic(marker,OWNER)


def generation_owner(identity,key):
    return {'format':'ssa.prepared-generation','version':2,'id':identity,'key':key}


def read_lease(path,tool):
    match=LEASE.fullmatch(path.name);value=bounded_json(path,tool)
    require(match and isinstance(value,dict) and set(value)=={'format','version','pid','birth'} and
            value['format']=='ssa.cache-lease' and type(value['version']) is int and value['version']==1 and
            type(value['pid']) is int and value['pid']==int(match[1]) and 1<=value['pid']<=0xffffffff and
            isinstance(value['birth'],str) and BIRTH.fullmatch(value['birth']),'invalid prepared lease')
    return value


def live(lease,tokens):
    # A cache copied from another OS has no verifiable process history here.
    family='win-' if os.name=='nt' else 'linux-'
    if not lease['birth'].startswith(family):return True
    pid=lease['pid']
    if pid not in tokens:tokens[pid]=process_token(pid)
    return tokens[pid] is None or tokens[pid]==lease['birth']


def register(cache,identity,key,owner_pid,tool,locked):
    """Pin before leaving the global lock, including the compiling child itself."""
    require(IDENTITY.fullmatch(identity) and KEY.fullmatch(key),'invalid managed cache identity')
    owners={pid:process_token(pid) for pid in {owner_pid,os.getpid()}}
    require(all(isinstance(birth,str) and BIRTH.fullmatch(birth) for birth in owners.values()),'cannot identify the prepared cache reader process')
    root=owned_root(cache,tool)
    with locked(root/'state.lock'):
        check_owner(root,tool,True)
        parent=root/identity;directory=parent/key
        for path in (parent,directory):plain(path);path.mkdir(exist_ok=True)
        marker=directory/'owner.json';expected=generation_owner(identity,key)
        if marker.exists():require(bounded_json(marker,tool)==expected,'unknown prepared generation owner')
        else:
            require(not any(directory.iterdir()),'refusing to adopt a prepared generation')
            tool.write_atomic(marker,tool.dump(expected))
        # A compiler may be atomically publishing content outside this lock.
        # Inspect leases only here; prune requires the complete strict inventory.
        values=[]
        with os.scandir(directory) as listing:
            for index,entry in enumerate(listing):
                require(index<MAX_LEASES+16,'oversized prepared generation directory')
                if entry.name.startswith('lease-'):
                    values.append(read_lease(directory/entry.name,tool))
        require(len(values)<=MAX_LEASES,'too many prepared cache leases')
        # Retire only verified dead readers, so repeated launches cannot exhaust
        # the bounded lease table. Unknown ownership remains untouched.
        leases={v['pid'] for v in values};tokens=dict(owners)
        for lease in values:
            if not live(lease,tokens):
                (directory/f"lease-{lease['pid']}.json").unlink();leases.remove(lease['pid'])
        for pid,birth in owners.items():
            path=directory/f'lease-{pid}.json';plain(path)
            value={'format':'ssa.cache-lease','version':1,'pid':pid,'birth':birth}
            if not path.exists():
                require(len(leases)<MAX_LEASES,'too many prepared cache readers');leases.add(pid)
                tool.write_atomic(path,tool.dump(value))
            else:require(read_lease(path,tool)==value,'conflicting unverifiable prepared cache reader')
        os.utime(marker,None)
    return directory


def inventory(root,directory,tool):
    """None means unrecognized/unsafe: preserve it, including all foreign files."""
    try:
        plain(directory);plain(directory.parent)
        require(directory.resolve().parent.parent==root.resolve(),'prepared generation escaped owned root')
        require(bounded_json(directory/'owner.json',tool)==generation_owner(directory.parent.name,directory.name),'invalid generation marker')
        files={};leases=[];total=0
        with os.scandir(directory) as listing:
            for entry in listing:
                require(len(files)<MAX_LEASES+4,'oversized prepared generation directory')
                info=entry.stat(follow_symlinks=False)
                require(stat.S_ISREG(info.st_mode) and not getattr(info,'st_file_attributes',0)&0x400,'non-regular prepared entry')
                name=entry.name;match=LEASE.fullmatch(name)
                require(name in ('owner.json','content.bin','cache.json','prepare.lock') or match,'foreign generation file')
                require(info.st_size<=(65*1024*1024 if name=='content.bin' else 1024),'oversized prepared generation entry')
                files[name]=(info.st_size,info.st_mtime_ns,info.st_ino);total+=info.st_size
                if match:
                    leases.append(read_lease(directory/name,tool))
        return {'path':directory,'files':files,'leases':leases,'size':total,'used':files['owner.json'][1]/1e9}
    except (OSError,ValueError,KeyError,TypeError):return None


def prune(cache,tool,locked,*,keep=None,now=None):
    """Bounded, nonrecursive removal of owned unleased generations only."""
    result={'generations':0,'bytes':0,'pinned':0,'preserved':0}
    root=Path(cache)/'.prepared-v2'
    if not root.exists():return result
    root=owned_root(cache,tool);now=time.time() if now is None else now
    with locked(root/'state.lock'):
        check_owner(root,tool);records=[];visited=0
        # Inspect everything before removing anything; excessive trees are kept.
        with os.scandir(root) as parents:
            for parent in parents:
                visited+=1
                if visited>MAX_SCAN:return dict(result,preserved=visited)
                if not IDENTITY.fullmatch(parent.name):continue
                info=parent.stat(follow_symlinks=False)
                if not stat.S_ISDIR(info.st_mode) or getattr(info,'st_file_attributes',0)&0x400:continue
                with os.scandir(parent.path) as generations:
                    for entry in generations:
                        visited+=1
                        if visited>MAX_SCAN:return dict(result,preserved=visited)
                        if not KEY.fullmatch(entry.name):continue
                        record=inventory(root,Path(entry.path),tool)
                        if record:records.append(record)
                        else:result['preserved']+=1
        total=sum(r['size'] for r in records);count=len(records);tokens={}
        for record in sorted(records,key=lambda r:(r['used'],str(r['path']))):
            path=record['path'];age=now-record['used']
            if path==keep or age<GRACE:continue
            if age<=MAX_AGE and count<=MAX_GENERATIONS and total<=MAX_BYTES:continue
            pinned=any(live(lease,tokens) for lease in record['leases'])
            if pinned:result['pinned']+=1;continue
            if inventory(root,path,tool)!=record:result['preserved']+=1;continue
            try:
                # Keep the owner marker until last, so interrupted deletion is
                # recoverable. Never recurse or remove an unenumerated entry.
                for name in sorted(record['files'],key=lambda n:n=='owner.json'):
                    target=path/name;plain(target)
                    require(target.resolve().parent==path.resolve() and path.resolve().parent.parent==root.resolve(),
                            'prepared cleanup path changed')
                    target.unlink()
                path.rmdir();total-=record['size'];count-=1
                result['generations']+=1;result['bytes']+=record['size']
            except (OSError,ValueError):result['preserved']+=1
    return result
