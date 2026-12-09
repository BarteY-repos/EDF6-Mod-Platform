#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "edf6ml/patch_executor.hpp"

// MissionBundle-owned executable patches are installed once for process lifetime,
// but every executable entry is guarded by the loader-owned shared scope cell.
// The cell is the sole runtime execution authority. We intentionally do NOT poll
// MissionMgr/ModeList inside injected code: those fields can be stale-but-consistent
// during transitions, which was the decisive HF34 defect.
namespace edf6ml::patcher::scoped {
namespace detail {
struct Site {std::uint64_t offset{};std::size_t length{};bool call{};Expr patchedTarget{};std::vector<std::uint8_t> original;std::vector<std::uint8_t> patchTail;};
inline std::uint64_t offset(const Expr&e){return e.base+std::uint64_t(e.delta);}
inline void raw(FilePlan&f,const Expr&a,const std::vector<std::uint8_t>&b){WriteOp w;w.address=a;w.kind=WriteKind::Raw;w.raw=b;f.writes.push_back(std::move(w));}
inline void pointer(FilePlan&f,const Expr&a,const Expr&t){WriteOp w;w.address=a;w.kind=WriteKind::Rel32;w.target=t;f.writes.push_back(std::move(w));}
inline Expr at(std::uint32_t id,std::size_t off){return {BaseKind::Allocation,id,std::int64_t(off)};}
inline Expr mod(std::uint64_t off){return {BaseKind::Module,off,0};}
inline void imm64(std::vector<std::uint8_t>&b,std::uintptr_t v){for(int i=0;i<8;++i)b.push_back(std::uint8_t(std::uint64_t(v)>>(8*i)));}
inline void imm32(std::vector<std::uint8_t>&b,std::uint32_t v){for(int i=0;i<4;++i)b.push_back(std::uint8_t(v>>(8*i)));}
inline bool valid_slots(const std::vector<int>&slots,std::set<int>&unique,std::string&err){
    if(slots.empty()||slots.size()>97){err="scoped patch missing physical slots";return false;}
    for(int s:slots){if(s<3||s>99||!unique.insert(s).second){err="scoped patch invalid slot";return false;}}
    return true;
}
inline bool replay(const Site&s,std::vector<std::uint8_t>&bytes,std::vector<std::pair<std::size_t,Expr>>&rel,std::string&err){
    std::size_t i=0;
    auto ripTarget=[&](std::size_t n)->Expr{std::int32_t d=0;std::memcpy(&d,s.original.data()+i+n-4,4);return mod(std::uint64_t(std::int64_t(s.offset)+std::int64_t(i+n)+d));};
    while(i<s.original.size()){
        const auto*p=s.original.data()+i;const auto left=s.original.size()-i;
        if(left>=5&&(p[0]==0xe8||p[0]==0xe9)){bytes.push_back(p[0]);rel.emplace_back(bytes.size(),ripTarget(5));bytes.insert(bytes.end(),4,0);i+=5;}
        else if(left>=7&&p[0]==0x48&&p[1]==0x8d&&p[2]==0x0d){bytes.insert(bytes.end(),p,p+3);rel.emplace_back(bytes.size(),ripTarget(7));bytes.insert(bytes.end(),4,0);i+=7;}
        else if(left>=3&&p[0]==0x48&&p[1]==0x8b&&p[2]==0x06){bytes.insert(bytes.end(),p,p+3);i+=3;}
        else if(left>=8&&p[0]==0xf3&&p[1]==0x0f&&p[2]==0x11&&p[3]==0x85){bytes.insert(bytes.end(),p,p+8);i+=8;}
        else if(left>=5&&p[0]==0x2d){bytes.insert(bytes.end(),p,p+5);i+=5;}
        else if(left>=7&&p[0]==0x81&&p[1]==0x78&&p[2]==0x04){bytes.insert(bytes.end(),p,p+7);i+=7;}
        else {err="unsupported original instruction in scoped detour";return false;}
    }
    return true;
}
inline void emit_scope_test(std::vector<std::uint8_t>&b,std::vector<std::pair<std::size_t,Expr>>&rel,
                            std::uint32_t allocId,std::uintptr_t scopeCell,const std::set<int>&slots,
                            std::vector<std::size_t>&allowed){
    // pushfq; push rax; mov rax,scopeCell. The shared cell is an address in
    // EDF6MLCore.dll and remains stable while any scoped injected code exists.
    b.push_back(0x9c);b.push_back(0x50);b.insert(b.end(),{0x48,0xb8});imm64(b,scopeCell);
    for(int slot:slots){b.insert(b.end(),{0x81,0x38});imm32(b,std::uint32_t(slot));b.insert(b.end(),{0x0f,0x84});allowed.push_back(b.size());b.insert(b.end(),4,0);rel.emplace_back(allowed.back(),at(allocId,0));}
}
inline void patch_rel_target(std::vector<std::pair<std::size_t,Expr>>&rel,std::size_t pos,const Expr&t){for(auto&x:rel)if(x.first==pos){x.second=t;return;}}
} // namespace detail

struct CallbackEntry {Expr original;bool returnsBool{};};

inline bool GuardCallback(FilePlan&plan,std::uintptr_t scopeCell,const std::vector<int>&physicalSlots,
                          const CallbackEntry&entry,Expr&wrapper,std::string&err){
    std::set<int>unique;if(!scopeCell){err="scope cell unavailable";return false;}if(!detail::valid_slots(physicalSlots,unique,err))return false;
    if(entry.original.kind!=BaseKind::Allocation){err="callback target must be patch allocation";return false;}
    const std::uint32_t id=std::uint32_t(plan.allocations.size());plan.allocations.push_back({id,512,detail::mod(0x1EC4A4)});wrapper=detail::at(id,0);
    std::vector<std::uint8_t>b;std::vector<std::pair<std::size_t,Expr>>rel;std::vector<std::size_t>allowed;
    detail::emit_scope_test(b,rel,id,scopeCell,unique,allowed);
    b.insert(b.end(),{0x58,0x9d,0x31,0xc0,0xc3});
    const auto allow=b.size();b.insert(b.end(),{0x58,0x9d,0xe9});const auto originalRel=b.size();b.insert(b.end(),4,0);rel.emplace_back(originalRel,entry.original);
    for(auto p:allowed)detail::patch_rel_target(rel,p,detail::at(id,allow));
    if(b.size()>512){err="callback guard too large";return false;}
    detail::raw(plan,detail::at(id,0),b);for(const auto&x:rel)detail::pointer(plan,detail::at(id,x.first),x.second);return true;
}

inline bool GuardFile(const FilePlan&input,const Callbacks&cb,std::uintptr_t scopeCell,const std::vector<int>&physicalSlots,
                      FilePlan&output,std::string&err){
    output=FilePlan{};output.name=input.name;std::set<int>unique;
    if(!scopeCell){err="scope cell unavailable";return false;}if(!detail::valid_slots(physicalSlots,unique,err))return false;
    if(!cb.module_base||!cb.read){err="scoped patch callbacks";return false;}
    struct Atom{std::uint64_t at;WriteOp w;};std::vector<Atom>atoms;
    for(const auto&w:input.writes){
        if(w.address.kind==BaseKind::Allocation){output.writes.push_back(w);continue;}
        if(w.address.kind!=BaseKind::Module){err="nonallocation patch destination not supported";return false;}
        const auto off=detail::offset(w.address);if(off>0x3fffffff){err="module write beyond supported RVA";return false;}atoms.push_back({off,w});
    }
    if(atoms.empty()){err="scoped patch without guarded module writes";return false;}
    std::sort(atoms.begin(),atoms.end(),[](auto&a,auto&b){return a.at<b.at;});std::vector<detail::Site>sites;
    for(std::size_t i=0;i<atoms.size();){
        const auto&head=atoms[i];if(head.w.kind!=WriteKind::Raw||head.w.raw.size()!=1||(head.w.raw[0]!=0xe9&&head.w.raw[0]!=0xe8)){err="unguarded or unsupported module write";return false;}
        if(i+1>=atoms.size()||atoms[i+1].at!=head.at+1||atoms[i+1].w.kind!=WriteKind::Rel32){err="scoped detour missing rel32";return false;}
        detail::Site s;s.offset=head.at;s.call=head.w.raw[0]==0xe8;s.patchedTarget=atoms[i+1].w.target;s.length=5;i+=2;
        while(i<atoms.size()&&atoms[i].at==s.offset+s.length&&atoms[i].w.kind==WriteKind::Raw){const auto&tail=atoms[i].w.raw;if(tail.size()==3&&tail==std::vector<std::uint8_t>{0x0f,0x1f,0x00}){}else if(tail.size()==5&&tail==std::vector<std::uint8_t>{0x0f,0x1f,0x44,0x00,0x00}){}else if(tail.size()==2&&tail==std::vector<std::uint8_t>{0x66,0x90}){}else{err="unsupported detour padding";return false;}s.patchTail.insert(s.patchTail.end(),tail.begin(),tail.end());s.length+=tail.size();++i;}
        if(i<atoms.size()&&atoms[i].at<s.offset+s.length){err="overlapping detours";return false;}s.original.resize(s.length);
        if(!cb.read(cb.ctx,cb.module_base+s.offset,s.original.data(),s.length)){err="cannot read original module instructions";return false;}
        std::vector<std::uint8_t>probe;std::vector<std::pair<std::size_t,Expr>>rr;if(!detail::replay(s,probe,rr,err))return false;sites.push_back(std::move(s));
    }
    output.allocations=input.allocations;
    for(const auto&s:sites){
        const std::uint32_t id=std::uint32_t(output.allocations.size());output.allocations.push_back({id,1024,detail::mod(s.offset)});
        std::vector<std::uint8_t>b;std::vector<std::pair<std::size_t,Expr>>rel;std::vector<std::size_t>allowed;detail::emit_scope_test(b,rel,id,scopeCell,unique,allowed);
        b.insert(b.end(),{0x58,0x9d});
        std::vector<std::uint8_t>replayed;std::vector<std::pair<std::size_t,Expr>>origRel;if(!detail::replay(s,replayed,origRel,err))return false;
        for(const auto&x:origRel){rel.emplace_back(b.size()+x.first,x.second);}
        b.insert(b.end(),replayed.begin(),replayed.end());b.push_back(0xe9);const auto back=b.size();b.insert(b.end(),4,0);rel.emplace_back(back,detail::mod(s.offset+s.length));
        const auto enabled=b.size();b.insert(b.end(),{0x58,0x9d,s.call?std::uint8_t(0xe8):std::uint8_t(0xe9)});const auto target=b.size();b.insert(b.end(),4,0);rel.emplace_back(target,s.patchedTarget);if(s.call){b.push_back(0xe9);const auto ret=b.size();b.insert(b.end(),4,0);rel.emplace_back(ret,detail::mod(s.offset+s.length));}
        for(auto p:allowed)detail::patch_rel_target(rel,p,detail::at(id,enabled));
        if(b.size()>1024){err="scoped patch guard exceeds allocation";return false;}
        detail::raw(output,detail::at(id,0),b);for(const auto&x:rel)detail::pointer(output,detail::at(id,x.first),x.second);
        detail::raw(output,detail::mod(s.offset),{0xe9});detail::pointer(output,detail::mod(s.offset+1),detail::at(id,0));if(!s.patchTail.empty())detail::raw(output,detail::mod(s.offset+5),s.patchTail);
    }
    return true;
}

// Exact known AngelScript registration adapter. The added registrations are
// reached only when the owner scope cell is active, so VMs created for vanilla
// EDF6 / EDF5-port contexts never receive the two DLC4 command names. Callback
// wrappers remain as defense in depth in case an owner VM survives a transition.
inline bool GuardRegistrationFile(const FilePlan&input,const Callbacks&cb,std::uintptr_t scopeCell,const std::vector<int>&slots,
                                  const std::vector<CallbackEntry>&functions,FilePlan&out,std::string&err){
    if(slots.empty()||functions.empty()){err="missing owner or callback manifest";return false;}
    FilePlan withCallbacks=input;std::size_t moduleSites=0;
    for(const auto&w:input.writes)if(w.address.kind==BaseKind::Module){const auto off=detail::offset(w.address);if(off<0x1EC4A4||off>=0x1EC4AC){err="registration writes beyond declared site";return false;}++moduleSites;}
    if(moduleSites!=3){err="unexpected registration patch shape";return false;}
    for(const auto&fn:functions){Expr wrapper;if(!GuardCallback(withCallbacks,scopeCell,slots,fn,wrapper,err))return false;std::size_t references=0;
        for(std::size_t wi=0;wi<input.writes.size();++wi){auto&w=withCallbacks.writes[wi];if(!(w.address.kind==BaseKind::Allocation&&w.kind==WriteKind::Rel32&&w.target.kind==fn.original.kind&&w.target.base==fn.original.base&&w.target.delta==fn.original.delta))continue;
            const auto off=std::uint64_t(w.address.delta);if(off<3){err="callback LEA offset invalid";return false;}bool known=false;
            for(const auto&b:input.writes)if(b.address.kind==BaseKind::Allocation&&b.address.base==w.address.base&&b.kind==WriteKind::Raw&&b.address.delta==std::int64_t(off-3)&&b.raw==std::vector<std::uint8_t>{0x48,0x8d,0x0d}){known=true;break;}
            if(!known){err="callback pointer source not recognized LEA";return false;}w.target=wrapper;++references;}
        if(references!=1){err="callback address must have exactly one registration pointer";return false;}
    }
    return GuardFile(withCallbacks,cb,scopeCell,slots,out,err);
}
} // namespace edf6ml::patcher::scoped
