#pragma once
// Platform-neutral bridge between proven native value snapshots and the V3
// controller. No Windows/EOS headers and no raw EDF object persistence.
#include "session_v3_integration.hpp"
#include "session_lobby_query_snapshot.hpp"
#include "session_outbound_snapshot.hpp"
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::sessionv3 {
struct NativeValues {
    std::uint64_t room_epoch=0;
    std::string owner;
    std::string room_sha256;
    LobbyQuerySnapshot lobby_query{};
    OutboundSnapshot outbound{};
};
struct SendApi {
    using ResolvePuidFn=std::uintptr_t(*)(const char* text);
    using SendFn=bool(*)(const OutboundSnapshot& snapshot,std::uintptr_t remote,const std::vector<std::uint8_t>& frame);
    ResolvePuidFn resolve=nullptr;SendFn send=nullptr;
};
struct BroadcastResult {unsigned attempted=0,sent=0;bool all_sent=false;};

class RuntimeBridge {
    admission::v3integration::Controller controller_{};
    NativeValues native_{};
public:
    void room_reset() noexcept {controller_.room_reset();native_=NativeValues{};}
    void host_ownership_changed() noexcept {controller_.host_ownership_changed();}
    bool observe(NativeValues v) noexcept {
        if(!v.room_epoch||v.owner.empty()||!sessionrt::RealDigest(v.room_sha256)||
           !CanUse(v.lobby_query,v.room_epoch,v.owner)||!CanUse(v.outbound,v.room_epoch,v.owner)) return false;
        if(native_.room_epoch && (native_.room_epoch!=v.room_epoch || native_.owner!=v.owner ||
           !sessionrt::SameDigest(native_.room_sha256,v.room_sha256))) controller_.room_reset();
        native_=std::move(v);return true;
    }
    const NativeValues& native()const noexcept{return native_;}
    bool host_custom_live()const noexcept{return controller_.host_custom_live();}
    bool host_vanilla_live()const noexcept{return controller_.host_vanilla_live();}

    admission::v3integration::BroadcastPlan ensure_host_attempt(const admission::Selection& selection,
              const QueryApi& queryApi,std::string sourceAlias,
              const std::vector<sessionrt::sourcebridge::Alias>& aliases,
              sessionrt::identity::AuthoredAdmissionPolicy policy,std::uint64_t now,std::uint64_t timeoutMs){
        admission::v3integration::BroadcastPlan out;
        if(native_.owner.empty()) {out.effect=admission::v3integration::EnsureEffect::Refused;return out;}
        auto roster=FreshRoster(native_.lobby_query,queryApi,native_.room_epoch,native_.owner);
        if(!roster.ok()) {out.effect=admission::v3integration::EnsureEffect::Refused;return out;}
        return controller_.ensure_host_attempt(native_.owner,native_.room_sha256,selection,roster.members,
                                               std::move(sourceAlias),aliases,policy,now,timeoutMs);
    }
    admission::v3integration::VanillaPlan ensure_host_vanilla_reset(int vanillaSlot,const QueryApi& queryApi,
                                                                     std::uint64_t now,std::uint64_t timeoutMs){
        admission::v3integration::VanillaPlan out;
        if(native_.owner.empty()){out.effect=admission::v3integration::EnsureEffect::Refused;return out;}
        if(!controller_.host_custom_live()&&!controller_.host_vanilla_live()){out.effect=admission::v3integration::EnsureEffect::Noop;return out;}
        auto roster=FreshRoster(native_.lobby_query,queryApi,native_.room_epoch,native_.owner);
        if(!roster.ok()){out.effect=admission::v3integration::EnsureEffect::Refused;return out;}
        return controller_.ensure_host_vanilla_reset(native_.owner,native_.room_sha256,vanillaSlot,roster.members,now,timeoutMs);
    }
    BroadcastResult broadcast(const admission::v3integration::BroadcastPlan& plan,const SendApi& api) {
        BroadcastResult out;
        if(plan.effect!=admission::v3integration::EnsureEffect::Broadcast)return out;
        if(!api.resolve||!api.send||!CanUse(native_.outbound,native_.room_epoch,native_.owner)){controller_.host_broadcast_failed();return out;}
        const auto frame=sessionrt::v3::Encode(plan.hello);if(frame.empty()){controller_.host_broadcast_failed();return out;}
        for(const auto& peer:plan.peers){++out.attempted;const auto h=api.resolve(peer.c_str());if(h&&api.send(native_.outbound,h,frame))++out.sent;}
        out.all_sent=out.attempted==out.sent;if(!out.all_sent)controller_.host_broadcast_failed();return out;
    }
    BroadcastResult broadcast_vanilla(const admission::v3integration::VanillaPlan& plan,const SendApi& api) {
        BroadcastResult out;
        if(plan.effect!=admission::v3integration::EnsureEffect::Broadcast)return out;
        if(!api.resolve||!api.send||!CanUse(native_.outbound,native_.room_epoch,native_.owner)){controller_.host_vanilla_broadcast_failed();return out;}
        const auto frame=sessionrt::v3::Encode(plan.reset);if(frame.empty()){controller_.host_vanilla_broadcast_failed();return out;}
        for(const auto& peer:plan.peers){++out.attempted;const auto h=api.resolve(peer.c_str());if(h&&api.send(native_.outbound,h,frame))++out.sent;}
        out.all_sent=out.attempted==out.sent;if(!out.all_sent)controller_.host_vanilla_broadcast_failed();return out;
    }
    bool host_receive(std::string_view sender,const sessionrt::v3::Message& reply) noexcept{return controller_.host_receive(sender,reply);}
    bool host_receive_vanilla_ack(std::string_view sender,const sessionrt::v3::Message& ack) noexcept{return controller_.host_receive_vanilla_ack(sender,ack);}
    bool host_explicit_legacy(std::string_view sender,int reportedSlot,const admission::legacy::Authorization& authorization) noexcept {
        return controller_.host_explicit_legacy(sender,reportedSlot,authorization);
    }
    admission::Decision host_inspect(std::uint64_t now) noexcept{return controller_.host_inspect(now);}
    admission::v3integration::ReadyResult readywait(bool custom,const admission::Selection& selection,const QueryApi& queryApi,std::uint64_t now){
        if(native_.owner.empty())return {};
        auto roster=FreshRoster(native_.lobby_query,queryApi,native_.room_epoch,native_.owner);
        if(!roster.ok())return {admission::v3integration::ReadyEffect::Deny,{admission::State::Refused,admission::Reason::RosterChanged,0,0},admission::readywaitmodel::Fault::RosterMismatch};
        if(!custom)return controller_.host_readywait_vanilla(native_.owner,native_.room_sha256,selection.host_slot,roster.members,now);
        return controller_.host_readywait(true,native_.owner,native_.room_sha256,selection,roster.members,now);
    }
    admission::v3integration::ClientReplyPlan client_hello(const sessionrt::v3::Message& hello,std::string_view sender,
             const std::vector<sessionrt::Entry>& catalog,std::uint64_t now,std::uint64_t timeoutMs){
        if(native_.owner.empty())return {};
        return controller_.client_hello(hello,sender,native_.owner,native_.room_sha256,catalog,now,timeoutMs);
    }
    admission::v3integration::ClientVanillaPlan client_vanilla_reset(const sessionrt::v3::Message& reset,std::string_view sender) noexcept {
        if(native_.owner.empty())return {};
        return controller_.client_vanilla_reset(reset,sender,native_.owner,native_.room_sha256);
    }
    bool client_reply_sent(const sessionrt::v3::Message& reply) noexcept { return controller_.client_reply_sent(reply); }
    admission::v3model::PublishResult client_user_sync(int hostSlot,std::uint64_t now) noexcept {
        if(native_.owner.empty()) return {admission::v3model::PublishEffect::Refuse,-1,admission::v3model::Fault::OwnerMismatch};
        return controller_.client_user_sync(hostSlot,native_.owner,native_.room_sha256,now);
    }
};
} // namespace edf6ml::sessionv3
