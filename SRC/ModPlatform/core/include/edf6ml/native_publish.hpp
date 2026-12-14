#pragma once
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <cstdint>
#include "edf6ml/native_atomic_file.hpp"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace edf6ml::core::publish {
namespace fs=std::filesystem;
inline void durable_flush(const fs::path&p){
#ifdef _WIN32
    HANDLE h=CreateFileW(p.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);if(h==INVALID_HANDLE_VALUE)throw std::runtime_error("cannot open for durable flush: "+p.string());const BOOL ok=FlushFileBuffers(h);const DWORD err=ok?ERROR_SUCCESS:GetLastError();CloseHandle(h);if(!ok)throw std::runtime_error("FlushFileBuffers failed: "+std::to_string(err)+": "+p.string());
#else
    (void)p;
#endif
}
inline void write_file(const fs::path&p,std::string_view s){fs::create_directories(p.parent_path());{std::ofstream f(p,std::ios::binary|std::ios::trunc);if(!f)throw std::runtime_error("cannot create: "+p.string());f.write(s.data(),std::streamsize(s.size()));f.flush();if(!f)throw std::runtime_error("cannot write: "+p.string());}durable_flush(p);}
inline void write_file(const fs::path&p,const std::vector<std::uint8_t>&b){fs::create_directories(p.parent_path());{std::ofstream f(p,std::ios::binary|std::ios::trunc);if(!f)throw std::runtime_error("cannot create: "+p.string());if(!b.empty())f.write(reinterpret_cast<const char*>(b.data()),std::streamsize(b.size()));f.flush();if(!f)throw std::runtime_error("cannot write: "+p.string());}durable_flush(p);}
inline void remove_tree(const fs::path&p){std::error_code ec;fs::remove_all(p,ec);if(ec)throw std::runtime_error("cannot remove tree: "+p.string()+": "+ec.message());}
// Source and destination are platform-generated files, never user payloads.
// Both generations treat these files as immutable. The stage must own a new
// directory entry so rollback can discard it without touching the old one.
inline void stage_immutable(const fs::path&source,const fs::path&dest){
    std::error_code ec;
    fs::create_hard_link(source,dest,ec);
    if(ec){
        fs::copy_file(source,dest);
        durable_flush(dest);
    }
}
struct Transaction {
    fs::path owner,live,stage,backup,journal;bool committed=false,stage_ready=false;
    static constexpr std::string_view kStateJournal="EDF6ML_NATIVE_STATE_PUBLISH_V1\n";
    static constexpr std::string_view kLegacyJournal="EDF6ML_NATIVE_PUBLISH_V1\n";
    static std::string read_journal(const fs::path&path){
        if(!fs::exists(path))return {};
        std::ifstream input(path,std::ios::binary);
        if(!input)throw std::runtime_error("publish recovery cannot read journal");
        std::string journal;
        for(char byte;input.get(byte);)journal.push_back(byte);
        if(input.bad()||!input.eof()||journal.empty())
            throw std::runtime_error("publish recovery cannot read complete journal");
        return journal;
    }
    static void recover_only(const fs::path&mods){
        const auto owner=mods/".edf6ml",live=owner/"shadow",stage=owner/".shadow.stage";
        const auto backup=owner/".shadow.backup",journal=owner/"state"/"PUBLISH_JOURNAL_V1";
        fs::create_directories(owner/"state");
        if(fs::exists(backup)){
            if(!fs::exists(live)){
                std::error_code ec;
                fs::rename(backup,live,ec);
                if(ec)throw std::runtime_error("publish recovery restore failed: "+ec.message());
            }else{
                remove_tree(backup);
            }
        }
        // An unrenamed stage is the rollback marker until the journal is gone.
        std::error_code ec;
        fs::remove(journal,ec);
        if(ec)throw std::runtime_error("publish recovery journal cleanup failed: "+ec.message());
        remove_tree(stage);
    }
    explicit Transaction(const fs::path&mods):owner(mods/".edf6ml"),live(owner/"shadow"),stage(owner/".shadow.stage"),backup(owner/".shadow.backup"),journal(owner/"state"/"PUBLISH_JOURNAL_V1"){
        recover_only(mods);remove_tree(stage);fs::create_directories(stage);stage_ready=true;
    }
    ~Transaction(){if(!committed&&stage_ready){std::error_code ec;fs::remove_all(stage,ec);}}
    void recover(){recover_only(owner.parent_path());}
    fs::path path(std::string_view rel)const{return stage/fs::path(rel);}
    // A transient Windows handle without FILE_SHARE_DELETE can prevent a directory
    // rename just after staging. Retry only the failed rename, never the build.
    static void rename_generation(const fs::path&from,const fs::path&to,std::error_code&ec){
        fs::rename(from,to,ec);
#ifdef _WIN32
        for(DWORD delay:{10u,20u,40u,80u,160u}){
            if(!ec)return;
            if(ec!=std::errc::permission_denied&&ec!=std::errc::device_or_resource_busy&&
               ec!=std::error_code(ERROR_SHARING_VIOLATION,std::system_category())&&
               ec!=std::error_code(ERROR_LOCK_VIOLATION,std::system_category()))return;
            Sleep(delay);
            fs::rename(from,to,ec);
        }
#endif
    }
    void commit(std::string_view generation,std::string_view stateBindingSha={}){
        write_file(stage/"GENERATION_COMPLETE_V1",std::string(generation)+"\n");
        if(stateBindingSha.empty()){
            atomicfile::write(journal,std::string(kLegacyJournal)+"PREPARED\n"+std::string(generation)+"\n");
        }else{
            atomicfile::write(journal,std::string(kStateJournal)+std::string(generation)+"\n"+std::string(stateBindingSha)+"\n");
            // Keep an unrenamed stage on failure so recovery can distinguish
            // an interrupted rename from an active generation.
            stage_ready=false;
        }
        std::error_code ec;if(fs::exists(backup,ec))fs::remove_all(backup,ec);
        if(fs::exists(live,ec)){rename_generation(live,backup,ec);if(ec)throw std::runtime_error("publish live->backup failed: "+ec.message());}
        ec.clear();rename_generation(stage,live,ec);
        if(ec){std::error_code r;if(fs::exists(backup,r)&&!fs::exists(live,r))rename_generation(backup,live,r);throw std::runtime_error("publish stage->live failed: "+ec.message());}
        if(!stateBindingSha.empty()){
            // The core finalizes the durable registries from this generation.
            // Preserve the journal across a failure in any of those writes.
            committed=true;
            return;
        }
        atomicfile::write(journal,std::string(kLegacyJournal)+"ACTIVE\n"+std::string(generation)+"\n");
        ec.clear();fs::remove_all(backup,ec);if(ec)throw std::runtime_error("publish backup cleanup failed: "+ec.message());
        ec.clear();fs::remove(journal,ec);committed=true;
    }
};
}
