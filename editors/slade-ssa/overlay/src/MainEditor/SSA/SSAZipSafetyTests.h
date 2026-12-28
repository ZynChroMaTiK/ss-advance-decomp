#pragma once
#include "SSAZipSafety.h"

namespace slade::ssa
{
inline bool zipSafetyTest(const wxString& directory)
{
    using namespace zip_safety;
    unsigned checks=0;std::string failures;
    auto check=[&](bool value){++checks;if(!value){failures+=std::to_string(checks)+":"+global::error+"; ";log::error("ZIP safety check {} failed",checks);}return value;};
    auto path=directory+"/atomic.gro",other=directory+"/save-as.gro";
    ZipArchive archive;
    auto entry=archive.addNewEntry("mod.json");
    const char old_data[]="old",new_data[]="new";
    bool ok=check(entry && entry->importMem(old_data,3) && archive.save(path.utf8_string()));
    MemChunk original;ok=check(original.importFile(path.utf8_string())) && ok;
    auto unchanged=[&](const wxString& file){MemChunk bytes;return bytes.importFile(file.utf8_string()) && bytes.size()==original.size() && !memcmp(bytes.data(),original.data(),bytes.size());};
    for(unsigned point:{1u,2u,3u,4u,6u}){
        entry->importMem(new_data,3);fault=point;
        bool saved=archive.save();fault=0;
        ok=check(!saved && archive.isModified() && entry->state()!=ArchiveEntry::State::Unmodified && unchanged(path)) && ok;
        if(point!=3){
            wxCopyFile(path,other,true);fault=point;saved=archive.save(other.utf8_string());fault=0;
            ok=check(!saved && unchanged(other) && archive.filename()==path.utf8_string()) && ok;
        }
    }
    ok=check(archive.save() && !archive.isModified() && validate(path)) && ok;
    // Failed compressed-entry copy must leave even an unchanged source intact.
    MemChunk committed;committed.importFile(path.utf8_string());fault=5;
    bool saved=archive.save(other.utf8_string());fault=0;
    ok=check(!saved && unchanged(other)) && ok;
    ZipArchive reopened;ok=check(reopened.open(path.utf8_string())) && ok;
    auto* loaded=reopened.entryAtPath("mod.json");
    // A concurrent source change must not affect the editor's lazy snapshot.
    {wxFile changed(path,wxFile::write);changed.Write("broken",6);}
    ok=check(loaded && loaded->size()==3 && loaded->rawData() && !memcmp(loaded->rawData(),new_data,3)) && ok;
    MemChunk memory;ok=check(reopened.write(memory) && memory.size()>22) && ok;
    ZipArchive nested;ok=check(nested.open(memory) && nested.entryAtPath("mod.json")) && ok;
    // Small structurally hostile fixtures; no deliberate memory exhaustion.
    auto fixture=[](unsigned count,unsigned version,unsigned flags,uint32_t expanded){
        std::vector<uint8_t> bytes,central;
        auto put=[](auto& out,uint32_t v,unsigned n){while(n--){out.push_back(uint8_t(v));v>>=8;}};
        for(unsigned i=0;i<count;++i){
            auto name=std::to_string(i)+".json";auto offset=bytes.size();
            put(bytes,0x04034b50,4);put(bytes,version,2);put(bytes,flags,2);put(bytes,0,2);put(bytes,0,4);
            put(bytes,crc32(0,reinterpret_cast<const Bytef*>("x"),1),4);put(bytes,1,4);put(bytes,expanded,4);put(bytes,name.size(),2);put(bytes,0,2);
            bytes.insert(bytes.end(),name.begin(),name.end());bytes.push_back('x');
            put(central,0x02014b50,4);put(central,20,2);put(central,version,2);put(central,flags,2);put(central,0,2);put(central,0,4);
            put(central,crc32(0,reinterpret_cast<const Bytef*>("x"),1),4);put(central,1,4);put(central,expanded,4);put(central,name.size(),2);
            put(central,0,2);put(central,0,2);put(central,0,2);put(central,0,2);put(central,0,4);put(central,uint32_t(offset),4);
            central.insert(central.end(),name.begin(),name.end());
        }
        auto start=bytes.size();bytes.insert(bytes.end(),central.begin(),central.end());
        put(bytes,0x06054b50,4);put(bytes,0,4);put(bytes,count,2);put(bytes,count,2);put(bytes,central.size(),4);put(bytes,start,4);put(bytes,0,2);return bytes;
    };
    for(unsigned test=0;test<8;++test){
        auto bytes=fixture(test==1?4097:1,test==2?99:20,test==3?32:test==4?64:0,test==5?uint32_t(file_limit+1):1);
        if(test==6)bytes[30+6]^=1; // CRC failure: the payload of 0.json.
        if(test==7)bytes.resize(bytes.size()-3);
        auto name=directory+wxString::Format("/bounded-%u.gro",test);
        {wxFile out(name,wxFile::write);out.Write(bytes.data(),bytes.size());}
        ZipArchive probe;
        ok=check(probe.open(name.utf8_string())==(test==0)) && ok;
    }
    wxFile report(directory+"/zip-safety.txt",wxFile::write);
    report.Write(wxString::Format("%s: %u ZIP safety checks (write, close, backup, publish, copy, Save As, lazy snapshot, nested archive and malformed inputs)\n",ok?"PASS":"FAIL",checks));
    if(!ok)report.Write("Failed checks: "+wxString::FromUTF8(failures)+"\n");
    return ok;
}
}
