#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <windows.h>
#include "absolute_jump.hpp"

namespace edf6ml::hook {
struct Record { void* addr=nullptr; std::array<std::uint8_t,64> original{}; std::size_t len=0; bool applied=false; };
inline bool RawWrite(void* addr,const void* data,std::size_t len) noexcept {
    if(!addr||!data||len==0||len>64)return false;
    DWORD old=0;if(!VirtualProtect(addr,len,PAGE_EXECUTE_READWRITE,&old))return false;
    std::memcpy(addr,data,len);const BOOL flushed=FlushInstructionCache(GetCurrentProcess(),addr,len);const bool same=std::memcmp(addr,data,len)==0;
    DWORD ignored=0;const BOOL restored=VirtualProtect(addr,len,old,&ignored);return flushed&&same&&restored;
}
class Transaction {
public:
    bool Apply(void* addr,const void* data,std::size_t len) noexcept {
        if(!addr||!data||len==0||len>64||count_>=records_.size())return false;
        Record r{};r.addr=addr;r.len=len;std::memcpy(r.original.data(),addr,len);
        if(!RawWrite(addr,data,len)){(void)RawWrite(addr,r.original.data(),len);return false;}
        r.applied=true;records_[count_++]=r;return true;
    }
    template<std::size_t N> bool AbsoluteJump(std::uint8_t* site,const void* target,const std::array<std::uint8_t,N>& expected) noexcept {
        static_assert(N>=14 && N<=64);if(!site||!target||std::memcmp(site,expected.data(),N)!=0)return false;
        const auto patch=edf6ml::runtime::BuildAbsoluteIndirectJump<N>(reinterpret_cast<std::uintptr_t>(target));return Apply(site,patch.data(),N);
    }
    template<std::size_t N> bool Mppp15PlusNop3(std::uint8_t* site,const void* target,const std::array<std::uint8_t,N>& expected) noexcept {
        static_assert(N==18);if(!site||!target||std::memcmp(site,expected.data(),N)!=0)return false;
        auto patch=edf6ml::runtime::BuildAbsoluteIndirectJump<N>(reinterpret_cast<std::uintptr_t>(target));
        patch[14]=0xCC;patch[15]=0x0F;patch[16]=0x1F;patch[17]=0x00;
        return Apply(site,patch.data(),N);
    }
    bool Rollback() noexcept { bool ok=true;while(count_){auto& r=records_[--count_];if(r.applied)ok=RawWrite(r.addr,r.original.data(),r.len)&&ok;r={};}return ok; }
    void Commit() noexcept { for(std::size_t i=0;i<count_;++i)records_[i]={};count_=0; }
    ~Transaction() noexcept { if(count_)(void)Rollback(); }
private: std::array<Record,32> records_{};std::size_t count_=0;
};
}
