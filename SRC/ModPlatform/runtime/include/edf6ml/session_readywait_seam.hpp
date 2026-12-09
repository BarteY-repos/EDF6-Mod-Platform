#pragma once
// HF18 OFFLINE-ONLY native ReadyWait admission seam model.
//
// Canonical EDF6 static proof identifies Request_ReadyWait callback entry at
// EDF+0x8FD8F0. The first 15 bytes are relocation-safe prologue instructions,
// so an entry veto can return before the native callback mutates its state.
// This header models the required one-shot decision only. It is NOT included
// by active win32_runtime.cpp and installs no hook.
#include "session_attempt_v3.hpp"
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::admission::readywaitmodel {

enum class Effect : unsigned char { NativeVanilla, AllowCustomReadyWait, DenyCustomReadyWait };
enum class Fault : unsigned char {
    None,
    MissingPermit,
    PermitAlreadyConsumed,
    OwnerMismatch,
    RoomMismatch,
    SelectionMismatch,
    RosterMismatch
};

struct NativeSnapshot {
    bool custom = false;
    std::string owner;
    std::string room_sha256;
    Selection selection{};
    std::vector<std::string> full_roster;
};

struct Decision {
    Effect effect = Effect::DenyCustomReadyWait;
    Fault fault = Fault::MissingPermit;
};

inline bool SameSelection(const Selection& a, const Selection& b) noexcept {
    return a.host_slot == b.host_slot &&
           a.logical_key == b.logical_key &&
           sessionrt::SameDigest(a.content_sha256, b.content_sha256) &&
           sessionrt::SameDigest(a.schema_sha256, b.schema_sha256);
}

inline bool SameRoster(const std::vector<std::string>& a,
                       const std::vector<std::string>& b) noexcept {
    // The roster provider contract is authoritative, duplicate-free and stable
    // for a single ReadyWait decision. Preserve exact membership/order here so
    // the adapter cannot silently normalize away native membership drift.
    return a == b;
}

class Gate {
    v3model::StartPermit permit_{};
    Selection selection_{};
    std::vector<std::string> claimed_roster_;
    bool armed_ = false;
    bool consumed_ = false;

    Decision deny(Fault f) noexcept {
        // Once a custom ReadyWait reaches this seam, any mismatch invalidates
        // the permit. A later click must use a newly claimed generation.
        consumed_ = true;
        return {Effect::DenyCustomReadyWait, f};
    }

public:
    bool arm(v3model::StartPermit permit,
             Selection selection,
             std::vector<std::string> fullRosterAtClaim) {
        if (armed_ || consumed_ || !permit.valid || permit.generation == 0 ||
            !sessionrt::ValidSlot(permit.host_slot) ||
            permit.host_slot != selection.host_slot || permit.owner.empty() ||
            !sessionrt::RealDigest(permit.room_sha256) ||
            permit.logical_key != selection.logical_key ||
            !sessionrt::SameDigest(permit.content_sha256, selection.content_sha256) ||
            !sessionrt::SameDigest(permit.schema_sha256, selection.schema_sha256) ||
            fullRosterAtClaim.empty()) {
            return false;
        }
        permit_ = std::move(permit);
        selection_ = std::move(selection);
        claimed_roster_ = std::move(fullRosterAtClaim);
        armed_ = true;
        return true;
    }

    Decision on_readywait(const NativeSnapshot& fresh) noexcept {
        if (!fresh.custom) return {Effect::NativeVanilla, Fault::None};
        if (consumed_) return {Effect::DenyCustomReadyWait, Fault::PermitAlreadyConsumed};
        if (!armed_) return deny(Fault::MissingPermit);
        if (fresh.owner != permit_.owner) return deny(Fault::OwnerMismatch);
        if (!sessionrt::SameDigest(fresh.room_sha256, permit_.room_sha256)) return deny(Fault::RoomMismatch);
        if (!SameSelection(fresh.selection, selection_)) return deny(Fault::SelectionMismatch);
        if (!SameRoster(fresh.full_roster, claimed_roster_)) return deny(Fault::RosterMismatch);
        consumed_ = true;
        return {Effect::AllowCustomReadyWait, Fault::None};
    }

    void room_reset() noexcept {
        permit_ = {};
        selection_ = {};
        claimed_roster_.clear();
        armed_ = false;
        consumed_ = false;
    }

    bool armed() const noexcept { return armed_; }
    bool consumed() const noexcept { return consumed_; }
};

} // namespace edf6ml::admission::readywaitmodel
