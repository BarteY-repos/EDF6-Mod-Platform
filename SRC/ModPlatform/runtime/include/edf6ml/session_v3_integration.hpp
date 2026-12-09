#pragma once
// HF22 V3 integration controller. Platform/native adapters provide fresh EOS
// room snapshots and transport; this controller owns only logical attempt state.
// It never caches EDF Room*, LobbyDetails*, or peer PUID handles.
#include "session_attempt_v3.hpp"
#include "session_readywait_seam.hpp"
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::admission::v3integration {

enum class EnsureEffect : unsigned char { Noop, Broadcast, Refused };
enum class ReadyEffect : unsigned char { NativeVanilla, NeedBroadcast, Waiting, Allow, Deny };

struct BroadcastPlan {
    EnsureEffect effect = EnsureEffect::Noop;
    sessionrt::v3::Message hello{};
    std::vector<std::string> peers; // owner excluded
};
struct VanillaPlan {
    EnsureEffect effect = EnsureEffect::Noop;
    sessionrt::v3::Message reset{};
    std::vector<std::string> peers; // only peers still needing ACK
};
struct ReadyResult {
    ReadyEffect effect = ReadyEffect::Deny;
    Decision barrier{};
    readywaitmodel::Fault fault = readywaitmodel::Fault::None;
};
struct ClientReplyPlan {
    bool prepared = false;
    bool refusal = false;
    bool invalidate_mapping = false;
    int local_slot = -1;
    sessionrt::v3::Message reply{};
};
struct ClientVanillaPlan {
    bool accepted=false;
    int vanilla_slot=-1;
    sessionrt::v3::Message ack{};
};

inline bool SameSelection(const Selection& a,const Selection& b) noexcept {
    return a.host_slot==b.host_slot && a.logical_key==b.logical_key &&
           sessionrt::SameDigest(a.content_sha256,b.content_sha256) &&
           sessionrt::SameDigest(a.schema_sha256,b.schema_sha256);
}
inline bool SameRosterMembers(const std::vector<std::string>& a,const std::vector<std::string>& b) noexcept {
    if(a.size()!=b.size()) return false;
    for(const auto& x:a){ unsigned n=0; for(const auto& y:b) if(x==y) ++n; if(n!=1) return false; }
    for(const auto& y:b){ unsigned n=0; for(const auto& x:a) if(x==y) ++n; if(n!=1) return false; }
    return true;
}

class Controller {
    v3model::HostBarrier host_{};
    v3model::ClientAttempt client_{};
    readywaitmodel::Gate readywait_{};
    std::uint64_t next_generation_ = 1;
    std::string host_owner_,host_room_;
    Selection host_selection_{};
    std::vector<std::string> host_roster_;
    bool host_live_ = false;
    std::uint64_t approved_generation_ = 0;

    sessionrt::v3::Message vanilla_reset_{};
    std::string vanilla_owner_,vanilla_room_;
    std::vector<std::string> vanilla_roster_,vanilla_acked_;
    std::uint64_t vanilla_deadline_=0;
    bool vanilla_live_=false;

    void reset_host_only() noexcept {
        host_.reset(); readywait_.room_reset(); host_owner_.clear(); host_room_.clear();
        host_selection_={}; host_roster_.clear(); host_live_=false;approved_generation_=0;
    }
    void reset_vanilla_only() noexcept {
        vanilla_reset_={};vanilla_owner_.clear();vanilla_room_.clear();vanilla_roster_.clear();vanilla_acked_.clear();
        vanilla_deadline_=0;vanilla_live_=false;
    }
    static bool ValidFullRoster(std::string_view owner,const std::vector<std::string>& roster) noexcept {
        if(owner.empty()||roster.empty()||roster.size()>8)return false;
        unsigned ownerCount=0;
        for(std::size_t i=0;i<roster.size();++i){
            if(roster[i].empty())return false;
            if(roster[i]==owner)++ownerCount;
            for(std::size_t j=i+1;j<roster.size();++j)if(roster[i]==roster[j])return false;
        }
        return ownerCount==1;
    }
    bool vanilla_acked(std::string_view peer) const noexcept {
        return std::find(vanilla_acked_.begin(),vanilla_acked_.end(),peer)!=vanilla_acked_.end();
    }
    unsigned vanilla_waiting() const noexcept {
        unsigned waiting=0;for(const auto& p:vanilla_roster_)if(p!=vanilla_owner_&&!vanilla_acked(p))++waiting;return waiting;
    }
public:
    void room_reset() noexcept {
        reset_host_only();reset_vanilla_only();client_.room_reset();
        // next_generation_ intentionally remains monotonic for this process.
        if(next_generation_==0) next_generation_=1;
    }
    void host_ownership_changed() noexcept {reset_host_only();reset_vanilla_only();}
    std::uint64_t next_generation() const noexcept { return next_generation_; }
    bool host_custom_live() const noexcept {return host_live_;}
    bool host_vanilla_live() const noexcept {return vanilla_live_;}

    BroadcastPlan ensure_host_attempt(std::string owner,std::string roomSha,Selection selection,
                                      const std::vector<std::string>& fullRoster,
                                      std::string sourceAlias,
                                      const std::vector<sessionrt::sourcebridge::Alias>& verifiedAliases,
                                      sessionrt::identity::AuthoredAdmissionPolicy policy,
                                      std::uint64_t now,std::uint64_t timeoutMs) {
        BroadcastPlan out;
        if(owner.empty()||!sessionrt::RealDigest(roomSha)||!sessionrt::ValidSlot(selection.host_slot)||fullRoster.empty()){
            out.effect=EnsureEffect::Refused; return out;
        }
        // A fresh custom selection supersedes any completed/in-flight vanilla reset.
        if(vanilla_live_)reset_vanilla_only();
        if(host_live_ && host_owner_==owner && sessionrt::SameDigest(host_room_,roomSha) &&
           SameSelection(host_selection_,selection) && SameRosterMembers(host_roster_,fullRoster)) {
            auto d=host_.inspect(now);
            if(d.state!=State::Refused){ out.effect=EnsureEffect::Noop; return out; }
        }
        reset_host_only();
        if(next_generation_==0 || next_generation_==UINT64_MAX){out.effect=EnsureEffect::Refused;return out;}
        const auto gen=next_generation_++;
        if(!host_.begin(gen,owner,roomSha,selection,std::move(sourceAlias),verifiedAliases,policy,fullRoster,now,timeoutMs)){
            out.effect=EnsureEffect::Refused;return out;
        }
        host_owner_=std::move(owner);host_room_=std::move(roomSha);host_selection_=std::move(selection);host_roster_=fullRoster;host_live_=true;
        out.effect=EnsureEffect::Broadcast;out.hello=host_.hello();
        for(const auto& p:host_roster_) if(p!=host_owner_) out.peers.push_back(p);
        return out;
    }

    VanillaPlan ensure_host_vanilla_reset(std::string owner,std::string roomSha,int vanillaSlot,
                                          const std::vector<std::string>& fullRoster,
                                          std::uint64_t now,std::uint64_t timeoutMs) {
        VanillaPlan out;
        const bool transitionRequired=host_live_||vanilla_live_;
        if(!transitionRequired){out.effect=EnsureEffect::Noop;return out;}
        if(!sessionrt::v3::VanillaSlot(vanillaSlot)||!sessionrt::RealDigest(roomSha)||
           !ValidFullRoster(owner,fullRoster)||!timeoutMs||now>UINT64_MAX-timeoutMs){out.effect=EnsureEffect::Refused;return out;}
        if(vanilla_live_&&vanilla_owner_==owner&&sessionrt::SameDigest(vanilla_room_,roomSha)&&
           vanilla_reset_.host_slot==vanillaSlot&&SameRosterMembers(vanilla_roster_,fullRoster)&&now<vanilla_deadline_){
            out.effect=EnsureEffect::Broadcast;out.reset=vanilla_reset_;
            for(const auto& p:vanilla_roster_)if(p!=vanilla_owner_&&!vanilla_acked(p))out.peers.push_back(p);
            return out;
        }
        // Re-arm a changed/expired reset with a fresh generation. The old custom
        // attempt is intentionally closed; room lifetime remains MODDED elsewhere.
        reset_vanilla_only();reset_host_only();
        if(next_generation_==0||next_generation_==UINT64_MAX){out.effect=EnsureEffect::Refused;return out;}
        sessionrt::v3::Message reset;reset.type=sessionrt::v3::Type::VanillaReset;reset.generation=next_generation_++;
        reset.host_slot=vanillaSlot;reset.room_sha256=roomSha;
        if(!sessionrt::v3::Validate(reset)){out.effect=EnsureEffect::Refused;return out;}
        vanilla_reset_=reset;vanilla_owner_=std::move(owner);vanilla_room_=std::move(roomSha);vanilla_roster_=fullRoster;
        vanilla_deadline_=now+timeoutMs;vanilla_live_=true;
        out.effect=EnsureEffect::Broadcast;out.reset=vanilla_reset_;
        for(const auto& p:vanilla_roster_)if(p!=vanilla_owner_)out.peers.push_back(p);
        return out;
    }

    bool host_receive(std::string_view sender,const sessionrt::v3::Message& reply) noexcept {
        if(!host_live_)return false;
        return reply.status==sessionrt::Status::Match ? host_.receive(sender,reply) : host_.receive_refusal(sender,reply);
    }
    bool host_receive_vanilla_ack(std::string_view sender,const sessionrt::v3::Message& ack) noexcept {
        if(!vanilla_live_||sender.empty()||sender==vanilla_owner_||!sessionrt::v3::VanillaAckMatchesReset(vanilla_reset_,ack))return false;
        if(std::find(vanilla_roster_.begin(),vanilla_roster_.end(),sender)==vanilla_roster_.end())return false;
        if(!vanilla_acked(sender))vanilla_acked_.emplace_back(sender);
        return true;
    }
    void host_broadcast_failed() noexcept { reset_host_only(); }
    // Vanilla reset broadcasts are idempotent. Keep the generation live and
    // retry only unacknowledged peers rather than guessing successful delivery.
    void host_vanilla_broadcast_failed() noexcept {}
    bool host_explicit_legacy(std::string_view sender,int reportedSlot,const legacy::Authorization& authorization) noexcept {
        return host_live_&&host_.explicit_legacy(sender,reportedSlot,authorization);
    }
    Decision host_inspect(std::uint64_t now) noexcept { return host_live_?host_.inspect(now):Decision{}; }

    ReadyResult host_readywait(bool custom,std::string_view freshOwner,std::string_view freshRoom,
                               const Selection& freshSelection,const std::vector<std::string>& freshRoster,
                               std::uint64_t now) {
        if(!custom)return host_readywait_vanilla(freshOwner,freshRoom,freshSelection.host_slot,freshRoster,now);
        if(!host_live_ || freshOwner!=host_owner_ || !sessionrt::SameDigest(freshRoom,host_room_) ||
           !SameSelection(freshSelection,host_selection_) || !SameRosterMembers(freshRoster,host_roster_))
            return {ReadyEffect::NeedBroadcast,{State::Refused,Reason::RosterChanged,0,0},readywaitmodel::Fault::MissingPermit};
        auto d=host_.inspect(now);
        // A pure timeout may be re-armed as a fresh generation on the next
        // ReadyWait. Identity/roster/refusal failures remain terminal.
        if(d.state==State::Refused&&d.reason==Reason::Deadline)
            return {ReadyEffect::NeedBroadcast,d,readywaitmodel::Fault::MissingPermit};
        if(d.state==State::Waiting)return {ReadyEffect::Waiting,d,readywaitmodel::Fault::MissingPermit};
        if(d.state!=State::ReadyVerified&&d.state!=State::ReadyLegacyCompatibility)return {ReadyEffect::Deny,d,readywaitmodel::Fault::MissingPermit};
        // ReadyWait and state-4 can observe the same one-shot claim. The scope
        // and deadline above must pass again before we reuse its decision.
        if(approved_generation_!=0&&approved_generation_==host_.hello().generation)
            return {ReadyEffect::Allow,d,readywaitmodel::Fault::None};
        auto permit=host_.claim(freshOwner,freshRoom,freshSelection,freshRoster,now);
        if(!permit.valid)return {ReadyEffect::Deny,host_.inspect(now),readywaitmodel::Fault::MissingPermit};
        if(!readywait_.arm(std::move(permit),freshSelection,freshRoster))return {ReadyEffect::Deny,d,readywaitmodel::Fault::MissingPermit};
        readywaitmodel::NativeSnapshot snap; snap.custom=true;snap.owner=std::string(freshOwner);snap.room_sha256=std::string(freshRoom);snap.selection=freshSelection;snap.full_roster=freshRoster;
        const auto rd=readywait_.on_readywait(snap);
        if(rd.effect==readywaitmodel::Effect::AllowCustomReadyWait)approved_generation_=host_.hello().generation;
        return {rd.effect==readywaitmodel::Effect::AllowCustomReadyWait?ReadyEffect::Allow:ReadyEffect::Deny,d,rd.fault};
    }
    ReadyResult host_readywait_vanilla(std::string_view freshOwner,std::string_view freshRoom,int vanillaSlot,
                                       const std::vector<std::string>& freshRoster,std::uint64_t now) {
        if(!host_live_&&!vanilla_live_)return {ReadyEffect::NativeVanilla,{State::Inactive,Reason::None,0,0},readywaitmodel::Fault::None};
        if(!vanilla_live_)return {ReadyEffect::NeedBroadcast,{State::Waiting,Reason::UnacknowledgedMember,1,0},readywaitmodel::Fault::MissingPermit};
        if(freshOwner!=vanilla_owner_||!sessionrt::SameDigest(freshRoom,vanilla_room_)||vanillaSlot!=vanilla_reset_.host_slot||
           !SameRosterMembers(freshRoster,vanilla_roster_)||now>=vanilla_deadline_)
            return {ReadyEffect::NeedBroadcast,{State::Waiting,Reason::RosterChanged,vanilla_waiting(),0},readywaitmodel::Fault::MissingPermit};
        const auto waiting=vanilla_waiting();
        if(waiting)return {ReadyEffect::Waiting,{State::Waiting,Reason::UnacknowledgedMember,waiting,0},readywaitmodel::Fault::MissingPermit};
        reset_vanilla_only();
        return {ReadyEffect::Allow,{State::ReadyVerified,Reason::None,0,0},readywaitmodel::Fault::None};
    }

    ClientReplyPlan client_hello(const sessionrt::v3::Message& hello,std::string_view sender,
                                 std::string_view nativeOwner,std::string_view nativeRoom,
                                 const std::vector<sessionrt::Entry>& catalog,
                                 std::uint64_t now,std::uint64_t timeoutMs) {
        ClientReplyPlan out;
        if(client_.prepare(hello,sender,nativeOwner,nativeRoom,catalog,now,timeoutMs,&out.invalidate_mapping)){
            out.local_slot=client_.local_slot();out.prepared=client_.make_reply(out.reply);return out;
        }
        out.refusal=client_.make_refusal(out.reply)&&sessionrt::v3::RefusalMatchesHello(hello,out.reply);return out;
    }
    ClientVanillaPlan client_vanilla_reset(const sessionrt::v3::Message& reset,std::string_view sender,
                                            std::string_view nativeOwner,std::string_view nativeRoom) noexcept {
        ClientVanillaPlan out;
        if(!client_.accept_vanilla_reset(reset,sender,nativeOwner,nativeRoom))return out;
        out.accepted=client_.make_vanilla_ack(reset,out.ack);out.vanilla_slot=reset.host_slot;return out;
    }
    bool client_reply_sent(const sessionrt::v3::Message& reply) noexcept { return client_.confirm_reply_sent(reply); }
    v3model::PublishResult client_user_sync(int slot,std::string_view owner,std::string_view room,std::uint64_t now) noexcept {
        return client_.on_user_sync(slot,owner,room,now);
    }
};

} // namespace edf6ml::admission::v3integration
