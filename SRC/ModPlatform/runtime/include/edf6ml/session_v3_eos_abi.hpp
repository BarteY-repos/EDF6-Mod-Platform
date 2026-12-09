#pragma once
// HF20 EOS ABI subset proven from the canonical EDF6 shipping call sites.
// No EOS SDK header dependency; these are the exact option layouts needed by
// the dormant V3 bridge. Pointer types remain opaque.
#include <cstddef>
#include <cstdint>

#if defined(_WIN32)
#define EDF6ML_SESSION_CDECL __cdecl
#else
#define EDF6ML_SESSION_CDECL
#endif

namespace edf6ml::sessionv3::eosabi {
struct LobbyCopyDetailsOptions {
    std::int32_t ApiVersion=1;
    std::uint32_t pad=0;
    const char* LobbyId=nullptr;
    void* LocalUserId=nullptr;
};
static_assert(sizeof(LobbyCopyDetailsOptions)==0x18);
static_assert(offsetof(LobbyCopyDetailsOptions,LobbyId)==0x08);
static_assert(offsetof(LobbyCopyDetailsOptions,LocalUserId)==0x10);

struct LobbyDetailsCountOptions { std::int32_t ApiVersion=1; };
static_assert(sizeof(LobbyDetailsCountOptions)==4);
struct LobbyDetailsMemberOptions { std::int32_t ApiVersion=1; std::uint32_t MemberIndex=0; };
static_assert(sizeof(LobbyDetailsMemberOptions)==8);
struct LobbyDetailsOwnerOptions { std::int32_t ApiVersion=1; };
static_assert(sizeof(LobbyDetailsOwnerOptions)==4);


struct P2pSendOptions {
    std::int32_t ApiVersion=3; std::uint32_t pad0=0;
    void* LocalUserId=nullptr; void* RemoteUserId=nullptr; const void* SocketId=nullptr;
    std::uint8_t Channel=0; std::uint8_t pad1[3]{}; std::uint32_t DataLengthBytes=0;
    const void* Data=nullptr; std::int32_t bAllowDelayedDelivery=0; std::int32_t Reliability=1;
    std::int32_t bDisableAutoAcceptConnection=1; std::uint32_t pad2=0;
};
static_assert(sizeof(P2pSendOptions)==0x40);
static_assert(offsetof(P2pSendOptions,LocalUserId)==0x08);
static_assert(offsetof(P2pSendOptions,RemoteUserId)==0x10);
static_assert(offsetof(P2pSendOptions,SocketId)==0x18);
static_assert(offsetof(P2pSendOptions,Channel)==0x20);
static_assert(offsetof(P2pSendOptions,DataLengthBytes)==0x24);
static_assert(offsetof(P2pSendOptions,Data)==0x28);
static_assert(offsetof(P2pSendOptions,Reliability)==0x34);
struct P2pAcceptOptions { std::int32_t ApiVersion=1;std::uint32_t pad0=0;void* LocalUserId=nullptr;void* RemoteUserId=nullptr;const void* SocketId=nullptr; };
static_assert(sizeof(P2pAcceptOptions)==0x20);

using CopyLobbyDetailsFn = int (EDF6ML_SESSION_CDECL*)(void* lobby,const LobbyCopyDetailsOptions*,void** outDetails);
using GetMemberCountFn = std::uint32_t (EDF6ML_SESSION_CDECL*)(void* details,const LobbyDetailsCountOptions*);
using GetMemberByIndexFn = void* (EDF6ML_SESSION_CDECL*)(void* details,const LobbyDetailsMemberOptions*);
using GetLobbyOwnerFn = void* (EDF6ML_SESSION_CDECL*)(void* details,const LobbyDetailsOwnerOptions*);
using ReleaseLobbyDetailsFn = void (EDF6ML_SESSION_CDECL*)(void* details);
using ProductUserIdFromStringFn = void* (EDF6ML_SESSION_CDECL*)(const char* text);
using ProductUserIdIsValidFn = int (EDF6ML_SESSION_CDECL*)(void* puid);
using ProductUserIdToStringFn = int (EDF6ML_SESSION_CDECL*)(void* puid,char* out,std::int32_t* inoutLen);
using P2pSendFn = int (EDF6ML_SESSION_CDECL*)(void* p2p,const P2pSendOptions*);
using P2pAcceptFn = int (EDF6ML_SESSION_CDECL*)(void* p2p,const P2pAcceptOptions*);
inline constexpr int kSuccess=0;
inline constexpr int kNoConnection=1;
} // namespace edf6ml::sessionv3::eosabi
#undef EDF6ML_SESSION_CDECL
