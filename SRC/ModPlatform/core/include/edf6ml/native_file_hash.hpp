#pragma once
#include <array>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include "edf6ml/sha256_tiny.hpp"
#if defined(_WIN32) && defined(EDF6ML_CNG_SHA256)
#include <bcrypt.h>
#endif

namespace edf6ml::core::filehash {
using Digest=std::array<std::uint8_t,32>;
#if defined(_WIN32) && defined(EDF6ML_CNG_SHA256)
// Scope both handles to a file so cleanup runs outside DLL unload.
// Small files stay on the portable path to avoid per-file provider overhead.
struct Provider {
    BCRYPT_ALG_HANDLE handle{};
    Provider(){
        if(BCryptOpenAlgorithmProvider(&handle,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)handle=nullptr;
    }
    ~Provider(){if(handle)BCryptCloseAlgorithmProvider(handle,0);}
    Provider(const Provider&)=delete;
};
struct Hash {
    BCRYPT_HASH_HANDLE handle{};
    Provider provider;
    Hash(){
        if(provider.handle&&BCryptCreateHash(provider.handle,&handle,nullptr,0,nullptr,0,0)<0)
            handle=nullptr;
    }
    ~Hash(){if(handle)BCryptDestroyHash(handle);}
    Hash(const Hash&)=delete;
};
#endif

template<class Read>inline Digest stream(Read read){
    std::array<char,1<<16> buffer;
    auto n=read(buffer);
#if defined(_WIN32) && defined(EDF6ML_CNG_SHA256)
    if(n==buffer.size()){
        Hash hash;
        if(hash.handle){
            do{
                if(BCryptHashData(hash.handle,reinterpret_cast<PUCHAR>(buffer.data()),static_cast<ULONG>(n),0)<0)
                    throw std::runtime_error("SHA-256 update failed");
                n=read(buffer);
            }while(n);
            Digest result{};
            if(BCryptFinishHash(hash.handle,result.data(),static_cast<ULONG>(result.size()),0)<0)
                throw std::runtime_error("SHA-256 finalization failed");
            return result;
        }
    }
#endif
    mppp::sha256tiny::Ctx ctx;
    mppp::sha256tiny::init(ctx);
    while(n){
        mppp::sha256tiny::update(ctx,buffer.data(),n);
        n=read(buffer);
    }
    return mppp::sha256tiny::final(ctx);
}
inline Digest sha256(const std::filesystem::path&path){
    std::ifstream in(path,std::ios::binary);
    if(!in)throw std::runtime_error("cannot hash file: "+path.string());
    auto read=[&](auto&buffer){
        in.read(buffer.data(),buffer.size());
        if(in.bad()||(!in&&!in.eof()))throw std::runtime_error("read error hashing file: "+path.string());
        return static_cast<std::size_t>(in.gcount());
    };
    return stream(read);
}
}
