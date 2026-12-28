#pragma once
// Native structural ZIP admission. Draft mods need not compile to be editable.
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/wfstream.h>
#include <wx/zipstrm.h>
#include <algorithm>
#include <array>
#include <set>
#include <vector>
#include <zlib.h>
#ifdef _WIN32
#include <windows.h>
#endif

namespace slade::ssa::zip_safety
{
inline constexpr uint64_t file_limit=32ull<<20, total_limit=256ull<<20, container_limit=288ull<<20;
inline constexpr unsigned entry_limit=4096;
// Only set by the in-process isolated native regression suite.
inline unsigned fault=0;
inline bool fail(unsigned point) { return fault==point; }
inline unsigned u16(const uint8_t* p) { return p[0]|unsigned(p[1])<<8; }
inline uint32_t u32(const uint8_t* p) { return u16(p)|uint32_t(u16(p+2))<<16; }
inline bool path_ok(const wxString& name)
{
    if(name.empty() || name.length()>240 || name.StartsWith("/") || name.Contains("\\") || name.Contains(":"))return false;
    auto parts=wxSplit(name,'/');
    if(parts.back().empty())parts.pop_back();
    for(const auto& p:parts){
        if(p.empty() || p=="." || p==".." || p.EndsWith(".") || p.EndsWith(" "))return false;
        for(auto c:p)if(c<32 || wxString("<>\"|?*").Find(c)!=wxNOT_FOUND)return false;
        auto stem=p.BeforeFirst('.').Lower();
        if(stem=="con" || stem=="prn" || stem=="aux" || stem=="nul" ||
           (stem.length()==4 && (stem.StartsWith("com") || stem.StartsWith("lpt")) && stem[3]>='0' && stem[3]<='9'))return false;
    }
    return !parts.empty();
}
inline bool preflight(wxInputStream& in)
{
    const auto length=in.GetLength();
    if(length<22 || uint64_t(length)>container_limit)return false;
    auto read=[&](uint64_t at,void* out,size_t n){return in.SeekI(at)!=wxInvalidOffset && in.Read(out,n).LastRead()==n;};
    std::vector<uint8_t> tail(size_t(std::min<wxFileOffset>(length,65557)));
    if(!read(length-tail.size(),tail.data(),tail.size()))return false;
    size_t end=tail.size()-22;
    for(;;){if(u32(tail.data()+end)==0x06054b50 && end+22+u16(tail.data()+end+20)==tail.size())break;if(!end)return false;--end;}
    auto e=tail.data()+end;auto count=u16(e+10);uint64_t bytes=u32(e+12),start=u32(e+16);
    if(u16(e+4) || u16(e+6) || u16(e+8)!=count || count>entry_limit ||
       bytes>entry_limit*1024ull+65536 || start+bytes!=uint64_t(length)-tail.size()+end)return false;
    uint64_t at=start,total=0;std::set<wxString> names,files,directories;
    for(unsigned i=0;i<count;++i){
        std::array<uint8_t,46> h{};std::array<uint8_t,30> l{};
        if(at+46>start+bytes || !read(at,h.data(),h.size()) || u32(h.data())!=0x02014b50)return false;
        auto version=u16(h.data()+6),flags=u16(h.data()+8),method=u16(h.data()+10);
        auto n=u16(h.data()+28),extra=u16(h.data()+30),note=u16(h.data()+32);
        uint64_t packed=u32(h.data()+20),size=u32(h.data()+24),local=u32(h.data()+42);
        if(version>20 || (flags&~0x080e) || (method!=0 && method!=8) || (!method && (flags&6)) ||
           u16(h.data()+34) || !n || n>960 || size>file_limit || (total+=size)>total_limit ||
           at+46+n+extra+note>start+bytes || local+30>start)return false;
        std::vector<uint8_t> name(n),lname(n);
        if(!read(at+46,name.data(),n) || std::find(name.begin(),name.end(),0)!=name.end())return false;
        auto text=(flags&0x800)?wxString::FromUTF8(reinterpret_cast<const char*>(name.data()),n):wxString(reinterpret_cast<const char*>(name.data()),wxConvISO8859_1,n);
        if(!path_ok(text) || !names.insert(text.Lower()).second)return false;
        unsigned mode=(u32(h.data()+38)>>16)&0170000;
        bool directory=text.EndsWith("/");auto key=text.Lower();if(directory)key.RemoveLast();
        if((mode && mode!=(directory?0040000u:0100000u)) || (directory && size))return false;
        if(directory){if(files.count(key))return false;directories.insert(key);}
        else {if(directories.count(key))return false;files.insert(key);}
        auto parent=key;
        while(parent.Contains("/")){parent=parent.BeforeLast('/');if(files.count(parent))return false;directories.insert(parent);}
        if(!read(local,l.data(),l.size()) || u32(l.data())!=0x04034b50 || u16(l.data()+4)!=version ||
           u16(l.data()+6)!=flags || u16(l.data()+8)!=method || u16(l.data()+26)!=n ||
           local+30+n+u16(l.data()+28)+packed>start || !read(local+30,lname.data(),n) || lname!=name)return false;
        if(!(flags&8) && !std::equal(l.begin()+14,l.begin()+26,h.begin()+16))return false;
        if(!method && packed!=size)return false;
        at+=46+n+extra+note;
    }
    return at==start+bytes && in.SeekI(0)!=wxInvalidOffset;
}
inline bool read_entry(wxZipInputStream& zip,const wxZipEntry& entry,std::vector<uint8_t>& data)
{
    auto size=entry.GetSize();
    if(size<0 || uint64_t(size)>file_limit || !path_ok(entry.GetName(wxPATH_UNIX)))return false;
    data.resize(size_t(size));
    if(size && (zip.Read(data.data(),size_t(size)).LastRead()!=size_t(size) || zip.GetLastError()==wxSTREAM_READ_ERROR))return false;
    uint8_t extra=0;zip.Read(&extra,1);
    return zip.LastRead()==0 && zip.GetLastError()!=wxSTREAM_READ_ERROR &&
        crc32(0,data.data(),uInt(data.size()))==entry.GetCrc() && zip.CloseEntry();
}
inline bool validate(const wxString& path)
{
    wxFFileInputStream in(path);if(!in.IsOk() || !preflight(in))return false;
    wxZipInputStream zip(in);std::vector<uint8_t> data;uint64_t total=0;unsigned count=0;
    while(auto entry=std::unique_ptr<wxZipEntry>(zip.GetNextEntry())){
        if(++count>entry_limit || !read_entry(zip,*entry,data) || (total+=data.size())>total_limit)return false;
    }
    return zip.GetLastError()!=wxSTREAM_READ_ERROR;
}
struct Temp {
    wxString path;
    explicit Temp(const wxString& prefix):path(wxFileName::CreateTempFileName(prefix)){}
    ~Temp(){if(!path.empty() && wxFileExists(path))wxRemoveFile(path);}
    Temp(const Temp&)=delete;
};
inline bool publish(const wxString& source,const wxString& dest)
{
    if(fail(4))return false;
#ifdef _WIN32
    return MoveFileExW(source.wc_str(),dest.wc_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
    return ::rename(source.utf8_str(),dest.utf8_str())==0;
#endif
}
inline bool flush_file(const wxString& path)
{
    if(fail(6))return false;
#ifdef _WIN32
    HANDLE file=CreateFileW(path.wc_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    bool ok=FlushFileBuffers(file)!=0;CloseHandle(file);return ok;
#else
    wxFile file(path,wxFile::read_write);return file.IsOpened() && file.Flush();
#endif
}
}
