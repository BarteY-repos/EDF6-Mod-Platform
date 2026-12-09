#pragma once
// HF17 offline-only old-host -> new-client compatibility. This is deliberately
// unverified legacy behavior, but it is explicit and attempt-scoped: a named
// host PUID is authorized by the user; timeout/silence never creates a grant.
// The first native custom UserSync is handled in-place (no replay) only when the
// exact same physical slot exists in the local generated session catalog.
#include "session_runtime.hpp"
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::admission::legacy {
enum class ClientEffect : unsigned char { NativeVanilla, PublishSameSlot, Refuse };
enum class ClientFault : unsigned char { None, NoGrant, OwnerMismatch, RoomMismatch, GenerationMismatch,
    InvalidSlot, MissingLocalSlot, AmbiguousLocalSlot, SlotChanged, InvalidLocalIdentity, Closed };
struct ClientResult {ClientEffect effect=ClientEffect::Refuse;int slot=-1;ClientFault fault=ClientFault::NoGrant;};
class OldHostClientGrant {
    std::uint64_t generation_=0;std::string host_,room_;int bound_slot_=-1;bool active_=false,closed_=false;
public:
    bool begin(std::uint64_t generation,std::string namedHostPuid,std::string room,bool explicitUserConsent){
        if(active_||closed_||!explicitUserConsent||!generation||namedHostPuid.empty()||!sessionrt::RealDigest(room))return false;
        generation_=generation;host_=std::move(namedHostPuid);room_=std::move(room);active_=true;return true;
    }
    ClientResult on_user_sync(std::uint64_t generation,std::string_view authenticatedHost,std::string_view room,
                              int incomingSlot,const std::vector<sessionrt::Entry>& localCatalog) noexcept {
        if(closed_)return {ClientEffect::Refuse,-1,ClientFault::Closed};
        if(incomingSlot>=0&&incomingSlot<3)return {ClientEffect::NativeVanilla,incomingSlot,ClientFault::None};
        if(!active_)return {ClientEffect::Refuse,-1,ClientFault::NoGrant};
        if(generation!=generation_)return {ClientEffect::Refuse,-1,ClientFault::GenerationMismatch};
        if(authenticatedHost!=host_)return {ClientEffect::Refuse,-1,ClientFault::OwnerMismatch};
        if(!sessionrt::SameDigest(room,room_))return {ClientEffect::Refuse,-1,ClientFault::RoomMismatch};
        if(!sessionrt::ValidSlot(incomingSlot))return {ClientEffect::Refuse,-1,ClientFault::InvalidSlot};
        if(bound_slot_!=-1&&incomingSlot!=bound_slot_){closed_=true;return {ClientEffect::Refuse,-1,ClientFault::SlotChanged};}
        const sessionrt::Entry* hit=nullptr;
        for(const auto& e:localCatalog)if(e.physical_slot==incomingSlot){
            if(hit){closed_=true;return {ClientEffect::Refuse,-1,ClientFault::AmbiguousLocalSlot};}
            hit=&e;
        }
        if(!hit)return {ClientEffect::Refuse,-1,ClientFault::MissingLocalSlot};
        if(!sessionrt::ValidKey(hit->logical_key)||!sessionrt::RealDigest(hit->content_sha256)||!sessionrt::RealDigest(hit->schema_sha256))
            return {ClientEffect::Refuse,-1,ClientFault::InvalidLocalIdentity};
        bound_slot_=incomingSlot;return {ClientEffect::PublishSameSlot,incomingSlot,ClientFault::None};
    }
    void close()noexcept{active_=false;closed_=true;}
    int bound_slot()const noexcept{return bound_slot_;}
};
} // namespace edf6ml::admission::legacy
