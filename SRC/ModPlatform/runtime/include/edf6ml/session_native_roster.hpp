#pragma once
// HF18 OFFLINE-ONLY adapter contract for the shipping EDF6 LobbyDetails roster.
// Canonical native wrappers:
//   EDF+0x12AEB30 -> EOS_LobbyDetails_GetMemberCount
//   EDF+0x12AEB70 -> EOS_LobbyDetails_GetMemberByIndex
//   EDF+0x12AEBD0 -> EOS_LobbyDetails_GetLobbyOwner
// The active owner-observe seam already has the live LobbyDetails wrapper at
// [rbp+0x2E0]. This model performs no hook installation.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace edf6ml::admission::nativeroster {

enum class Status : unsigned char {
    Ok, MissingApi, MissingLobby, InvalidCount, MissingOwner,
    MissingMember, InvalidPuid, DuplicateMember, OwnerNotMember, RosterChanged
};

struct Snapshot {
    Status status = Status::MissingApi;
    std::string owner;
    std::vector<std::string> members;
    bool ok() const noexcept { return status == Status::Ok; }
};

struct Api {
    using CountFn = std::uint32_t(*)(void* lobbyDetailsWrapper);
    using MemberFn = void*(*)(void* lobbyDetailsWrapper, std::uint32_t index);
    using OwnerFn = void*(*)(void* lobbyDetailsWrapper);
    using ToTextFn = bool(*)(void* puid, std::string& out);
    CountFn count = nullptr;
    MemberFn member = nullptr;
    OwnerFn owner = nullptr;
    ToTextFn to_text = nullptr;
};

inline Snapshot Capture(const Api& api, void* lobbyDetailsWrapper,
                        std::uint32_t maxMembers = 8) {
    Snapshot out;
    if (!api.count || !api.member || !api.owner || !api.to_text) return out;
    if (!lobbyDetailsWrapper) { out.status = Status::MissingLobby; return out; }
    const std::uint32_t n = api.count(lobbyDetailsWrapper);
    if (n == 0 || n > maxMembers) { out.status = Status::InvalidCount; return out; }
    void* owner = api.owner(lobbyDetailsWrapper);
    if (!owner) { out.status = Status::MissingOwner; return out; }
    if (!api.to_text(owner, out.owner) || out.owner.empty()) { out.status = Status::InvalidPuid; return out; }
    out.members.reserve(n);
    for (std::uint32_t i=0;i<n;++i) {
        void* p = api.member(lobbyDetailsWrapper, i);
        if (!p) { out.status = Status::MissingMember; out.members.clear(); return out; }
        std::string text;
        if (!api.to_text(p,text) || text.empty()) { out.status = Status::InvalidPuid; out.members.clear(); return out; }
        if (std::find(out.members.begin(),out.members.end(),text)!=out.members.end()) {
            out.status = Status::DuplicateMember; out.members.clear(); return out;
        }
        out.members.push_back(std::move(text));
    }
    // Recheck the count on the same LobbyDetails handle. Shipping EDF does the
    // same defensive pattern around member enumeration; never arm a start gate
    // from a roster that changed while it was being copied.
    if (api.count(lobbyDetailsWrapper) != n) {
        out.status = Status::RosterChanged; out.members.clear(); return out;
    }
    if (std::count(out.members.begin(),out.members.end(),out.owner)!=1) {
        out.status = Status::OwnerNotMember; out.members.clear(); return out;
    }
    out.status = Status::Ok;
    return out;
}

} // namespace edf6ml::admission::nativeroster
