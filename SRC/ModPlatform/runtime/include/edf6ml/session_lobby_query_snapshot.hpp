#pragma once
// HF19 stable-value room query snapshot. It deliberately stores no Room*,
// LobbyDetails* or remote ProductUserId handles. A fresh LobbyDetails handle is
// copied for each authoritative roster query and released before return.
#include "session_native_roster.hpp"
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

namespace edf6ml::sessionv3 {
struct LobbyQuerySnapshot {
    std::uintptr_t lobby_interface=0;
    std::uintptr_t local_user=0;
    std::uint64_t room_epoch=0;
    std::array<char,128> lobby_id{};
    std::array<char,128> owner{};
    bool valid=false;
};
inline void Invalidate(LobbyQuerySnapshot& s) noexcept {s=LobbyQuerySnapshot{};}
inline bool Capture(LobbyQuerySnapshot& out,std::uintptr_t lobbyInterface,std::uintptr_t localUser,
                    std::uint64_t roomEpoch,std::string_view lobbyId,std::string_view owner) noexcept {
    Invalidate(out);
    if(!lobbyInterface||!localUser||!roomEpoch||lobbyId.empty()||owner.empty()||
       lobbyId.size()>=out.lobby_id.size()||owner.size()>=out.owner.size())return false;
    std::memcpy(out.lobby_id.data(),lobbyId.data(),lobbyId.size());out.lobby_id[lobbyId.size()]='\0';
    std::memcpy(out.owner.data(),owner.data(),owner.size());out.owner[owner.size()]='\0';
    out.lobby_interface=lobbyInterface;out.local_user=localUser;out.room_epoch=roomEpoch;out.valid=true;return true;
}
inline bool CanUse(const LobbyQuerySnapshot& s,std::uint64_t epoch,std::string_view owner) noexcept {
    return s.valid&&s.lobby_interface&&s.local_user&&s.room_epoch==epoch&&owner==s.owner.data()&&s.lobby_id[0];
}

struct QueryApi {
    using CopyFn=bool(*)(std::uintptr_t lobbyInterface,std::uintptr_t localUser,const char* lobbyId,void** outDetails);
    using CountFn=std::uint32_t(*)(void* details);
    using MemberFn=void*(*)(void* details,std::uint32_t index);
    using OwnerFn=void*(*)(void* details);
    using ToTextFn=bool(*)(void* puid,std::string& out);
    using ReleaseFn=void(*)(void* details);
    CopyFn copy=nullptr;CountFn count=nullptr;MemberFn member=nullptr;OwnerFn owner=nullptr;ToTextFn to_text=nullptr;ReleaseFn release=nullptr;
};

inline admission::nativeroster::Snapshot FreshRoster(const LobbyQuerySnapshot& snap,const QueryApi& api,
                                                       std::uint64_t epoch,std::string_view expectedOwner,
                                                       std::uint32_t maxMembers=8) {
    admission::nativeroster::Snapshot out;
    if(!CanUse(snap,epoch,expectedOwner)||!api.copy||!api.count||!api.member||!api.owner||!api.to_text||!api.release)
        return out;
    void* details=nullptr;
    if(!api.copy(snap.lobby_interface,snap.local_user,snap.lobby_id.data(),&details)||!details){out.status=admission::nativeroster::Status::MissingLobby;return out;}
    admission::nativeroster::Api a{api.count,api.member,api.owner,api.to_text};
    out=admission::nativeroster::Capture(a,details,maxMembers);
    api.release(details);
    if(out.ok()&&out.owner!=expectedOwner){out.status=admission::nativeroster::Status::MissingOwner;out.members.clear();}
    return out;
}
} // namespace edf6ml::sessionv3
