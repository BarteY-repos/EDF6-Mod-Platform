#pragma once
#include "session_v3_eos_abi.hpp"
#include "session_outbound_snapshot.hpp"
#include "session_runtime.hpp"
#include <cstdint>
#include <limits>
#include <string>
#include <vector>
namespace edf6ml::sessionv3::eosadapter {
struct Functions {
    eosabi::CopyLobbyDetailsFn copy=nullptr;eosabi::GetMemberCountFn count=nullptr;eosabi::GetMemberByIndexFn member=nullptr;eosabi::GetLobbyOwnerFn owner=nullptr;eosabi::ReleaseLobbyDetailsFn release=nullptr;
    eosabi::ProductUserIdFromStringFn from_string=nullptr;eosabi::ProductUserIdIsValidFn is_valid=nullptr;eosabi::ProductUserIdToStringFn to_string=nullptr;
    eosabi::P2pSendFn send=nullptr;eosabi::P2pAcceptFn accept=nullptr;
};
inline bool CopyDetails(const Functions& f,std::uintptr_t lobby,std::uintptr_t local,const char* id,void** out) noexcept {
    if(out) *out=nullptr;
    if(!f.copy||!lobby||!local||!id||!*id||!out)return false;
    eosabi::LobbyCopyDetailsOptions o{};o.LobbyId=id;o.LocalUserId=reinterpret_cast<void*>(local);
    return f.copy(reinterpret_cast<void*>(lobby),&o,out)==eosabi::kSuccess&&*out;
}
inline std::uint32_t Count(const Functions& f,void* d) noexcept {eosabi::LobbyDetailsCountOptions o{};return f.count&&d?f.count(d,&o):0;}
inline void* Member(const Functions& f,void*d,std::uint32_t i) noexcept {eosabi::LobbyDetailsMemberOptions o{};o.MemberIndex=i;return f.member&&d?f.member(d,&o):nullptr;}
inline void* Owner(const Functions& f,void*d) noexcept {eosabi::LobbyDetailsOwnerOptions o{};return f.owner&&d?f.owner(d,&o):nullptr;}
inline void Release(const Functions& f,void*d) noexcept {if(f.release&&d)f.release(d);}
inline bool ToText(const Functions& f,void*p,std::string& out) {
    out.clear();if(!f.to_string||!p)return false;char buf[128]{};std::int32_t n=sizeof(buf);
    if(f.to_string(p,buf,&n)!=eosabi::kSuccess||!buf[0])return false;
    out=buf;return out.size()<sizeof(buf);
}
inline std::uintptr_t Resolve(const Functions& f,const char* text) noexcept {
    if(!f.from_string||!f.is_valid||!text||!*text)return 0;
    void* p=f.from_string(text);return p&&f.is_valid(p)?reinterpret_cast<std::uintptr_t>(p):0;
}
inline bool Accept(const Functions& f,const OutboundSnapshot& snap,std::uintptr_t remote) noexcept {
    if(!f.accept||!snap.valid||!snap.p2p_handle||!snap.local_user||!remote||!ValidSocketName(snap.socket))return false;
    eosabi::P2pAcceptOptions a{};a.LocalUserId=reinterpret_cast<void*>(snap.local_user);a.RemoteUserId=reinterpret_cast<void*>(remote);a.SocketId=&snap.socket;
    return f.accept(reinterpret_cast<void*>(snap.p2p_handle),&a)==eosabi::kSuccess;
}
inline bool Send(const Functions& f,const OutboundSnapshot& snap,std::uintptr_t remote,const std::vector<std::uint8_t>& frame) noexcept {
    if(!f.send||!snap.valid||!remote||frame.empty()||frame.size()>std::numeric_limits<std::uint32_t>::max()||!ValidSocketName(snap.socket))return false;
    // HF5.39 transport bootstrap: explicitly accept/request the peer before the
    // first custom packet and allow EOS to queue that reliable packet while the
    // bilateral P2P connection is being established. EDF6's own EOS postmortem
    // notes that packets may be lost before both peers have accepted.
    if(f.accept)(void)Accept(f,snap,remote);
    eosabi::P2pSendOptions o{};o.LocalUserId=reinterpret_cast<void*>(snap.local_user);o.RemoteUserId=reinterpret_cast<void*>(remote);o.SocketId=&snap.socket;o.Channel=sessionrt::kChannel;o.DataLengthBytes=static_cast<std::uint32_t>(frame.size());o.Data=frame.data();o.bAllowDelayedDelivery=1;
    int r=f.send(reinterpret_cast<void*>(snap.p2p_handle),&o);if(r==eosabi::kSuccess)return true;
    if(r==eosabi::kNoConnection&&f.accept){
        (void)Accept(f,snap,remote);
        // One bounded retry only. Further retries remain owned by the existing
        // V3 ReadyWait/attempt lifecycle; never spin or weaken fail-closed.
        r=f.send(reinterpret_cast<void*>(snap.p2p_handle),&o);
        if(r==eosabi::kSuccess)return true;
    }
    return false;
}
} // namespace edf6ml::sessionv3::eosadapter
