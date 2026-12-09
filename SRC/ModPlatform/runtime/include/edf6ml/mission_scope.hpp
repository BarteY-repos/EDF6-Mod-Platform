#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include "edf_wstring.hpp"
#include "cri_path.hpp"

namespace edf6ml::mission {
constexpr int kMinCustomSlot=3;
constexpr int kMaxCustomSlot=99;

enum class Scope : std::uint8_t { None=0, Pack=1, Bundle=2 };

inline bool ValidSlot(int slot) noexcept { return slot>=kMinCustomSlot && slot<=kMaxCustomSlot; }
inline bool IsReadOnlyOpen(std::uint32_t flags) noexcept { return (flags&1u)!=0 && (flags&2u)==0; }

inline bool MissionPathPrefix(std::wstring_view value,std::wstring_view prefix) noexcept {
    if(value.size()<prefix.size())return false;
    for(std::size_t i=0;i<prefix.size();++i){
        const wchar_t a=value[i],b=prefix[i];
        if((a==L'/'||a==L'\\')&&(b==L'/'||b==L'\\'))continue;
        if(edf6ml::runtime::AsciiLower(a)!=edf6ml::runtime::AsciiLower(b))return false;
    }
    return true;
}

// Some mission resources carry the target MissionPack identity in the CRI
// request itself. This identity exists before MissionMgr+0x14FD0 is committed,
// so it is the stronger authority for those exact resource families.
inline int RequestedMissionSlotAny(std::wstring_view cri_path,bool* is_list=nullptr,bool* is_payload=nullptr) noexcept {
    if(is_list)*is_list=false;
    if(is_payload)*is_payload=false;
    if(!edf6ml::runtime::SafeCriPath(cri_path))return -1;
    const auto tail=cri_path.substr(edf6ml::runtime::kCriPrefix.size());
    constexpr std::wstring_view list_prefix=L"MISSION/MISSIONLIST_MISSIONPACK";
    constexpr std::wstring_view pack_prefix=L"MISSION/MissionPack";
    auto parse_two=[&](std::size_t pos,wchar_t required_next)->int{
        if(tail.size()<=pos+2)return -1;
        const wchar_t a=tail[pos],b=tail[pos+1],next=tail[pos+2];
        if(a<L'0'||a>L'9'||b<L'0'||b>L'9')return -1;
        if(required_next==L'/' ? (next!=L'/'&&next!=L'\\') : next!=required_next)return -1;
        return int(a-L'0')*10+int(b-L'0');
    };
    if(MissionPathPrefix(tail,list_prefix)){const int s=parse_two(list_prefix.size(),L'.');if(s>=0&&is_list)*is_list=true;return s;}
    if(MissionPathPrefix(tail,pack_prefix)){const int s=parse_two(pack_prefix.size(),L'/');if(s>=0&&is_payload)*is_payload=true;return s;}
    return -1;
}
inline int RequestedMissionSlot(std::wstring_view cri_path) noexcept {
    const int slot=RequestedMissionSlotAny(cri_path);return ValidSlot(slot)?slot:-1;
}

inline std::array<wchar_t,11> AliasPrefix(int slot,bool pack) noexcept {
    std::array<wchar_t,11> out{L'.',L'/',L'.',L'm',L'p',L'p',L'0',L'0',pack?L'p':L'b',L'/',0};
    if(slot<0)slot=0;
    out[6]=wchar_t(L'0'+((slot/10)%10));
    out[7]=wchar_t(L'0'+(slot%10));
    return out;
}

inline bool ParseManagedSlotMapRow(std::string_view row,int& slot) noexcept {
    std::array<std::string_view,5> f{};std::size_t start=0;
    for(std::size_t i=0;i<4;++i){const auto tab=row.find('\t',start);if(tab==std::string_view::npos)return false;f[i]=row.substr(start,tab-start);start=tab+1;}
    if(row.find('\t',start)!=std::string_view::npos)return false;
    f[4]=row.substr(start);
    for(auto x:f)if(x.empty())return false;
    if(f[0].size()!=2||f[0][0]<'0'||f[0][0]>'9'||f[0][1]<'0'||f[0][1]>'9')return false;
    slot=(f[0][0]-'0')*10+(f[0][1]-'0');return ValidSlot(slot);
}

inline bool ParseManagedSlotMapText(std::string_view text,std::array<bool,100>& out) noexcept {
    out.fill(false);constexpr std::string_view header="#slot\tbundle_folder\tpack_root\tbundle_id\tpack_id";
    std::array<bool,100> parsed{};bool saw=false;std::size_t pos=0;
    while(pos<=text.size()){
        const auto nl=text.find('\n',pos);const auto end=nl==std::string_view::npos?text.size():nl;auto line=text.substr(pos,end-pos);
        if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
        if(!line.empty()){
            if(!saw){if(line.size()>=3&&static_cast<unsigned char>(line[0])==0xef&&static_cast<unsigned char>(line[1])==0xbb&&static_cast<unsigned char>(line[2])==0xbf)line.remove_prefix(3);if(line!=header)return false;
                saw=true;}
            else if(line.front()!='#'){int slot=-1;if(!ParseManagedSlotMapRow(line,slot)||parsed[std::size_t(slot)])return false;parsed[std::size_t(slot)]=true;}
        }
        if(nl==std::string_view::npos)break;
        pos=nl+1;
    }
    if(!saw)return false;
    out=parsed;
    return true;
}



enum class EntitlementPolicy : std::uint8_t { LegacyParity=0, BaseOwned=1 };

inline bool ParseEntitlementPolicyText(std::string_view text,const std::array<bool,100>& managed,std::array<bool,100>& base_owned) noexcept {
    base_owned.fill(false);
    constexpr std::string_view header="EDF6ML_MISSION_ENTITLEMENT_POLICY_V1";
    std::array<bool,100> seen{};bool saw=false,eof=false;std::size_t pos=0;
    while(pos<=text.size()){
        const auto nl=text.find('\n',pos);const auto end=nl==std::string_view::npos?text.size():nl;auto line=text.substr(pos,end-pos);
        if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
        if(!line.empty()){
            if(eof)return false;
            if(!saw){
                if(line.size()>=3&&static_cast<unsigned char>(line[0])==0xef&&static_cast<unsigned char>(line[1])==0xbb&&static_cast<unsigned char>(line[2])==0xbf)line.remove_prefix(3);
                if(line!=header)return false;
                saw=true;
            }else if(line=="EOF")eof=true;
            else if(line.front()!='#'){
                const auto tab=line.find('\t');if(tab==std::string_view::npos||line.find('\t',tab+1)!=std::string_view::npos)return false;
                const auto a=line.substr(0,tab),policy=line.substr(tab+1);
                if(a.size()!=2||a[0]<'0'||a[0]>'9'||a[1]<'0'||a[1]>'9')return false;
                const int slot=(a[0]-'0')*10+(a[1]-'0');
                if(!ValidSlot(slot)||!managed[std::size_t(slot)]||seen[std::size_t(slot)])return false;
                seen[std::size_t(slot)]=true;
                if(policy=="BASE_OWNED")base_owned[std::size_t(slot)]=true;
                else if(policy=="LEGACY_PARITY")base_owned[std::size_t(slot)]=false;
                else return false;
            }
        }
        if(nl==std::string_view::npos)break;
        pos=nl+1;
    }
    if(!saw||!eof)return false;
    for(std::size_t i=0;i<managed.size();++i)if(managed[i]!=seen[i])return false;
    return true;
}

constexpr std::size_t kProviderPathCap=1024;
struct ProviderRootsUtf8 {
    std::array<char,kProviderPathCap+1> pack{};
    std::array<char,kProviderPathCap+1> bundle{};
    std::size_t pack_len=0;
    std::size_t bundle_len=0;
    bool valid=false;
};

inline bool IsSafeDirectProviderRoot(std::string_view v) noexcept {
    if(v=="-")return true;
    if(v.empty()||v.size()>kProviderPathCap)return false;
    // Final native MissionBundle provider roots must stay at or below ./Mods and must
    // not contain traversal or control characters. Slash spelling is normalized
    // by the Core before publication.
    if(!(v=="./Mods"||v==".\\Mods"||v.starts_with("./Mods/")||v.starts_with(".\\Mods\\")))return false;
    for(char c:v){const auto u=static_cast<unsigned char>(c);if(u<0x20||u==0x7f)return false;}
    std::string_view t=v;
    while(!t.empty()){
        auto n=t.find_first_of("/\\");auto seg=t.substr(0,n);
        if(seg=="..")return false;
        if(n==std::string_view::npos) break;
        t.remove_prefix(n+1);
    }
    return true;
}

inline bool CopyProviderRoot(std::string_view in,std::array<char,kProviderPathCap+1>& out,std::size_t& len) noexcept {
    out.fill(0);len=0;if(in=="-")return true;if(!IsSafeDirectProviderRoot(in))return false;
    len=in.size();std::memcpy(out.data(),in.data(),len);return true;
}

inline bool ParseProviderRootsRow(std::string_view row,int& slot,ProviderRootsUtf8& out) noexcept {
    std::array<std::string_view,3> f{};std::size_t start=0;
    for(std::size_t i=0;i<2;++i){const auto tab=row.find('\t',start);if(tab==std::string_view::npos)return false;f[i]=row.substr(start,tab-start);start=tab+1;}
    if(row.find('\t',start)!=std::string_view::npos) return false;
    f[2]=row.substr(start);
    if(f[0].size()!=2||f[0][0]<'0'||f[0][0]>'9'||f[0][1]<'0'||f[0][1]>'9')return false;
    slot=(f[0][0]-'0')*10+(f[0][1]-'0');if(!ValidSlot(slot))return false;
    ProviderRootsUtf8 r{};if(!CopyProviderRoot(f[1],r.pack,r.pack_len)||!CopyProviderRoot(f[2],r.bundle,r.bundle_len))return false;
    // Both roots may legitimately be absent: the managed slot then falls through
    // to global Mods and finally vanilla, matching the historical precedence.
    r.valid=true;out=r;return true;
}

inline bool ParseProviderRootsText(std::string_view text,std::array<ProviderRootsUtf8,100>& out) noexcept {
    out.fill({});constexpr std::string_view header="EDF6ML_MISSION_PROVIDER_MAP_V1";
    std::array<bool,100> parsed{};bool saw=false,eof=false;std::size_t pos=0;
    while(pos<=text.size()){
        const auto nl=text.find('\n',pos);const auto end=nl==std::string_view::npos?text.size():nl;auto line=text.substr(pos,end-pos);
        if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
        if(!line.empty()){
            if(eof)return false;
            if(!saw){if(line.size()>=3&&static_cast<unsigned char>(line[0])==0xef&&static_cast<unsigned char>(line[1])==0xbb&&static_cast<unsigned char>(line[2])==0xbf)line.remove_prefix(3);if(line!=header)return false;
                saw=true;}
            else if(line=="EOF")eof=true;
            else if(line.front()!='#'){
                int slot=-1;ProviderRootsUtf8 r{};if(!ParseProviderRootsRow(line,slot,r)||parsed[std::size_t(slot)])return false;
                parsed[std::size_t(slot)]=true;out[std::size_t(slot)]=r;
            }
        }
        if(nl==std::string_view::npos) break;
        pos=nl+1;
    }
    return saw&&eof;
}

constexpr std::size_t kLogicalIdCap=64;
struct ProviderIdentity {
    std::array<wchar_t,kLogicalIdCap+1> bundle_id{};
    std::array<wchar_t,kLogicalIdCap+1> pack_id{};
    std::size_t bundle_len=0;
    std::size_t pack_len=0;
    bool valid=false;
};

inline bool SafeLogicalId(std::string_view v) noexcept {
    if(v.empty()||v.size()>kLogicalIdCap)return false;
    auto ok=[](char c) noexcept {
        return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-';
    };
    if(!((v[0]>='a'&&v[0]<='z')||(v[0]>='0'&&v[0]<='9')))return false;
    for(char c:v)if(!ok(c))return false;
    return true;
}

inline bool WidenLogicalId(std::string_view in,std::array<wchar_t,kLogicalIdCap+1>& out,std::size_t& len) noexcept {
    if(!SafeLogicalId(in))return false;
    out.fill(0);len=in.size();
    for(std::size_t i=0;i<in.size();++i)out[i]=static_cast<unsigned char>(in[i]);
    return true;
}

inline bool ParseProviderIdentityRow(std::string_view row,int& slot,ProviderIdentity& out) noexcept {
    std::array<std::string_view,5> f{};std::size_t start=0;
    for(std::size_t i=0;i<4;++i){const auto tab=row.find('\t',start);if(tab==std::string_view::npos)return false;f[i]=row.substr(start,tab-start);start=tab+1;}
    if(row.find('\t',start)!=std::string_view::npos)return false;
    f[4]=row.substr(start);
    if(!ParseManagedSlotMapRow(row,slot))return false;
    ProviderIdentity p{};
    if(!WidenLogicalId(f[3],p.bundle_id,p.bundle_len)||!WidenLogicalId(f[4],p.pack_id,p.pack_len))return false;
    p.valid=true;out=p;return true;
}

inline bool ParseProviderIdentityText(std::string_view text,std::array<ProviderIdentity,100>& out) noexcept {
    out.fill({});constexpr std::string_view header="#slot\tbundle_folder\tpack_root\tbundle_id\tpack_id";
    std::array<bool,100> parsed{};bool saw=false;std::size_t pos=0;
    while(pos<=text.size()){
        const auto nl=text.find('\n',pos);const auto end=nl==std::string_view::npos?text.size():nl;auto line=text.substr(pos,end-pos);
        if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
        if(!line.empty()){
            if(!saw){if(line.size()>=3&&static_cast<unsigned char>(line[0])==0xef&&static_cast<unsigned char>(line[1])==0xbb&&static_cast<unsigned char>(line[2])==0xbf)line.remove_prefix(3);if(line!=header)return false;
                saw=true;}
            else if(line.front()!='#'){
                int slot=-1;ProviderIdentity p{};
                if(!ParseProviderIdentityRow(line,slot,p)||parsed[std::size_t(slot)])return false;
                parsed[std::size_t(slot)]=true;out[std::size_t(slot)]=p;
            }
        }
        if(nl==std::string_view::npos)break;
        pos=nl+1;
    }
    return saw;
}

struct FileRoute {
    int slot = -1;
    Scope scope = Scope::None;
    std::wstring tail;
    std::wstring target;
};
struct FileRouteSnapshot { std::vector<FileRoute> routes; };

class FileRouteMap {
public:
    FileRouteMap() {
        auto initial = std::make_unique<FileRouteSnapshot>();
        const auto* p = initial.get();
        initial_ = std::move(initial);
        snapshot_.store(p, std::memory_order_release);
    }

    bool Assign(const std::vector<FileRoute>& routes, std::string* error = nullptr) {
        if (assigned_) {
            if (error) *error = "mission-file-route-already-assigned";
            return false;
        }
        auto next = std::make_unique<FileRouteSnapshot>();
        next->routes.reserve(routes.size());
        for (const auto& route : routes) {
            if (!ValidSlot(route.slot) ||
                (route.scope != Scope::Pack && route.scope != Scope::Bundle) ||
                route.tail.empty() || route.target.empty()) {
                if (error) *error = "unsafe-mission-file-route";
                return false;
            }
            std::wstring synthetic(edf6ml::runtime::kCriPrefix);
            synthetic += route.tail;
            auto normalized = edf6ml::runtime::NormalizeLogical(synthetic);
            if (normalized.empty()) {
                if (error) *error = "unsafe-mission-file-route-tail";
                return false;
            }
            next->routes.push_back({route.slot, route.scope, std::move(normalized), route.target});
        }
        std::sort(next->routes.begin(), next->routes.end(), [](const FileRoute& a, const FileRoute& b) {
            if (a.slot != b.slot) return a.slot < b.slot;
            if (a.scope != b.scope) return int(a.scope) < int(b.scope);
            return a.tail < b.tail;
        });
        const auto dup = std::adjacent_find(next->routes.begin(), next->routes.end(),
            [](const FileRoute& a, const FileRoute& b) {
                return a.slot == b.slot && a.scope == b.scope && a.tail == b.tail;
            });
        if (dup != next->routes.end()) {
            if (error) *error = "duplicate-mission-file-route";
            return false;
        }
        const auto* p = next.get();
        published_ = std::move(next);
        snapshot_.store(p, std::memory_order_release);
        assigned_ = true;
        return true;
    }

    const std::wstring* Resolve(int slot, Scope scope, std::wstring_view raw_tail) const noexcept {
        if (!ValidSlot(slot) ||
            (scope != Scope::Pack && scope != Scope::Bundle) || raw_tail.empty()) return nullptr;
        const auto* snapshot = snapshot_.load(std::memory_order_acquire);
        if (!snapshot) return nullptr;
        auto compare_tail = [](std::wstring_view normalized, std::wstring_view raw) noexcept {
            const auto n = std::min(normalized.size(), raw.size());
            for (std::size_t i = 0; i < n; ++i) {
                const wchar_t rc = raw[i] == L'\\' ? L'/' : edf6ml::runtime::AsciiLower(raw[i]);
                if (normalized[i] < rc) return -1;
                if (normalized[i] > rc) return 1;
            }
            if (normalized.size() < raw.size()) return -1;
            if (normalized.size() > raw.size()) return 1;
            return 0;
        };
        auto it = std::lower_bound(snapshot->routes.begin(), snapshot->routes.end(), slot,
            [](const FileRoute& route, int query_slot) { return route.slot < query_slot; });
        for (; it != snapshot->routes.end() && it->slot == slot; ++it) {
            if (it->scope != scope) continue;
            const int cmp = compare_tail(it->tail, raw_tail);
            if (cmp == 0) return &it->target;
            if (cmp > 0) break;
        }
        return nullptr;
    }

    std::size_t Size() const noexcept {
        const auto* snapshot = snapshot_.load(std::memory_order_acquire);
        return snapshot ? snapshot->routes.size() : 0;
    }

private:
    std::unique_ptr<const FileRouteSnapshot> initial_;
    std::unique_ptr<const FileRouteSnapshot> published_;
    bool assigned_{};
    std::atomic<const FileRouteSnapshot*> snapshot_{nullptr};
};

class State {
public:
    State() noexcept { for(auto& x:managed_)x.store(false);for(auto& x:loaded_)x.store(false); }
    void AssignManaged(const std::array<bool,100>& m) noexcept { for(std::size_t i=0;i<100;++i){managed_[i].store(m[i],std::memory_order_release);loaded_[i].store(false,std::memory_order_release);} }
    void SetConfigless(bool present,bool active) noexcept { configless_present_.store(present,std::memory_order_release);configless_active_.store(active,std::memory_order_release); }
    void SetLoaded(int slot,bool value) noexcept { if(slot>=0&&slot<100)loaded_[std::size_t(slot)].store(value,std::memory_order_release); }
    bool Managed(int slot) const noexcept { return slot>=0&&slot<100&&managed_[std::size_t(slot)].load(std::memory_order_acquire); }
    bool AnyManaged() const noexcept { for(const auto& x:managed_)if(x.load(std::memory_order_acquire))return true;return false; }
    bool RedirectAllowed(int slot) const noexcept {
        if(!Managed(slot))return false;
        const bool present=configless_present_.load(std::memory_order_acquire);if(!present)return true;
        if(!configless_active_.load(std::memory_order_acquire))return false;
        return loaded_[std::size_t(slot)].load(std::memory_order_acquire);
    }
private:
    std::array<std::atomic<bool>,100> managed_{};
    std::array<std::atomic<bool>,100> loaded_{};
    std::atomic<bool> configless_present_{false};
    std::atomic<bool> configless_active_{false};
};

inline int ResolveScopeSlot(const State& state,int requested_slot,int active_slot) noexcept {
    return state.Managed(requested_slot)?requested_slot:active_slot;
}

inline bool RewriteAlias(edf6ml::runtime::EdfWString* s,const std::array<wchar_t,11>& prefix) noexcept {
    if(!s||s->size<=edf6ml::runtime::kCriPrefix.size()||s->capacity<s->size)return false;
    auto* text=edf6ml::runtime::WstrData(s);if(!text)return false;
    if(!edf6ml::runtime::SafeCriPath(std::wstring_view(text,s->size)))return false;
    static_assert(edf6ml::runtime::kCriPrefix.size()==10);std::wmemcpy(text,prefix.data(),10);return true;
}
}
