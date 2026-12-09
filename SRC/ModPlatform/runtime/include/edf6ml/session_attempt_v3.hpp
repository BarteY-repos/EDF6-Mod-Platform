#pragma once
// HF17 offline-only client/host ordering model. Its central invariant is:
// HOST START PERMIT exists only after every E6MS client has prepared its local
// route and emitted an authenticated reply. Therefore first custom UserSync is
// ordered after client preparation; native UserSync is never replayed.
#include "session_admission.hpp"
#include "session_legacy_authorization.hpp"
#include "session_source_bridge_admission.hpp"
#include "session_wire_v3.hpp"
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::admission::v3model {
enum class ClientState : unsigned char { Empty, PreparedDirect, PreparedBridge, ReplyBuilt, ReplySent, Closed, Refused };
enum class PublishEffect : unsigned char { NativeVanilla, PublishLocal, Hold, Refuse };
enum class Fault : unsigned char { None, EarlyCustomUserSync, InvalidHello, MissingContent, AmbiguousContent,
    IdentityMismatch, BridgeMismatch, OwnerMismatch, RoomMismatch, SelectionMismatch, Deadline, Closed };
struct PublishResult {PublishEffect effect=PublishEffect::Hold;int slot=-1;Fault fault=Fault::None;};

class ClientAttempt {
    ClientState state_=ClientState::Empty;Fault terminal_=Fault::None;
    std::string owner_,room_;std::uint64_t generation_=0,deadline_=0;
    // Anti-replay is scoped to the authenticated host+room. Different rooms or
    // hosts may legitimately use an unrelated generation sequence.
    std::string last_owner_,last_room_;std::uint64_t last_generation_=0;
    int last_vanilla_slot_=-1;bool last_was_vanilla_=false;
    int host_slot_=-1,local_slot_=-1;sessionrt::v3::Message hello_{};
    bool bridged_=false;
    sessionrt::Status refusal_status_=sessionrt::Status::InvalidMessage;
    static bool valid_time(std::uint64_t now,std::uint64_t timeout) noexcept {return timeout&&now<=UINT64_MAX-timeout;}
    static bool same_hello(const sessionrt::v3::Message& a,const sessionrt::v3::Message& b) noexcept {
        return a.type==sessionrt::v3::Type::Hello&&b.type==sessionrt::v3::Type::Hello&&
               a.generation==b.generation&&a.host_slot==b.host_slot&&a.local_slot==b.local_slot&&
               a.status==b.status&&a.proof==b.proof&&a.policy==b.policy&&
               sessionrt::SameDigest(a.room_sha256,b.room_sha256)&&a.logical_key==b.logical_key&&
               a.source_alias==b.source_alias&&sessionrt::SameDigest(a.content_sha256,b.content_sha256)&&
               sessionrt::SameDigest(a.schema_sha256,b.schema_sha256);
    }
public:
    bool prepare(const sessionrt::v3::Message& hello,std::string_view authenticatedSender,
                 std::string_view nativeOwner,std::string_view nativeRoom,
                 const std::vector<sessionrt::Entry>& catalog,
                 std::uint64_t now,std::uint64_t timeoutMs,bool* invalidateMapping=nullptr) {
        if(invalidateMapping)*invalidateMapping=false;
        if(!valid_time(now,timeoutMs)||!sessionrt::v3::Validate(hello)||hello.type!=sessionrt::v3::Type::Hello||
           authenticatedSender!=nativeOwner||nativeOwner.empty()||
           !sessionrt::SameDigest(hello.room_sha256,nativeRoom)){
            return false;
        }
        const bool sameContext=nativeOwner==last_owner_&&sessionrt::SameDigest(nativeRoom,last_room_);
        if(sameContext&&hello.generation==last_generation_){
            // Reliable transport/bootstrap may legitimately redeliver an exact HELLO
            // while the host is waiting for its reply. Treat that transcript as
            // idempotent: resend the same reply/refusal without destroying an
            // already-prepared client mapping. Any same-generation mutation remains
            // a hard replay/refusal.
            if(same_hello(hello,hello_)&&(state_==ClientState::ReplyBuilt||state_==ClientState::ReplySent||state_==ClientState::Refused))
                return state_!=ClientState::Refused;
            if(invalidateMapping)*invalidateMapping=true;
            terminal_=Fault::InvalidHello;state_=ClientState::Refused;return false;
        }
        if(sameContext&&hello.generation<last_generation_){
            return false;
        }
        // A newer authenticated owner+room generation explicitly supersedes any
        // transient state from the previous attempt (ReplySent or Refused). This
        // is the client-side same-room rearm signal; no guessed return-to-lobby
        // hook is required. Same/older generations remain anti-replay above.
        if(invalidateMapping)*invalidateMapping=true;
        state_=ClientState::Empty;terminal_=Fault::None;refusal_status_=sessionrt::Status::InvalidMessage;bridged_=false;
        owner_.clear();room_.clear();generation_=0;deadline_=0;host_slot_=local_slot_=-1;hello_={};
        // From here on the HELLO is authenticated and room-bound, so a content
        // refusal may be safely returned to the host instead of timing out.
        hello_=hello;
        // An authenticated, room-bound generation is consumed even if local
        // content resolution refuses it. Otherwise a rejected transcript could
        // be replayed after an explicit attempt reset.
        last_owner_=std::string(nativeOwner);last_room_=std::string(nativeRoom);last_generation_=hello.generation;last_was_vanilla_=false;last_vanilla_slot_=-1;
        const sessionrt::Entry* hit=nullptr;
        for(const auto& e:catalog)if(e.logical_key==hello.logical_key){
            if(hit){terminal_=Fault::AmbiguousContent;refusal_status_=sessionrt::Status::AmbiguousIdentity;state_=ClientState::Refused;return false;}
            hit=&e;
        }
        if(hit&&sessionrt::ValidSlot(hit->physical_slot)&&
           sessionrt::identity::Compatible(hit->logical_key,hit->content_sha256,hit->schema_sha256,
                                           hello.logical_key,hello.content_sha256,hello.schema_sha256,hello.policy)){
            state_=ClientState::PreparedDirect;local_slot_=hit->physical_slot;
        } else if(!hit&&!hello.source_alias.empty()) {
            // The verified certificate belongs to the host. A pure-loose client
            // needs only its content-addressed SESSION_CONTENT catalog; requiring
            // a local certificate would defeat bundle->loose interoperability.
            sessionrt::sourcebridge::Alias advertised{hello.logical_key,hello.source_alias,hello.content_sha256,-1,
                                                       sessionrt::sourcebridge::State::CertificateOnly};
            auto resolved=sessionrt::sourcebridge::ResolveAdvertised(advertised,hello.schema_sha256,catalog);
            if(resolved.status!=sessionrt::Status::Match){terminal_=Fault::BridgeMismatch;refusal_status_=resolved.status;state_=ClientState::Refused;return false;}
            state_=ClientState::PreparedBridge;local_slot_=resolved.local_slot;bridged_=true;
        } else {
            terminal_=hit?Fault::IdentityMismatch:Fault::MissingContent;
            if(!hit)refusal_status_=sessionrt::Status::MissingContent;
            else if(!sessionrt::SameDigest(hit->schema_sha256,hello.schema_sha256))refusal_status_=sessionrt::Status::SchemaMismatch;
            else refusal_status_=sessionrt::Status::HashMismatch;
            state_=ClientState::Refused;return false;
        }
        generation_=hello.generation;owner_=std::string(nativeOwner);room_=std::string(nativeRoom);
        host_slot_=hello.host_slot;deadline_=now+timeoutMs;return true;
    }
    bool make_reply(sessionrt::v3::Message& out) noexcept {
        const bool alreadySent=state_==ClientState::ReplySent;
        if(state_!=ClientState::PreparedDirect&&state_!=ClientState::PreparedBridge&&
           state_!=ClientState::ReplyBuilt&&!alreadySent)return false;
        out=hello_;out.type=sessionrt::v3::Type::Reply;out.local_slot=local_slot_;out.status=sessionrt::Status::Match;
        out.proof=bridged_?sessionrt::v3::Proof::SourceBridge:sessionrt::v3::Proof::DirectIdentity;
        if(!sessionrt::v3::Validate(out))return false;
        if(!alreadySent)state_=ClientState::ReplyBuilt;
        return true;
    }
    bool confirm_reply_sent(const sessionrt::v3::Message& reply) noexcept {
        if((state_!=ClientState::ReplyBuilt&&state_!=ClientState::ReplySent)||!sessionrt::v3::ReplyMatchesHello(hello_,reply)||
           reply.local_slot!=local_slot_) return false;
        state_=ClientState::ReplySent;return true;
    }
    bool make_refusal(sessionrt::v3::Message& out) const noexcept {
        if(state_!=ClientState::Refused||refusal_status_==sessionrt::Status::InvalidMessage||hello_.generation==0)return false;
        out=hello_;out.type=sessionrt::v3::Type::Reply;out.status=refusal_status_;out.proof=sessionrt::v3::Proof::None;out.local_slot=-1;
        return sessionrt::v3::Validate(out);
    }
    bool accept_vanilla_reset(const sessionrt::v3::Message& reset,std::string_view authenticatedSender,
                              std::string_view nativeOwner,std::string_view nativeRoom) noexcept {
        if(!sessionrt::v3::Validate(reset)||reset.type!=sessionrt::v3::Type::VanillaReset||
           authenticatedSender!=nativeOwner||nativeOwner.empty()||!sessionrt::SameDigest(reset.room_sha256,nativeRoom))return false;
        if(nativeOwner==last_owner_&&sessionrt::SameDigest(nativeRoom,last_room_)){
            if(reset.generation<last_generation_)return false;
            if(reset.generation==last_generation_)return last_was_vanilla_&&reset.host_slot==last_vanilla_slot_;
        }
        state_=ClientState::Empty;terminal_=Fault::None;refusal_status_=sessionrt::Status::InvalidMessage;
        owner_.clear();room_.clear();generation_=0;deadline_=0;host_slot_=local_slot_=-1;hello_={};
        last_owner_=std::string(nativeOwner);last_room_=std::string(nativeRoom);last_generation_=reset.generation;
        last_was_vanilla_=true;last_vanilla_slot_=reset.host_slot;return true;
    }
    bool make_vanilla_ack(const sessionrt::v3::Message& reset,sessionrt::v3::Message& out) const noexcept {
        if(!last_was_vanilla_||reset.generation!=last_generation_||reset.host_slot!=last_vanilla_slot_||
           !sessionrt::v3::Validate(reset)||reset.type!=sessionrt::v3::Type::VanillaReset)return false;
        out=reset;out.type=sessionrt::v3::Type::VanillaAck;return sessionrt::v3::Validate(out);
    }
    PublishResult on_user_sync(int incomingSlot,std::string_view owner,std::string_view room,std::uint64_t now) noexcept {
        if(terminal_!=Fault::None)return {PublishEffect::Refuse,-1,terminal_};
        if(incomingSlot>=0&&incomingSlot<3){
            if(state_==ClientState::Empty)return {PublishEffect::NativeVanilla,incomingSlot,Fault::None};
            return {PublishEffect::Hold,-1,Fault::None};
        }
        if(!sessionrt::ValidSlot(incomingSlot))return {PublishEffect::Refuse,-1,Fault::SelectionMismatch};
        // Under the HF17 barrier a host cannot possess a start permit until a
        // new client sent its reply. Thus this branch is an ordering violation,
        // not a condition to repair by replaying UserSync later.
        if(state_!=ClientState::ReplySent){terminal_=Fault::EarlyCustomUserSync;state_=ClientState::Refused;return {PublishEffect::Refuse,-1,terminal_};}
        if(now>=deadline_){terminal_=Fault::Deadline;state_=ClientState::Refused;return {PublishEffect::Refuse,-1,terminal_};}
        if(owner!=owner_){terminal_=Fault::OwnerMismatch;state_=ClientState::Refused;return {PublishEffect::Refuse,-1,terminal_};}
        if(!sessionrt::SameDigest(room,room_)){terminal_=Fault::RoomMismatch;state_=ClientState::Refused;return {PublishEffect::Refuse,-1,terminal_};}
        if(incomingSlot!=host_slot_){terminal_=Fault::SelectionMismatch;state_=ClientState::Refused;return {PublishEffect::Refuse,-1,terminal_};}
        return {PublishEffect::PublishLocal,local_slot_,Fault::None};
    }
    void room_reset() noexcept {state_=ClientState::Empty;terminal_=Fault::None;refusal_status_=sessionrt::Status::InvalidMessage;owner_.clear();room_.clear();generation_=0;deadline_=0;host_slot_=local_slot_=-1;hello_={};}
    ClientState state()const noexcept{return state_;}std::uint64_t generation()const noexcept{return generation_;}int local_slot()const noexcept{return local_slot_;}
};

struct StartPermit {
    bool valid=false;std::uint64_t generation=0;int host_slot=-1;
    std::string owner,room_sha256,logical_key,content_sha256,schema_sha256;
};
class HostBarrier {
    Coordinator gate_;sessionrt::v3::Message hello_{};std::string owner_;bool armed_=false,claimed_=false;
public:
    bool begin(std::uint64_t generation,std::string owner,std::string roomSha,Selection selection,
               std::string sourceAlias,const std::vector<sessionrt::sourcebridge::Alias>& verifiedHostAliases,
               sessionrt::identity::AuthoredAdmissionPolicy policy,
               const std::vector<std::string>& fullNativeRoster,
               std::uint64_t now,std::uint64_t timeoutMs){
        if(armed_||!sessionrt::RealDigest(roomSha))return false;
        if(!sourceAlias.empty()){
            const auto* cert=sessionrt::sourcebridge::FindAdvertisable(verifiedHostAliases,selection.logical_key,selection.content_sha256);
            if(!cert||cert->source_key!=sourceAlias)return false;
        }
        sessionrt::v3::Message h;h.type=sessionrt::v3::Type::Hello;h.generation=generation;h.host_slot=selection.host_slot;
        h.room_sha256=std::move(roomSha);h.logical_key=selection.logical_key;h.content_sha256=selection.content_sha256;
        h.schema_sha256=selection.schema_sha256;h.source_alias=std::move(sourceAlias);h.policy=policy;
        if(!sessionrt::v3::Validate(h)||!gate_.begin_full_roster(generation,owner,selection,policy,fullNativeRoster,now,timeoutMs))return false;
        hello_=std::move(h);owner_=std::move(owner);armed_=true;claimed_=false;return true;
    }
    const sessionrt::v3::Message& hello()const noexcept{return hello_;}
    bool receive(std::string_view sender,const sessionrt::v3::Message& reply) noexcept {
        if(!armed_||claimed_||!sessionrt::v3::ReplyMatchesHello(hello_,reply))return false;
        Selection responded{reply.host_slot,reply.logical_key,reply.content_sha256,reply.schema_sha256};
        // For a verified Source Bridge reply, the host-authored logical identity
        // remains the attempt selection. The authenticated proof route was
        // already transcript-bound by ReplyMatchesHello.
        return gate_.verified_reply(hello_.generation,sender,responded,reply.local_slot,true);
    }
    bool receive_refusal(std::string_view sender,const sessionrt::v3::Message& reply) noexcept {
        return armed_&&!claimed_&&sessionrt::v3::RefusalMatchesHello(hello_,reply)&&
               gate_.refuse(hello_.generation,sender);
    }
    bool explicit_legacy(std::string_view sender,int slot,const legacy::Authorization& authorization) noexcept {
        if(hello_.policy==sessionrt::identity::AuthoredAdmissionPolicy::StrictByteEquality&&
           !sessionrt::identity::IsLegacyLoose(hello_.logical_key))return false;
        return armed_&&!claimed_&&authorization.allows(hello_.generation,sender,owner_,hello_.room_sha256,slot)&&
               gate_.legacy_peer(hello_.generation,sender,slot,true);
    }
    Decision inspect(std::uint64_t now) noexcept{return gate_.inspect(now);}
    StartPermit claim(std::string_view freshOwner,std::string_view freshRoom,const Selection& freshSelection,
                      const std::vector<std::string>& freshFullRoster,std::uint64_t now) noexcept {
        StartPermit p;if(!armed_||claimed_)return p;
        if(freshOwner!=owner_||!sessionrt::SameDigest(freshRoom,hello_.room_sha256))return p;
        auto d=gate_.claim_start(hello_.generation,freshOwner,freshSelection,freshFullRoster,now);
        if(d.state!=State::ReadyVerified&&d.state!=State::ReadyLegacyCompatibility)return p;
        claimed_=true;p.valid=true;p.generation=hello_.generation;p.host_slot=hello_.host_slot;p.owner=owner_;
        p.room_sha256=hello_.room_sha256;p.logical_key=hello_.logical_key;p.content_sha256=hello_.content_sha256;p.schema_sha256=hello_.schema_sha256;
        return p;
    }
    bool claimed()const noexcept{return claimed_;}
    void reset() noexcept { gate_.close(); hello_={}; owner_.clear(); armed_=false; claimed_=false; }
};
} // namespace edf6ml::admission::v3model
