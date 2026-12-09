#pragma once
// HF18 OFFLINE-ONLY outbound transport snapshot model.
// Intentionally not included by active win32_runtime.cpp.
// It models copying only EOS values needed by SendPacket from the proven
// owner-observe native P2P-state chain, never retaining EDF's raw P2P-state ptr.

#include <array>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace edf6ml::sessionv3 {

struct SocketIdSnapshot {
    std::int32_t api_version = 0;
    std::array<char,33> name{}; // EOS_P2P_SOCKETID_SOCKETNAME_SIZE
};
static_assert(sizeof(SocketIdSnapshot)==40);

inline bool ValidSocketName(const SocketIdSnapshot& s) noexcept {
    if(s.api_version!=1 || s.name[0]=='\0') return false;
    bool nul=false;
    for(char c:s.name){
        if(c=='\0'){nul=true;break;}
        const bool ok=(c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||
                      c=='-'||c=='_'||c==' '||c=='+'||c=='='||c=='.';
        if(!ok) return false;
    }
    return nul;
}

struct OutboundSnapshot {
    std::uintptr_t p2p_handle = 0;
    std::uintptr_t local_user = 0;
    SocketIdSnapshot socket{};
    std::uint64_t room_epoch = 0;
    std::array<char,128> owner{};
    bool valid = false;
};

inline void Invalidate(OutboundSnapshot& s) noexcept { s=OutboundSnapshot{}; }

inline bool Capture(OutboundSnapshot& out,
                    std::uintptr_t p2p_handle,
                    std::uintptr_t local_user,
                    const SocketIdSnapshot& socket,
                    std::uint64_t room_epoch,
                    std::string_view owner) noexcept {
    Invalidate(out);
    if(!p2p_handle||!local_user||!room_epoch||owner.empty()||owner.size()>=out.owner.size()||!ValidSocketName(socket)) return false;
    out.p2p_handle=p2p_handle; out.local_user=local_user; out.socket=socket; out.room_epoch=room_epoch;
    std::memcpy(out.owner.data(),owner.data(),owner.size()); out.owner[owner.size()]='\0'; out.valid=true; return true;
}

inline bool CanUse(const OutboundSnapshot& s,std::uint64_t room_epoch,std::string_view owner) noexcept {
    if(!s.valid||!s.p2p_handle||!s.local_user||s.room_epoch!=room_epoch||owner.empty()) return false;
    const auto n=std::strlen(s.owner.data());
    return n==owner.size() && std::memcmp(s.owner.data(),owner.data(),n)==0 && ValidSocketName(s.socket);
}

} // namespace edf6ml::sessionv3
