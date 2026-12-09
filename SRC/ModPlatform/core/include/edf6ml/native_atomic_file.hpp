#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace edf6ml::core::atomicfile {
namespace fs=std::filesystem;

inline void durable_flush(const fs::path&p){
#ifdef _WIN32
    HANDLE h=CreateFileW(p.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)throw std::runtime_error("atomic state flush open failed: "+p.string());
    const BOOL ok=FlushFileBuffers(h);const DWORD err=ok?ERROR_SUCCESS:GetLastError();CloseHandle(h);
    if(!ok)throw std::runtime_error("atomic state FlushFileBuffers failed: "+std::to_string(err)+": "+p.string());
#else
    (void)p;
#endif
}

inline void replace(const fs::path&tmp,const fs::path&dst){
#ifdef _WIN32
    if(!MoveFileExW(tmp.c_str(),dst.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        const DWORD err=GetLastError();std::error_code ec;fs::remove(tmp,ec);
        throw std::runtime_error("atomic state replace failed: "+std::to_string(err));
    }
#else
    std::error_code ec;fs::rename(tmp,dst,ec);if(ec){fs::remove(tmp,ec);throw std::runtime_error("atomic state replace failed: "+ec.message());}
#endif
}

inline void install_new(const fs::path&tmp,const fs::path&dst){
#ifdef _WIN32
    // No REPLACE_EXISTING: a bundle updater that creates dst concurrently wins.
    // We fail closed rather than overwrite bytes that appeared after our scan.
    if(!MoveFileExW(tmp.c_str(),dst.c_str(),MOVEFILE_WRITE_THROUGH)){
        const DWORD err=GetLastError();std::error_code ec;fs::remove(tmp,ec);
        throw std::runtime_error("atomic state install-new failed: "+std::to_string(err));
    }
#else
    // Offline/non-Windows test fallback preserves the no-clobber contract. The
    // shipping runtime is Windows and uses the atomic same-volume rename above.
    std::error_code ec;
    if(!fs::copy_file(tmp,dst,fs::copy_options::none,ec)){
        std::error_code rm;fs::remove(tmp,rm);
        throw std::runtime_error("atomic state install-new failed: "+ec.message());
    }
    fs::remove(tmp,ec);
    if(ec)throw std::runtime_error("atomic state install-new temp cleanup failed: "+ec.message());
#endif
}

inline fs::path temp_for(const fs::path&p){auto t=p;t+=L".tmp";return t;}
inline void write(const fs::path&p,std::string_view s){
    fs::create_directories(p.parent_path());auto t=temp_for(p);
    {std::ofstream f(t,std::ios::binary|std::ios::trunc);if(!f)throw std::runtime_error("cannot create atomic state temp: "+t.string());f.write(s.data(),static_cast<std::streamsize>(s.size()));f.flush();if(!f)throw std::runtime_error("cannot write atomic state temp: "+t.string());}
    durable_flush(t);replace(t,p);
}
inline void write(const fs::path&p,const std::vector<std::uint8_t>&b){
    fs::create_directories(p.parent_path());auto t=temp_for(p);
    {std::ofstream f(t,std::ios::binary|std::ios::trunc);if(!f)throw std::runtime_error("cannot create atomic state temp: "+t.string());if(!b.empty())f.write(reinterpret_cast<const char*>(b.data()),static_cast<std::streamsize>(b.size()));f.flush();if(!f)throw std::runtime_error("cannot write atomic state temp: "+t.string());}
    durable_flush(t);replace(t,p);
}
}
