#pragma once
// HF13/HF16 offline per-peer mixed-loader compatibility policy. This is NOT a
// native admission hook. Never infer legacy from absent E6MS packets. The
// AuthoredIdentityAccepted proof must come from an explicit admission policy
// (V5 logical identity or separately selected strict-byte mode).
#include "session_peer_compat.hpp"
#include <string_view>
namespace edf6ml::admission::mixed {
enum class PeerKind : unsigned char { Unknown, E6MSVerified, ExplicitLegacy, E6MSRejected };
enum class ContentProof : unsigned char { None, AuthoredIdentityAccepted, VerifiedSourceBridge };
enum class Decision : unsigned char { Wait, NativeVanilla, NativeLegacyUnverified, E6MSMapped, Refuse };
enum class Reason : unsigned char { None, NoCapabilityEvidence, NoLegacyConsent, LegacySlotMismatch,
    NewContentMismatch, InvalidSlot, BridgeUnverified, PeerRejected };
struct Input {
    PeerKind peer=PeerKind::Unknown;
    ContentProof proof=ContentProof::None;
    int host_slot=-1, local_slot=-1;
    bool legacy_consent=false;
    bool authenticated_e6ms=false;
    bool source_bridge_complete=false;
    bool source_bridge_unambiguous=false;
};
struct Result { Decision decision=Decision::Wait; Reason reason=Reason::None; int publish_slot=-1; };
inline Result Decide(const Input& p) noexcept {
    if(p.host_slot>=0&&p.host_slot<3)return {Decision::NativeVanilla,Reason::None,p.host_slot};
    if(p.host_slot<3||p.host_slot>99)return {Decision::Refuse,Reason::InvalidSlot,-1};
    if(p.peer==PeerKind::E6MSRejected)return {Decision::Refuse,Reason::PeerRejected,-1};
    if(p.peer==PeerKind::Unknown)return {Decision::Wait,Reason::NoCapabilityEvidence,-1};
    if(p.local_slot<3||p.local_slot>99)return {Decision::Refuse,Reason::InvalidSlot,-1};
    if(p.peer==PeerKind::ExplicitLegacy){
        if(!p.legacy_consent)return {Decision::Wait,Reason::NoLegacyConsent,-1};
        if(p.local_slot!=p.host_slot)return {Decision::Refuse,Reason::LegacySlotMismatch,-1};
        return {Decision::NativeLegacyUnverified,Reason::None,p.local_slot};
    }
    if(!p.authenticated_e6ms)return {Decision::Wait,Reason::NoCapabilityEvidence,-1};
    if(p.proof==ContentProof::AuthoredIdentityAccepted)return {Decision::E6MSMapped,Reason::None,p.local_slot};
    if(p.proof==ContentProof::VerifiedSourceBridge){
        if(!p.source_bridge_complete||!p.source_bridge_unambiguous)
            return {Decision::Refuse,Reason::BridgeUnverified,-1};
        return {Decision::E6MSMapped,Reason::None,p.local_slot};
    }
    return {Decision::Refuse,Reason::NewContentMismatch,-1};
}
// Critical distinction: a peer explicitly rejected via E6MS may NOT be
// reclassified as legacy to bypass a real hash mismatch.
}
