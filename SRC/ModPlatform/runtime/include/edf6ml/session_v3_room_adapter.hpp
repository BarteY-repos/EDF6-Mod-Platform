#pragma once
// HF20 native-layout value capture for the proven EDF6 Room/service seam.
// This header does not retain Room*, manager*, P2P-state*, LobbyDetails*, or
// remote ProductUserId handles. It copies only stable values consumed by HF19.
// Canonical EDF6 layout authority (SHA256 0d509239...d0916):
//   Room+0x20 lobby interface, +0x60 LocalUserId, +0x68 MSVC std::string LobbyId,
//   +0xC0 manager; manager+0x1868 P2P-state; P2P +0x18 handle, +0x20 SocketId,
//   +0x138 LocalUserId.
#include "session_lobby_query_snapshot.hpp"
#include "session_outbound_snapshot.hpp"
#include "sha256_tiny.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

namespace edf6ml::sessionv3::roomadapter {

constexpr std::size_t kRoomLobbyInterface = 0x20;
constexpr std::size_t kRoomLocalUser      = 0x60;
constexpr std::size_t kRoomLobbyId        = 0x68;
constexpr std::size_t kRoomManager        = 0xC0;
constexpr std::size_t kManagerP2pState    = 0x1868;
constexpr std::size_t kP2pHandle          = 0x18;
constexpr std::size_t kP2pSocket          = 0x20;
constexpr std::size_t kP2pLocalUser       = 0x138;

struct StableValues {
    LobbyQuerySnapshot lobby_query{};
    OutboundSnapshot outbound{};
    std::array<char,128> lobby_id{};
    std::array<char,65> room_sha256{};
    bool valid=false;
};

inline void Invalidate(StableValues& v) noexcept { v=StableValues{}; }

inline std::uintptr_t ReadPtr(const void* base,std::size_t off) noexcept {
    std::uintptr_t out=0;
    if(!base) return 0;
    std::memcpy(&out,static_cast<const std::uint8_t*>(base)+off,sizeof(out));
    return out;
}
inline std::size_t ReadSize(const void* base,std::size_t off) noexcept {
    std::size_t out=0;
    if(!base) return 0;
    std::memcpy(&out,static_cast<const std::uint8_t*>(base)+off,sizeof(out));
    return out;
}

// MSVC x64 release std::string layout used by the canonical EDF6 build:
// storage/pointer @ +0, size @ +0x10, capacity @ +0x18, 16-byte SSO buffer.
inline bool CopyMsvcString(const void* object,std::array<char,128>& out) noexcept {
    out.fill('\0');
    if(!object) return false;
    const auto size=ReadSize(object,0x10);
    const auto cap=ReadSize(object,0x18);
    if(size==0 || size>=out.size() || cap<size) return false;
    const char* src=nullptr;
    if(cap<16){
        if(size>15) return false;
        src=static_cast<const char*>(object);
    } else {
        const auto p=ReadPtr(object,0);
        if(!p) return false;
        src=reinterpret_cast<const char*>(p);
    }
    for(std::size_t i=0;i<size;++i){
        const unsigned char c=static_cast<unsigned char>(src[i]);
        // EOS lobby identifiers observed by EDF are text. Reject embedded NUL,
        // controls, and non-ASCII bytes rather than serializing ambiguous IDs.
        if(c<0x20 || c>0x7e) return false;
        out[i]=char(c);
    }
    out[size]='\0';
    return true;
}


inline std::array<char,65> DigestLobbyId(std::string_view id) noexcept {
    static constexpr char h[]="0123456789abcdef";
    std::array<char,65> out{};
    if(id.empty()) return out;
    const auto d=mppp::sha256tiny::bytes(id.data(),id.size());
    for(std::size_t i=0;i<d.size();++i){out[i*2]=h[d[i]>>4];out[i*2+1]=h[d[i]&15];}
    out[64]='\0';return out;
}

inline bool CaptureFromRoom(StableValues& out,const void* room,
                            std::uint64_t roomEpoch,std::string_view owner) noexcept {
    Invalidate(out);
    if(!room || !roomEpoch || owner.empty()) return false;

    const auto* b=static_cast<const std::uint8_t*>(room);
    const auto lobby=ReadPtr(room,kRoomLobbyInterface);
    const auto lobbyLocal=ReadPtr(room,kRoomLocalUser);
    std::array<char,128> lobbyId{};
    if(!lobby || !lobbyLocal || !CopyMsvcString(b+kRoomLobbyId,lobbyId)) return false;

    const auto manager=ReadPtr(room,kRoomManager);
    if(!manager) return false;
    const auto p2pState=ReadPtr(reinterpret_cast<const void*>(manager),kManagerP2pState);
    if(!p2pState) return false;
    const auto p2pHandle=ReadPtr(reinterpret_cast<const void*>(p2pState),kP2pHandle);
    const auto p2pLocal=ReadPtr(reinterpret_cast<const void*>(p2pState),kP2pLocalUser);
    if(!p2pHandle || !p2pLocal || p2pLocal!=lobbyLocal) return false;

    SocketIdSnapshot socket{};
    std::memcpy(&socket,reinterpret_cast<const std::uint8_t*>(p2pState)+kP2pSocket,sizeof(socket));
    if(!Capture(out.lobby_query,lobby,lobbyLocal,roomEpoch,lobbyId.data(),owner)) return false;
    if(!Capture(out.outbound,p2pHandle,p2pLocal,socket,roomEpoch,owner)){
        Invalidate(out);return false;
    }
    out.lobby_id=lobbyId;
    out.room_sha256=DigestLobbyId(lobbyId.data());
    if(out.room_sha256[0]=='\0'){Invalidate(out);return false;}
    out.valid=true;
    return true;
}

} // namespace edf6ml::sessionv3::roomadapter
