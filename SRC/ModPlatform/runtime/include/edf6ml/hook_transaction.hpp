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
// Small jump stubs inside rel32 reach of EDF.dll, so a call site (E8 rel32) can be pointed at code in this DLL.
// One page, never freed: a stub left behind by a rolled-back transaction is unreachable and harmless.
class NearThunks {
public:
    void* Make(const void* anchor,const void* target) noexcept {
        if(!anchor||!target)return nullptr;
        if(!page_){page_=Allocate(anchor);if(!page_)return nullptr;}
        if(used_+16>0x1000)return nullptr;
        std::uint8_t stub[16]={0x48,0xB8,0,0,0,0,0,0,0,0,0xFF,0xE0,0xCC,0xCC,0xCC,0xCC};
        const auto address=reinterpret_cast<std::uintptr_t>(target);std::memcpy(stub+2,&address,8);
        DWORD old=0;if(!VirtualProtect(page_,0x1000,PAGE_READWRITE,&old))return nullptr;
        std::memcpy(page_+used_,stub,16);DWORD ignored=0;
        if(!VirtualProtect(page_,0x1000,PAGE_EXECUTE_READ,&ignored))return nullptr;
        FlushInstructionCache(GetCurrentProcess(),page_+used_,16);
        void* made=page_+used_;used_+=16;return made;
    }
private:
    static std::uint8_t* Allocate(const void* anchor) noexcept {
        SYSTEM_INFO info{};GetSystemInfo(&info);
        const std::uintptr_t g=info.dwAllocationGranularity?info.dwAllocationGranularity:0x10000;
        const auto base=reinterpret_cast<std::uintptr_t>(anchor)&~(g-1);
        constexpr std::uintptr_t kReach=0x60000000;
        for(std::uintptr_t step=g;step<kReach;step+=g){
            void* p=nullptr;
            if(base>step)p=VirtualAlloc(reinterpret_cast<void*>(base-step),0x1000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READ);
            if(!p)p=VirtualAlloc(reinterpret_cast<void*>(base+step),0x1000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READ);
            if(p)return static_cast<std::uint8_t*>(p);
        }
        return nullptr;
    }
    std::uint8_t* page_=nullptr;std::size_t used_=0;
};
// The call at site (E8 rel32) must still call expected; nothing else is accepted.
// Where a near call goes now, or null when there is no such call.
inline const std::uint8_t* CallTarget(const std::uint8_t* site) noexcept {
    if(!site||site[0]!=0xE8)return nullptr;
    std::int32_t rel=0;std::memcpy(&rel,site+1,4);return site+5+rel;
}
inline bool CallTargets(const std::uint8_t* site,const void* expected) noexcept {
    if(!site||!expected||site[0]!=0xE8)return false;
    std::int32_t rel=0;std::memcpy(&rel,site+1,4);
    return site+5+rel==static_cast<const std::uint8_t*>(expected);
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
    bool RedirectCall(std::uint8_t* site,const void* expected,const void* replacement,NearThunks& thunks) noexcept {
        if(!CallTargets(site,expected)||!replacement)return false;
        void* stub=thunks.Make(site,replacement);if(!stub)return false;
        const auto delta=static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(stub))-static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(site+5));
        if(delta>0x7FFFFFF0||delta<-0x7FFFFFF0)return false;
        const auto rel=static_cast<std::int32_t>(delta);return Apply(site+1,&rel,4);
    }
    bool Rollback() noexcept { bool ok=true;while(count_){auto& r=records_[--count_];if(r.applied)ok=RawWrite(r.addr,r.original.data(),r.len)&&ok;r={};}return ok; }
    void Commit() noexcept { for(std::size_t i=0;i<count_;++i)records_[i]={};count_=0; }
    ~Transaction() noexcept { if(count_)(void)Rollback(); }
private: std::array<Record,64> records_{};std::size_t count_=0;
};
}
