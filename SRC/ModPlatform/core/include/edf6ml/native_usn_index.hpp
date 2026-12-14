#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include "edf6ml/native_atomic_file.hpp"
#include "edf6ml/native_file_hash.hpp"
#ifdef _WIN32
#include <winioctl.h>
#endif

namespace edf6ml::core::usn {
namespace fs=std::filesystem;
inline constexpr std::uint64_t min_bytes=64*1024;
inline constexpr std::string_view header="EDF6ML_SOURCE_HASH_INDEX_V1\n";
inline constexpr auto index_name="SOURCE_HASH_INDEX_V1.tsv";
inline constexpr auto report_name="SOURCE_HASH_LAST_CHECK.txt";
inline constexpr auto force_name="FORCE_FULL_HASH";
inline std::string hex(const filehash::Digest&digest){
    static constexpr char digits[]="0123456789abcdef";
    std::string s(64,'0');
    for(std::size_t i=0;i<digest.size();++i){
        s[2*i]=digits[digest[i]>>4];s[2*i+1]=digits[digest[i]&15];
    }
    return s;
}
inline std::string hash(std::string_view s){
    return hex(mppp::sha256tiny::bytes(s.data(),s.size()));
}

#ifdef _WIN32
// Deny writers and replacement for the duration of a lookup or a new hash.
// A sharing conflict means no reusable observation, even if the timestamps match.
struct File {
    HANDLE handle;
    explicit File(const fs::path&p):handle(CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,
        nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr)){}
    File(const File&)=delete;
    ~File(){if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);}

    std::string stamp(std::uint64_t size)const{
        if(handle==INVALID_HANDLE_VALUE)return {};
        BY_HANDLE_FILE_INFORMATION info{};
        FILE_BASIC_INFO basic{};
        WCHAR type[16]{};
        if(!GetFileInformationByHandle(handle,&info)||
           !GetFileInformationByHandleEx(handle,FileBasicInfo,&basic,sizeof basic)||
           (info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_OFFLINE))||
           ((std::uint64_t(info.nFileSizeHigh)<<32)|info.nFileSizeLow)!=size||
           !GetVolumeInformationByHandleW(handle,nullptr,0,nullptr,nullptr,nullptr,type,16)||
           std::wstring_view(type)!=L"NTFS")return {};

        // Query through the same file handle. No privileged volume access or journal
        // creation. A V2 record gives the file's last USN even after log rotation.
        alignas(8) std::array<unsigned char,1024> buffer{};
        DWORD n=0;
        if(!DeviceIoControl(handle,FSCTL_READ_FILE_USN_DATA,nullptr,0,buffer.data(),DWORD(buffer.size()),&n,nullptr)
           ||n<offsetof(USN_RECORD,FileName))return {};
        USN_RECORD record{};
        std::memcpy(&record,buffer.data(),offsetof(USN_RECORD,FileName));
        const auto id=(std::uint64_t(info.nFileIndexHigh)<<32)|info.nFileIndexLow;
        if(record.MajorVersion!=2||record.RecordLength>n||record.RecordLength<offsetof(USN_RECORD,FileName)||
           !id||record.FileReferenceNumber!=id||record.Usn<=0)return {};
        USN_JOURNAL_DATA journal{};
        if(!DeviceIoControl(handle,FSCTL_QUERY_USN_JOURNAL,nullptr,0,buffer.data(),DWORD(buffer.size()),&n,nullptr)
           ||n<sizeof journal)return {};
        std::memcpy(&journal,buffer.data(),sizeof journal);
        if(!journal.UsnJournalID||record.Usn<journal.LowestValidUsn||record.Usn>=journal.NextUsn)return {};
        return std::to_string(info.dwVolumeSerialNumber)+"/"+std::to_string(journal.UsnJournalID)+"/"+
               std::to_string(id)+"/"+std::to_string(record.Usn)+"/"+std::to_string(size)+"/"+
               std::to_string(basic.CreationTime.QuadPart)+"/"+std::to_string(basic.LastWriteTime.QuadPart)+"/"+
               std::to_string(basic.ChangeTime.QuadPart);
    }
    std::string digest()const{
        return hex(filehash::stream([&](auto&buffer){
            DWORD n=0;
            if(!ReadFile(handle,buffer.data(),DWORD(buffer.size()),&n,nullptr))
                throw std::runtime_error("cannot read indexed mod file");
            return static_cast<std::size_t>(n);
        }));
    }
};
#endif

struct Stats {
    std::uint64_t hits{},reused_bytes{},hashed{},hashed_bytes{},fallback{};
};

// One instance per prepare. Only entries observed during the final successful
// check are retained. The source snapshot, generation and session IDs stay portable.
class Index {
    using Entries=std::map<std::string,std::string>;
    static constexpr std::size_t max_bytes=16*1024*1024;
    fs::path state;
    Entries known,seen;
    std::mutex lock;
    bool force=false;
    std::string previous;
    Stats totals;
    static std::string read(const fs::path&path){
        if(!fs::is_regular_file(path)||fs::is_symlink(path))return {};
        auto size=fs::file_size(path);
        if(!size||size>max_bytes)return {};
        std::string data(static_cast<std::size_t>(size),'\0');
        std::ifstream in(path,std::ios::binary);
        if(!in.read(data.data(),static_cast<std::streamsize>(size))||in.peek()!=EOF)return {};
        return data;
    }
    void load(){
        auto data=read(state/index_name);
        if(data.size()<header.size()+65||!data.starts_with(header)||data.back()!='\n')return;
        const auto body=std::string_view(data).substr(0,data.size()-65);
        if(hash(body)!=data.substr(body.size(),64))return;
        auto rows=body.substr(header.size());
        Entries parsed;
        constexpr auto hex_digits="0123456789abcdef";
        while(!rows.empty()){
            if(rows.size()<130||rows[64]!='\t'||rows[129]!='\n')return;
            auto key=rows.substr(0,64),value=rows.substr(65,64);
            if(key.find_first_not_of(hex_digits)!=key.npos||value.find_first_not_of(hex_digits)!=value.npos||
               !parsed.emplace(key,value).second)return;
            rows.remove_prefix(130);
        }
        known.swap(parsed);
        previous=std::move(data);
    }
public:
    explicit Index(const fs::path&mods):state(mods/".edf6ml"/"state"){
        try{
            force=fs::exists(state/force_name);
            if(!force)load();
        }catch(...){known.clear();force=true;}
    }
    void begin_final_scan(){seen.clear();} // called only after workers join
    Stats stats()const{return totals;}
    std::string digest(const fs::path&p,std::uint64_t size){
#ifdef _WIN32
        File f(p);
        const auto before=f.stamp(size);
        if(!before.empty()){
            const auto path=p.lexically_normal().generic_u8string();
            const auto key=hash(before+"\n"+std::string(reinterpret_cast<const char*>(path.data()),path.size()));
            if(!force){
                std::lock_guard guard(lock);
                auto it=known.find(key);
                if(it!=known.end()){
                    seen.emplace(*it);
                    ++totals.hits;totals.reused_bytes+=size;
                    return it->second;
                }
            }
            const auto sha=f.digest();
            if(f.stamp(size)!=before)throw std::runtime_error("mod file changed while hashing: "+p.string());
            std::lock_guard guard(lock);
            ++totals.hashed;totals.hashed_bytes+=size;
            known[key]=sha;seen[key]=sha;
            return sha;
        }
#endif
        auto sha=hex(filehash::sha256(p));
        std::lock_guard guard(lock);
        ++totals.hashed;totals.hashed_bytes+=size;++totals.fallback;
        return sha;
    }
    void finish()noexcept{
        try{
            std::string data(header);
            for(const auto&[key,sha]:seen){
                if(data.size()+130+65>max_bytes)break;
                data+=key+"\t"+sha+"\n";
            }
            data+=hash(data)+"\n";
            if(previous!=data)atomicfile::write(state/index_name,data);
            const auto report=std::string("threshold_bytes=")+std::to_string(min_bytes)+
                "\nforce_full_hash="+(force?"1":"0")+
                "\nindex_hits="+std::to_string(totals.hits)+
                "\nbytes_reused="+std::to_string(totals.reused_bytes)+
                "\nfull_hashes="+std::to_string(totals.hashed)+
                "\nbytes_hashed="+std::to_string(totals.hashed_bytes)+
                "\nfallback_hashes="+std::to_string(totals.fallback)+"\n";
            if(read(state/report_name)!=report)atomicfile::write(state/report_name,report);
        }catch(...){ /* The index is disposable. A write failure never invalidates a published generation. */ }
    }
};
}
