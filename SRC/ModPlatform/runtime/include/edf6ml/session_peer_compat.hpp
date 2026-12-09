#pragma once
// HF7/HF16 offline client selection policy. Caller must collect authenticated
// host capability evidence BEFORE UserSync commit; no late correction is
// attempted. identity_accepted is the output of an explicit admission policy,
// not an implicit claim that authored payload hashes must be equal.
#include "session_admission.hpp"
#include <string_view>
namespace edf6ml::admission {
enum class HostCapability : unsigned char { Unresolved, E6MSv2Verified, ExplicitLegacy };
enum class ClientRoute : unsigned char {
    WaitForEvidence, NativeVanilla, NativeLegacyUnverified, MappedE6MS, Refuse
};
struct ClientAdmission {
    HostCapability host=HostCapability::Unresolved;
    bool verified_hello=false;
    bool identity_accepted=false;
    int selected_host_slot=-1;
    int resolved_local_slot=-1;
    bool legacy_consent=false;
};
struct ClientDecision {ClientRoute route;int publish_slot;};
// -1 means never publish a surrogate MissionPack; only a proven slot may be
// committed. The Refuse result still needs a safe native precommit abort seam.
inline ClientDecision DecideClient(const ClientAdmission& in) noexcept {
    if(in.selected_host_slot>=0&&in.selected_host_slot<3)
        return {ClientRoute::NativeVanilla,in.selected_host_slot};
    if(in.selected_host_slot<3||in.selected_host_slot>99)
        return {ClientRoute::Refuse,-1};
    if(in.host==HostCapability::E6MSv2Verified){
        if(!in.verified_hello||!in.identity_accepted)
            return {ClientRoute::Refuse,-1};
        if(in.resolved_local_slot<3||in.resolved_local_slot>99)
            return {ClientRoute::Refuse,-1};
        return {ClientRoute::MappedE6MS,in.resolved_local_slot};
    }
    if(in.host==HostCapability::ExplicitLegacy){
        if(!in.legacy_consent)return {ClientRoute::WaitForEvidence,-1};
        if(in.resolved_local_slot!=in.selected_host_slot)
            return {ClientRoute::Refuse,-1};
        return {ClientRoute::NativeLegacyUnverified,in.selected_host_slot};
    }
    return {ClientRoute::WaitForEvidence,-1};
}
}
