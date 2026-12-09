#pragma once
// Default-OFF event integration. Product V3 verifies authored content digests;
// vanilla reset is an authenticated
// owner+room+generation control path, never inferred from native MP00 alone.
#include "session_frame_dispatch.hpp"
#include "session_v3_runtime_bridge.hpp"
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::sessionv3::eventrt {
inline constexpr auto kAdmissionPolicy=sessionrt::identity::AuthoredAdmissionPolicy::StrictByteEquality;

enum class TriggerEffect : unsigned char { Disabled, Vanilla, ClientLocal, NoSelection, Noop, BroadcastSent, BroadcastPartial, Refused, VanillaResetSent, VanillaResetPartial };
struct TriggerResult {
    TriggerEffect effect=TriggerEffect::Disabled;
    admission::v3integration::BroadcastPlan plan{};
    admission::v3integration::VanillaPlan vanilla_plan{};
    BroadcastResult sent{};
};
enum class RxEffect : unsigned char { Foreign, V1, Unsupported, V3HelloReplySent, V3HelloReplyFailed, V3RefusalSent, V3RefusalFailed, V3ReplyAccepted, V3ReplyRejected, V3VanillaAckSent, V3VanillaAckFailed, V3VanillaAckAccepted, V3VanillaAckRejected, V3Invalid };
struct ExplicitLegacyGrant { std::string puid; int slot=-1; };

struct RxResult {
    RxEffect effect=RxEffect::Foreign;
    bool mapping_ready=false;
    bool invalidate_mapping=false;
    bool vanilla_reset_applied=false;
    int host_slot=-1,local_slot=-1,vanilla_slot=-1;
    sessionrt::v3::Message outbound_reply{};
};

class Runtime {
    bool enabled_=false;
    bool host_owned_=false;
    RuntimeBridge bridge_{};
    std::vector<sessionrt::Entry> catalog_{};
    std::vector<sessionrt::sourcebridge::Alias> aliases_{};
    std::vector<ExplicitLegacyGrant> legacy_grants_{};

    bool apply_explicit_legacy(admission::v3integration::BroadcastPlan& plan,int slot) {
        if(plan.effect!=admission::v3integration::EnsureEffect::Broadcast||legacy_grants_.empty()||
           !sessionrt::identity::IsLegacyLoose(plan.hello.logical_key))return true;
        std::vector<std::string> named;
        for(const auto& peer:plan.peers){
            unsigned matches=0;for(const auto& g:legacy_grants_)if(g.puid==peer&&g.slot==slot)++matches;
            if(matches>1)return false;
            if(matches==1)named.push_back(peer);
        }
        if(named.empty())return true;
        std::vector<std::string> roster;roster.reserve(plan.peers.size()+1);roster.push_back(bridge_.native().owner);
        roster.insert(roster.end(),plan.peers.begin(),plan.peers.end());
        admission::legacy::Authorization auth;
        if(!auth.begin(plan.hello.generation,bridge_.native().owner,bridge_.native().room_sha256,slot,roster,named,true))return false;
        for(const auto& peer:named)if(!bridge_.host_explicit_legacy(peer,slot,auth))return false;
        plan.peers.erase(std::remove_if(plan.peers.begin(),plan.peers.end(),[&](const std::string& p){return std::find(named.begin(),named.end(),p)!=named.end();}),plan.peers.end());
        return true;
    }

    const sessionrt::Entry* by_slot(int slot) const noexcept {
        const sessionrt::Entry* hit=nullptr;
        for(const auto& e:catalog_)if(e.physical_slot==slot){if(hit)return nullptr;hit=&e;}
        return hit;
    }
    admission::Selection selection(int slot) const {
        const auto* e=by_slot(slot);if(!e)return {};
        return {slot,e->logical_key,e->content_sha256,e->schema_sha256};
    }
    std::string source_alias(const admission::Selection& s) const {
        const auto* a=sessionrt::sourcebridge::FindAdvertisable(aliases_,s.logical_key,s.content_sha256);
        return a?a->source_key:std::string{};
    }
    bool send_one(const SendApi& api,std::string_view peer,const sessionrt::v3::Message& msg) const {
        if(!api.resolve||!api.send||peer.empty()||!CanUse(bridge_.native().outbound,bridge_.native().room_epoch,bridge_.native().owner))return false;
        auto frame=sessionrt::v3::Encode(msg);if(frame.empty())return false;
        auto h=api.resolve(std::string(peer).c_str());return h&&api.send(bridge_.native().outbound,h,frame);
    }
public:
    void configure(bool enabled,std::vector<sessionrt::Entry> catalog,std::vector<sessionrt::sourcebridge::Alias> aliases={},
                   std::vector<ExplicitLegacyGrant> legacy={}) {
        enabled_=enabled;catalog_=std::move(catalog);aliases_=std::move(aliases);legacy_grants_=std::move(legacy);if(!enabled_)bridge_.room_reset();
    }
    bool enabled()const noexcept{return enabled_;}
    void room_reset() noexcept { bridge_.room_reset();host_owned_=false; }
    void set_host_owned(bool v) noexcept {if(v!=host_owned_)bridge_.host_ownership_changed();host_owned_=v;}
    bool observe(NativeValues v) noexcept { return enabled_&&bridge_.observe(std::move(v)); }
    const RuntimeBridge& bridge()const noexcept{return bridge_;}

    TriggerResult local_selection(int slot,const QueryApi& query,const SendApi& send,std::uint64_t now,std::uint64_t timeoutMs) {
        TriggerResult out;if(!enabled_)return out;
        if(slot<3){
            out.effect=TriggerEffect::Vanilla;if(!host_owned_)return out;
            out.vanilla_plan=bridge_.ensure_host_vanilla_reset(slot,query,now,timeoutMs);
            if(out.vanilla_plan.effect==admission::v3integration::EnsureEffect::Refused){out.effect=TriggerEffect::Refused;return out;}
            if(out.vanilla_plan.effect==admission::v3integration::EnsureEffect::Noop)return out;
            out.sent=bridge_.broadcast_vanilla(out.vanilla_plan,send);
            out.effect=out.sent.all_sent?TriggerEffect::VanillaResetSent:TriggerEffect::VanillaResetPartial;return out;
        }
        if(!host_owned_){out.effect=TriggerEffect::ClientLocal;return out;}
        auto s=selection(slot);if(!sessionrt::ValidSlot(s.host_slot)){out.effect=TriggerEffect::NoSelection;return out;}
        out.plan=bridge_.ensure_host_attempt(s,query,source_alias(s),aliases_,kAdmissionPolicy,now,timeoutMs);
        if(out.plan.effect==admission::v3integration::EnsureEffect::Refused){out.effect=TriggerEffect::Refused;return out;}
        if(out.plan.effect==admission::v3integration::EnsureEffect::Noop){out.effect=TriggerEffect::Noop;return out;}
        if(!apply_explicit_legacy(out.plan,slot)){out.effect=TriggerEffect::Refused;return out;}
        out.sent=bridge_.broadcast(out.plan,send);
        out.effect=out.sent.all_sent?TriggerEffect::BroadcastSent:TriggerEffect::BroadcastPartial;return out;
    }

    RxResult receive(std::string_view sender,const void* data,std::size_t bytes,const SendApi& send,std::uint64_t now,std::uint64_t timeoutMs) {
        RxResult out;const auto k=sessionrt::dispatch::Classify(data,bytes,enabled_);
        if(k==sessionrt::dispatch::Kind::Foreign){out.effect=RxEffect::Foreign;return out;}
        if(k==sessionrt::dispatch::Kind::V1){out.effect=RxEffect::V1;return out;}
        if(k==sessionrt::dispatch::Kind::UnsupportedE6MS){out.effect=RxEffect::Unsupported;return out;}
        sessionrt::v3::Message m;if(!sessionrt::v3::Decode(data,bytes,m)){out.effect=RxEffect::V3Invalid;return out;}
        if(m.type==sessionrt::v3::Type::VanillaReset){
            auto p=bridge_.client_vanilla_reset(m,sender);out.outbound_reply=p.ack;out.vanilla_slot=p.vanilla_slot;
            if(!p.accepted){out.effect=RxEffect::V3Invalid;return out;}
            out.vanilla_reset_applied=true;
            const bool sent=send_one(send,sender,p.ack);out.effect=sent?RxEffect::V3VanillaAckSent:RxEffect::V3VanillaAckFailed;return out;
        }
        if(m.type==sessionrt::v3::Type::VanillaAck){
            out.effect=bridge_.host_receive_vanilla_ack(sender,m)?RxEffect::V3VanillaAckAccepted:RxEffect::V3VanillaAckRejected;return out;
        }
        if(m.type==sessionrt::v3::Type::Hello){
            if(m.policy!=kAdmissionPolicy){out.effect=RxEffect::V3Invalid;return out;}
            auto p=bridge_.client_hello(m,sender,catalog_,now,timeoutMs);out.outbound_reply=p.reply;
            out.invalidate_mapping=p.invalidate_mapping;
            if(!p.prepared&&!p.refusal){out.effect=RxEffect::V3Invalid;return out;}
            const bool sent=send_one(send,sender,p.reply);
            if(p.prepared){
                if(!sent){out.effect=RxEffect::V3HelloReplyFailed;return out;}
                if(!bridge_.client_reply_sent(p.reply)){out.effect=RxEffect::V3Invalid;return out;}
                out.effect=RxEffect::V3HelloReplySent;out.mapping_ready=true;out.host_slot=m.host_slot;out.local_slot=p.local_slot;return out;
            }
            out.effect=sent?RxEffect::V3RefusalSent:RxEffect::V3RefusalFailed;return out;
        }
        out.effect=bridge_.host_receive(sender,m)?RxEffect::V3ReplyAccepted:RxEffect::V3ReplyRejected;return out;
    }

    admission::v3integration::ReadyResult readywait(int activeSlot,const QueryApi& query,const SendApi& send,
                                                    std::uint64_t now,std::uint64_t timeoutMs) {
        if(!enabled_)return {admission::v3integration::ReadyEffect::NativeVanilla,{admission::State::Inactive,admission::Reason::None,0,0},admission::readywaitmodel::Fault::None};
        if(activeSlot<3){
            admission::Selection native;native.host_slot=activeSlot;
            auto r=bridge_.readywait(false,native,query,now);
            if(r.effect==admission::v3integration::ReadyEffect::NeedBroadcast&&host_owned_)(void)local_selection(activeSlot,query,send,now,timeoutMs);
            return r;
        }
        auto s=selection(activeSlot);if(!sessionrt::ValidSlot(s.host_slot))return {};
        auto r=bridge_.readywait(true,s,query,now);
        if(r.effect==admission::v3integration::ReadyEffect::NeedBroadcast&&host_owned_)(void)local_selection(activeSlot,query,send,now,timeoutMs);
        return r;
    }
    admission::v3model::PublishResult client_user_sync(int hostSlot,std::uint64_t now) noexcept {return bridge_.client_user_sync(hostSlot,now);}
    bool explicit_legacy(std::string_view peer,int slot,const admission::legacy::Authorization& a) noexcept {return enabled_&&bridge_.host_explicit_legacy(peer,slot,a);}
};
} // namespace edf6ml::sessionv3::eventrt
