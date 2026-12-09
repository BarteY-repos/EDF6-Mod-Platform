#pragma once
#include <cstdint>

namespace mppp::lobby {

enum class Family : std::uint8_t { None=0, Vanilla=1, Modded=2 };

struct CampaignDecision {
    bool allow = true;
    int effectivePack = 0;
    bool warn = false;
};
struct VisibilityDecision {
    bool changed = false;
    int roomType = 0;
    int inviteType = 0;
    bool warn = false;
};

inline bool IsModdedPack(int pack) noexcept { return pack > 2; }
inline bool IsKnownPack(int pack) noexcept { return pack >= 0 && pack <= 99; }
inline Family FamilyForPack(int pack) noexcept {
    if (!IsKnownPack(pack)) return Family::None;
    return IsModdedPack(pack) ? Family::Modded : Family::Vanilla;
}

// A local Create flow stages provenance before the generic RoomCreate_Join entry.
// Real runtime shows MissionMgr.ActivePack is transient at that early reset seam, so
// it cannot be used as the discriminator there. Allow exactly one join/reset to carry
// a staged custom-create token forward; a second join clears it fail-closed.
inline bool PreservePendingLocalCreateAcrossJoin(int pendingPack,bool alreadyPreserved) noexcept {
    return IsModdedPack(pendingPack) && !alreadyPreserved;
}
// HUiRoom construction is the later room-confirmed seam. By this point ActivePack is
// authoritative for the room being entered. A normal local Create may reach this seam
// directly (no RoomCreate_Join call at all), while another native path may traverse one
// generic join/reset first. In both cases the strong proof is the exact staged pack
// matching the authoritative active pack. The join bit is diagnostic only here; it is
// constrained separately by PreservePendingLocalCreateAcrossJoin().
inline bool ConfirmPendingLocalCreateAtRoomEnter(int pendingPack,int activePack,bool survivedJoin) noexcept {
    (void)survivedJoin;
    return IsKnownPack(pendingPack) && pendingPack==activePack;
}

inline int OnlineType(int roomType,int inviteType) noexcept {
    switch(roomType){
        case 0:return 0;
        case 1:
            switch(inviteType){case 0:return 0;case 1:return 3;case 2:return 4;case 3:return 5;default:return -1;}
        case 2:return 1;
        case 3:return 2;
        default:return -1;
    }
}

inline bool IsSafeModdedVisibility(int roomType,int inviteType) noexcept {
    const int t=OnlineType(roomType,inviteType);
    return t==4 || t==5;
}
inline VisibilityDecision EnforceVisibility(Family family,int roomType,int inviteType) noexcept {
    VisibilityDecision d{false,roomType,inviteType,false};
    if(family!=Family::Modded) return d;
    if(IsSafeModdedVisibility(roomType,inviteType)) return d;
    d.changed=true; d.roomType=1; d.inviteType=2; d.warn=true; return d;
}

// Campaign switching is a host-lobby lifetime rule. A transient family inferred
// while merely joined to somebody else's room must never become a durable lock.
inline CampaignDecision EnforceCampaign(bool hostOwnedLock, Family durableFamily,
                                        int desiredPack,int lastAllowedPack) noexcept {
    CampaignDecision d{true,desiredPack,false};
    if(!hostOwnedLock) return d;
    if(durableFamily==Family::Vanilla && IsModdedPack(desiredPack)) {
        d.allow=false;
        d.effectivePack=IsKnownPack(lastAllowedPack) && !IsModdedPack(lastAllowedPack) ? lastAllowedPack : 0;
        d.warn=true;
    }
    return d;
}

inline Family EffectiveVisibilityFamily(bool hostOwnedLock, Family durableFamily, int currentPack) noexcept {
    if(hostOwnedLock && durableFamily!=Family::None) return durableFamily;
    return FamilyForPack(currentPack); // transient only; caller must not persist it
}

} // namespace mppp::lobby
