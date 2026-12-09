#pragma once
// HF8 offline-only client UserSync pre-commit contract. NOT wired to native EDF6.
// This deliberately cannot unlock MissionStart: that requires a separate
// proven native host/roster admission seam. No replay of native UserSync.
#include "session_wire_v2.hpp"
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::admission::precommit {
enum class Route : unsigned char { Unresolved, E6MSMapped, LegacySameSlot };
enum class Effect : unsigned char { NativeVanilla, PublishLocal, Hold, Refuse };
enum class Fault : unsigned char {
    None, EarlyCustomUserSync, HostMismatch, RoomMismatch, StaleEpoch,
    SelectionMismatch, MissingPack, ContentMismatch, SchemaMismatch,
    UnverifiedLegacy, UnsupportedLegacySlot, Deadline, Closed
};
struct Result { Effect effect=Effect::Hold; int slot=-1; Fault fault=Fault::None; };

// A single room-scoped generation. The caller MUST obtain the authoritative
// owner PUID and room identity from native EOS, not an untrusted packet.
// A raw V1 E6MS message is intentionally NOT accepted as a V2 token.
class ClientTicket {
    std::string owner_, room_;
    std::uint64_t epoch_=0, max_epoch_=0, deadline_=0;
    int host_slot_=-1, local_slot_=-1;
    Route route_=Route::Unresolved;
    Fault terminal_=Fault::None;
    bool active_=false;

    static bool non_placeholder(std::string_view h) noexcept {
        if(!sessionrt::IsHex(h))return false;
        for(char c:h)if(c!='0')return true;
        return false;
    }
    static bool valid_room(std::string_view r) noexcept {return non_placeholder(r);}
    bool start(std::uint64_t epoch,std::string_view owner,std::string_view room,
               int hostSlot,int localSlot,Route route,
               std::uint64_t now,std::uint64_t timeoutMs) {
        if(active_ || terminal_!=Fault::None || !epoch || epoch<=max_epoch_ || owner.empty() ||
           !valid_room(room) || !sessionrt::ValidSlot(hostSlot) ||
           !sessionrt::ValidSlot(localSlot) || timeoutMs==0 ||
           now>UINT64_MAX-timeoutMs || route==Route::Unresolved)
            return false;
        max_epoch_=epoch;epoch_=epoch;owner_=std::string(owner);room_=std::string(room);
        host_slot_=hostSlot;local_slot_=localSlot;route_=route;
        deadline_=now+timeoutMs;active_=true;
        return true;
    }
public:
    // Accept exactly one unambiguous matching catalog item, independent of
    // local physical MPxx. No identity-only/zero digest bypass.
    bool arm_new(const sessionrt::v2::Message& hello,
                 std::string_view authenticated_sender,
                 std::string_view native_owner,
                 std::string_view native_room,
                 sessionrt::identity::AuthoredAdmissionPolicy policy,
                 const std::vector<sessionrt::Entry>& catalog,
                 std::uint64_t now,std::uint64_t timeoutMs) {
        if(!sessionrt::v2::Validate(hello) ||
           hello.type!=sessionrt::v2::Type::Hello ||
           authenticated_sender!=native_owner || native_owner.empty() ||
           !sessionrt::v2::SameSha(hello.room_sha256,native_room)||
           !non_placeholder(hello.content_sha256)||
           !non_placeholder(hello.schema_sha256))return false;
        const sessionrt::Entry* hit=nullptr;
        for(const auto& row:catalog){
            if(row.logical_key!=hello.logical_key)continue;
            if(hit)return false; // duplicate logical ID
            hit=&row;
        }
        if(!hit||!sessionrt::ValidSlot(hit->physical_slot) ||
           !sessionrt::identity::Compatible(hit->logical_key,hit->content_sha256,hit->schema_sha256,
                                            hello.logical_key,hello.content_sha256,hello.schema_sha256,
                                            policy))return false;
        return start(hello.generation,native_owner,native_room,hello.host_slot,
                     hit->physical_slot,Route::E6MSMapped,now,timeoutMs);
    }
    // The old MPPP lacks E6MS; caller must explicitly enable an unverified
    // same-physical-slot compatibility policy. Never infer legacy from timeout.
    bool arm_legacy(std::uint64_t epoch,std::string_view owner,std::string_view room,
                    int hostSlot,int localSlot,bool explicitConsent,
                    std::uint64_t now,std::uint64_t timeoutMs) {
        if(!explicitConsent || hostSlot!=localSlot)return false;
        return start(epoch,owner,room,hostSlot,localSlot,
                     Route::LegacySameSlot,now,timeoutMs);
    }
    // This is a *decision*, never a native pointer write. The native hook must
    // have a proven earlier start cancel path before this can be used live.
    Result on_user_sync(int incomingSlot,std::string_view owner,std::string_view room,
                        std::uint64_t now) noexcept {
        if(terminal_!=Fault::None)return {Effect::Refuse,-1,terminal_};
        // In a custom epoch, an intermediate vanilla number is not permission
        // to undo content selection or replace MP04 with MP00.
        if(incomingSlot>=0&&incomingSlot<3){
            if(active_)return {Effect::Hold,-1,Fault::None};
            return {Effect::NativeVanilla,incomingSlot,Fault::None};
        }
        if(!sessionrt::ValidSlot(incomingSlot))return {Effect::Refuse,-1,Fault::SelectionMismatch};
        if(!active_){terminal_=Fault::EarlyCustomUserSync;return {Effect::Refuse,-1,terminal_};}
        if(now>=deadline_){terminal_=Fault::Deadline;return {Effect::Refuse,-1,terminal_};}
        if(owner!=owner_){terminal_=Fault::HostMismatch;return {Effect::Refuse,-1,terminal_};}
        if(!sessionrt::v2::SameSha(room,room_)){
            terminal_=Fault::RoomMismatch;return {Effect::Refuse,-1,terminal_};
        }
        if(incomingSlot!=host_slot_){terminal_=Fault::SelectionMismatch;return {Effect::Refuse,-1,terminal_};}
        return {Effect::PublishLocal,local_slot_,Fault::None};
    }
    // A callback that observed room/selection/host migration invalidates the
    // epoch. The next attempt must be a new generation, never a stale MATCH.
    void invalidate()noexcept {active_=false;terminal_=Fault::Closed;}
    // Explicit native room teardown/recreation. Preserve max_epoch so a stale
    // message from an old room cannot rearm this same ticket instance.
    void room_reset()noexcept {
        active_=false;route_=Route::Unresolved;terminal_=Fault::None;
        owner_.clear();room_.clear();host_slot_=-1;local_slot_=-1;
    }
    Route route()const noexcept{return route_;}
    Fault terminal()const noexcept{return terminal_;}
    std::uint64_t generation()const noexcept{return epoch_;}
    int local_slot()const noexcept{return local_slot_;}
};
}
