#pragma once
// HF7 offline coordination contract. No EDF hooks are installed from this file.
// A host MUST supply an authoritative complete native lobby roster. Observed
// E6MS packets are NOT a sufficient substitute. Designed for pre-commit gating.
#include "session_identity_policy.hpp"
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace edf6ml::admission {

enum class Capability : unsigned char {
    AwaitingEvidence, NewVerified, LegacySlotTrusted, Rejected
};
enum class State : unsigned char {
    Inactive, Waiting, ReadyVerified, ReadyLegacyCompatibility, Refused
};
enum class Reason : unsigned char {
    None, RosterChanged, HostChanged, SelectionChanged, Deadline, Mismatch,
    PeerRefused, InvalidPeer, UnsupportedLegacySlot, UnverifiedLegacy,
    UnacknowledgedMember, Replay
};
struct Selection {
    int host_slot=-1;
    std::string logical_key, content_sha256, schema_sha256;
    bool operator==(const Selection&) const = default;
};
struct Peer {
    std::string puid;
    Capability capability=Capability::AwaitingEvidence;
    int local_slot=-1;
    Reason rejection=Reason::None;
};
struct Decision {State state=State::Inactive; Reason reason=Reason::None;unsigned waiting=0; unsigned legacy=0;};

// Generation is provided by a future room-lifecycle integration, not taken from
// EOS timestamps. It MUST be monotonic and not reused for a given room.
class Coordinator {
    std::string host_;
    Selection selected_{};
    std::vector<Peer> peers_{};
    std::uint64_t generation_=0, deadline_=0;
    Reason terminal_reason_=Reason::None;
    bool live_=false;
    bool claimed_=false; // exactly one host-side start authorization per generation
    sessionrt::identity::AuthoredAdmissionPolicy policy_=
        sessionrt::identity::AuthoredAdmissionPolicy::StrictByteEquality;

    Peer* find(std::string_view puid) noexcept {
        for(auto& p:peers_)if(p.puid==puid)return &p;
        return nullptr;
    }
    static bool valid_slot(int n) noexcept {return n>=3&&n<=99;}
    static bool equal_hash(std::string_view a,std::string_view b) noexcept {
        if(a.size()!=64||b.size()!=64)return false;
        for(std::size_t i=0;i<64;++i){
            char x=a[i],y=b[i];
            if(x>='A'&&x<='F')x=char(x+('a'-'A'));
            if(y>='A'&&y<='F')y=char(y+('a'-'A'));
            if(x!=y)return false;
        }
        return true;
    }
    static bool same_selection(const Selection&a,const Selection&b) noexcept {
        return a.host_slot==b.host_slot&&a.logical_key==b.logical_key&&
            equal_hash(a.content_sha256,b.content_sha256)&&equal_hash(a.schema_sha256,b.schema_sha256);
    }
    static bool valid_hash(std::string_view h) noexcept {
        if(h.size()!=64)return false;
        bool nonzero=false;
        for(char c:h){
            if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F')))return false;
            if(c!='0')nonzero=true;
        }
        return nonzero; // old identity-only digest is NOT content verification
    }
public:
    bool begin(std::uint64_t generation, std::string host, Selection selection,
               sessionrt::identity::AuthoredAdmissionPolicy policy,
               const std::vector<std::string>& complete_native_roster,
               std::uint64_t now, std::uint64_t timeout_ms) {
        // Never rearm a failed or completed generation; no implicit retry.
        if((live_&&terminal_reason_==Reason::None)||!generation||generation<=generation_||!valid_slot(selection.host_slot)||
           host.empty()||selection.logical_key.empty()||
           !valid_hash(selection.content_sha256)||!valid_hash(selection.schema_sha256)||
           complete_native_roster.size()>8||timeout_ms==0||now>UINT64_MAX-timeout_ms)
            return false;
        std::vector<std::string> roster=complete_native_roster;
        if(std::any_of(roster.begin(),roster.end(),[](auto& p){return p.empty();}))return false;
        std::sort(roster.begin(),roster.end());
        if(std::adjacent_find(roster.begin(),roster.end())!=roster.end()||
           std::binary_search(roster.begin(),roster.end(),host))return false;
        std::vector<Peer> next;next.reserve(roster.size());
        for(auto& name:roster)next.push_back({std::move(name)});
        peers_=std::move(next);host_=std::move(host);selected_=std::move(selection);
        generation_=generation;deadline_=now+timeout_ms;terminal_reason_=Reason::None;live_=true;claimed_=false;policy_=policy;
        return true;
    }
    // The native EOS room roster typically includes its host. Keep the older
    // begin() peer-only interface for offline regressions, but provide a strict
    // inclusive adapter to avoid accidentally admitting an empty roster.
    bool begin_full_roster(std::uint64_t generation,std::string host,Selection selection,
                           sessionrt::identity::AuthoredAdmissionPolicy policy,
                           const std::vector<std::string>& all_members,
                           std::uint64_t now,std::uint64_t timeout_ms){
        if(all_members.empty()||all_members.size()>8||host.empty())return false;
        std::vector<std::string> remotes;remotes.reserve(all_members.size()-1);
        unsigned owner_count=0;
        for(const auto& puid:all_members){
            if(puid==host)++owner_count;
            else remotes.push_back(puid);
        }
        if(owner_count!=1)return false;
        return begin(generation,std::move(host),std::move(selection),policy,remotes,now,timeout_ms);
    }
    bool validate_full_roster(std::string_view host,const Selection& selection,
                              const std::vector<std::string>& all_members) noexcept {
        if(!live_)return false;
        if(host_!=host){terminal_reason_=Reason::HostChanged;return false;}
        if(!same_selection(selected_,selection)){terminal_reason_=Reason::SelectionChanged;return false;}
        if(all_members.size()!=peers_.size()+1||all_members.size()>8){
            terminal_reason_=Reason::RosterChanged;return false;
        }
        // No allocation / log / native pointer access inside the eventual hook.
        unsigned host_count=0;
        for(const auto& puid:all_members)if(puid==host)++host_count;
        if(host_count!=1){terminal_reason_=Reason::RosterChanged;return false;}
        for(const auto& peer:peers_){
            unsigned count=0;
            for(const auto& id:all_members)if(id==peer.puid)++count;
            if(count!=1){terminal_reason_=Reason::RosterChanged;return false;}
        }
        return true;
    }
    std::uint64_t generation()const noexcept{return generation_;}
    const Selection& selection()const noexcept{return selected_;}
    const std::vector<Peer>& peers()const noexcept{return peers_;}
    // An explicit PUID+generation+identity+content+schema-bound reply is required.
    // V1 E6MS frames do not carry generation and cannot yet call this method.
    bool verified_reply(std::uint64_t generation,std::string_view puid,
                        const Selection& responded,int local_slot,bool match) noexcept {
        if(!live_||claimed_||generation!=generation_||terminal_reason_!=Reason::None)return false;
        auto* p=find(puid);if(!p||p->capability!=Capability::AwaitingEvidence)return false;
        const bool compatible=responded.host_slot==selected_.host_slot&&
            sessionrt::identity::Compatible(selected_.logical_key,selected_.content_sha256,selected_.schema_sha256,
                                            responded.logical_key,responded.content_sha256,responded.schema_sha256,
                                            policy_);
        if(!match||!compatible||!valid_slot(local_slot)){
            p->capability=Capability::Rejected;p->rejection=Reason::Mismatch;
            terminal_reason_=Reason::Mismatch;return false;
        }
        p->capability=Capability::NewVerified;p->local_slot=local_slot;return true;
    }
    // Trusted legacy is an EXPLICIT verified classification from the native
    // peer-capability/roster seam or user-authorized legacy mode. In particular,
    // no response or a timeout is NEVER proof of a legacy modloader.
    // Legacy peers CANNOT translate physical slots; a matching remote slot
    // is a prerequisite, though selected content is not cryptographically proven.
    bool legacy_peer(std::uint64_t generation,std::string_view puid,
                     int reported_slot,bool explicit_legacy_confirmation) noexcept {
        if(!live_||claimed_||generation!=generation_||terminal_reason_!=Reason::None)return false;
        auto* p=find(puid);if(!p||p->capability!=Capability::AwaitingEvidence)return false;
        if(!explicit_legacy_confirmation){return false;}
        if(reported_slot!=selected_.host_slot){
            p->capability=Capability::Rejected;p->rejection=Reason::UnsupportedLegacySlot;
            terminal_reason_=Reason::UnsupportedLegacySlot;return false;
        }
        p->capability=Capability::LegacySlotTrusted;p->local_slot=reported_slot;return true;
    }
    bool refuse(std::uint64_t generation,std::string_view puid) noexcept {
        if(!live_||claimed_||generation!=generation_||terminal_reason_!=Reason::None)return false;
        auto* p=find(puid);if(!p)return false;
        p->capability=Capability::Rejected;p->rejection=Reason::PeerRefused;
        terminal_reason_=Reason::PeerRefused;return true;
    }
    // Membership, owner and selection changes invalidate the COMPLETE epoch.
    // A new roster snapshot requires a new generation; never keep stale MATCHes.
    bool validate_context(std::string_view host,const Selection& selection,
                          const std::vector<std::string>& roster) noexcept {
        if(!live_)return false;
        if(host_!=host){terminal_reason_=Reason::HostChanged;return false;}
        if(!same_selection(selected_,selection)){terminal_reason_=Reason::SelectionChanged;return false;}
        if(roster.size()!=peers_.size()){terminal_reason_=Reason::RosterChanged;return false;}
        // No allocation inside native status callback: O(n^2) is bounded to 8.
        for(const auto& peer:peers_){
            unsigned count=0;for(const auto& id:roster)if(id==peer.puid)++count;
            if(count!=1){terminal_reason_=Reason::RosterChanged;return false;}
        }
        return true;
    }
    // One-shot host authorization intended for an EARLY native pre-commit
    // callback, once that callback is proven. This is still offline-only.
    // The final validation is performed against a fresh authoritative roster,
    // not the list of peers who happened to send E6MS packets.
    Decision claim_start(std::uint64_t generation,std::string_view host,
                         const Selection& selection,
                         const std::vector<std::string>& full_roster,
                         std::uint64_t now) noexcept {
        if(!live_||generation!=generation_||claimed_)
            return {State::Refused,Reason::Replay,0,0};
        if(!validate_full_roster(host,selection,full_roster))return inspect(now);
        auto result=inspect(now);
        if(result.state==State::ReadyVerified||result.state==State::ReadyLegacyCompatibility)
            claimed_=true;
        return result;
    }
    bool already_claimed()const noexcept{return claimed_;}
    Decision inspect(std::uint64_t now) noexcept {
        if(!live_)return {};
        if(terminal_reason_!=Reason::None)return {State::Refused,terminal_reason_,0,0};
        if(now>=deadline_){terminal_reason_=Reason::Deadline;return {State::Refused,Reason::Deadline,0,0};}
        unsigned pending=0,legacy=0;
        for(const auto& p:peers_){
            switch(p.capability){
                case Capability::AwaitingEvidence:++pending;break;
                case Capability::LegacySlotTrusted:++legacy;break;
                case Capability::Rejected:terminal_reason_=Reason::PeerRefused;return {State::Refused,Reason::PeerRefused,0,0};
                default:break;
            }
        }
        if(pending)return {State::Waiting,Reason::UnacknowledgedMember,pending,legacy};
        return {legacy?State::ReadyLegacyCompatibility:State::ReadyVerified,Reason::None,0,legacy};
    }
    void close()noexcept {live_=false;claimed_=false;peers_.clear();host_.clear();terminal_reason_=Reason::None;}
};
}
