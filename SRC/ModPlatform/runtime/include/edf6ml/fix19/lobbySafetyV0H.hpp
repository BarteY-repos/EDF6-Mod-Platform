#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <windows.h>
#include "hookUtilV0H.hpp"
#include "lobbySafetyCore.hpp"
#include "nativeUiV0I.hpp"

extern "C" {
    void ASMLobbyCreateCapture();
    void ASMLobbyPublicGuard();
    void ASMLobbyRoomSettings();
    void ASMLobbyCampaignCommit();
    void ASMLobbyCampaignField904B();
    void ASMLobbyCampaignField925A();
    void ASMLobbyRoomExitReset();
    void ASMLobbyJoinReset();
    void ASMLobbyRoomEnter();
    void ASMLobbyFinalCampaignCommit();
    void ASMLobbyDLCSelectRequest();
    void ASMLobbyScriptSetModeGate();
    void ASMLobbyAsyncCampaignCommit();

    inline std::uintptr_t lobbyMissionMgrGlobalAddr = 0;
    inline std::uintptr_t lobbyGetOnlineRoomTypeAddr = 0;
    inline std::uintptr_t lobbyPublicZeroBranchAddr = 0;

    inline std::uintptr_t lobbyCreateRetAddr = 0;
    inline std::uintptr_t lobbyPublicRetAddr = 0;
    inline std::uintptr_t lobbySettingsRetAddr = 0;
    inline std::uintptr_t lobbyCampaignRetAddr = 0;
    inline std::uintptr_t lobbyCampaign904BRetAddr = 0;
    inline std::uintptr_t lobbyCampaign925ARetAddr = 0;
    inline std::uintptr_t lobbyRoomExitRetAddr = 0;
    inline std::uintptr_t lobbyJoinRetAddr = 0;
    inline std::uintptr_t lobbyRoomEnterRetAddr = 0;
    inline std::uintptr_t lobbyHUiRoomVtableAddr = 0;
    inline std::uintptr_t lobbyFinalCampaignCommitRetAddr = 0;
    inline std::uintptr_t lobbyDLCSelectRequestRetAddr = 0;
    inline std::uintptr_t lobbyScriptSetModeCallAddr = 0;
    inline std::uintptr_t lobbyScriptSetModeSuccessAddr = 0;
    inline std::uintptr_t lobbyScriptSetModeFalseAddr = 0;
    inline std::uintptr_t lobbyAsyncCampaignCommitRetAddr = 0;
}

namespace mppp::lobby::runtime {
constexpr std::uintptr_t kMissionMgrGlobalRva=0x20B2890;
constexpr std::uintptr_t kActivePackOffset=0x14FD0;
constexpr std::uintptr_t kGetOnlineRoomTypeRva=0xDFFE0;
constexpr std::uintptr_t kPublicZeroBranchRva=0x903018;

constexpr std::uintptr_t kCreateCaptureRva=0x91AA55;
constexpr std::uintptr_t kPublicGuardRva=0x902F8B;
constexpr std::uintptr_t kRoomSettingsRva=0x9234FC;
constexpr std::uintptr_t kCampaignCommitRva=0x925CE6;
constexpr std::uintptr_t kCampaign904BRva=0x904B51;
constexpr std::uintptr_t kCampaign925ARva=0x925A1E;
constexpr std::uintptr_t kRoomExitRva=0x9049BE;
constexpr std::uintptr_t kJoinRva=0x8E69A0;
constexpr std::uintptr_t kRoomEnterRva=0x8F22D6;
constexpr std::uintptr_t kFinalCampaignCommitRva=0x9008F4;
constexpr std::uintptr_t kDLCSelectRequestRva=0x904DE4;
constexpr std::uintptr_t kScriptSetModeGateRva=0x70FABE;
constexpr std::uintptr_t kNativeSetModeFnRva=0xDC460;
constexpr std::uintptr_t kAsyncCampaignCommitRva=0x8ED9DD;
constexpr std::uintptr_t kHUiRoomVtableRva=0x180AC40;

constexpr std::array<std::uint8_t,19> kSigCreateCapture={0x48,0x8b,0x0d,0x34,0x7e,0x79,0x01,0x8b,0x86,0xb0,0x08,0x00,0x00,0x89,0x81,0xd0,0x4f,0x01,0x00};
constexpr std::array<std::uint8_t,14> kSigPublicGuard={0xbf,0xff,0xff,0xff,0xff,0x80,0xbb,0x94,0x09,0x00,0x00,0x00,0x74,0x7f};
constexpr std::array<std::uint8_t,17> kSigRoomSettings={0x8b,0x91,0x40,0x09,0x00,0x00,0x8b,0x89,0x30,0x09,0x00,0x00,0xe8,0xd3,0xca,0x7b,0xff};
constexpr std::array<std::uint8_t,23> kSigCampaignCommit={0x48,0x8b,0x43,0x08,0x8b,0x88,0xb0,0x08,0x00,0x00,0x48,0x8b,0x05,0x99,0xcb,0x78,0x01,0x89,0x88,0xd0,0x4f,0x01,0x00};
constexpr std::array<std::uint8_t,26> kSigCampaign904B={0x48,0x8b,0x05,0x38,0xdd,0x7a,0x01,0x8b,0x4f,0x20,0x0f,0x29,0x74,0x24,0x50,0x0f,0x29,0x7c,0x24,0x40,0x89,0x88,0xd0,0x4f,0x01,0x00};
constexpr std::array<std::uint8_t,26> kSigCampaign925A={0x48,0x8b,0x05,0x6b,0xce,0x78,0x01,0x8b,0x53,0x20,0x0f,0x29,0x74,0x24,0x50,0x0f,0x29,0x7c,0x24,0x40,0x89,0x90,0xd0,0x4f,0x01,0x00};
constexpr std::array<std::uint8_t,16> kSigRoomExit={0x48,0x8b,0x41,0x08,0xb9,0x01,0x00,0x00,0x00,0xc6,0x80,0x70,0x07,0x00,0x00,0x01};
constexpr std::array<std::uint8_t,15> kSigJoin={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x7c,0x24,0x20};
constexpr std::array<std::uint8_t,18> kSigRoomEnter={0x90,0x48,0x8d,0x05,0x62,0x89,0xf1,0x00,0x48,0x89,0x07,0x48,0x8d,0x8f,0x78,0x07,0x00,0x00};
constexpr std::array<std::uint8_t,28> kSigFinalCampaignCommit={
    0x48,0x8b,0x15,0x95,0x1f,0x7b,0x01,
    0x48,0x8b,0x8a,0x48,0x01,0x00,0x00,
    0x48,0x63,0x41,0x08,
    0x8b,0x4c,0x08,0x74,
    0x89,0x8a,0xd0,0x4f,0x01,0x00};
constexpr std::array<std::uint8_t,14> kSigDLCSelectRequest={
    0x48,0x8b,0x49,0x08,
    0x48,0x81,0xc1,0x78,0x07,0x00,0x00,
    0x44,0x8b,0xc7};
constexpr std::array<std::uint8_t,16> kSigScriptSetModeGate={
    0x48,0x8b,0x41,0x20,
    0x4a,0x83,0x3c,0xc0,0x00,
    0x74,0x0c,
    0xe8,0x92,0xc9,0x9c,0xff};
constexpr std::array<std::uint8_t,14> kSigAsyncCampaignCommit={
    0x41,0x89,0x90,0xd0,0x4f,0x01,0x00,
    0x48,0x8b,0x8b,0x50,0x0a,0x00,0x00};

inline PBYTE gEdfBase=nullptr;
inline std::atomic<bool> gHostOwnedLock{false};
inline std::atomic<int> gFamily{int(Family::None)};
inline std::atomic<int> gLastAllowedPack{0};
inline std::atomic<int> gPendingCreatePack{-1};
inline std::atomic<bool> gPendingCreateSurvivedJoin{false};
inline std::atomic<bool> gPublicWarnShown{false};
inline std::atomic<bool> gCampaignWarnShown{false};
inline std::atomic<bool> gSessionContentWarnShown{false};
inline std::atomic<unsigned> gPendingNativeWarnings{0};
constexpr unsigned kPendingPublicWarning=1u<<0;
constexpr unsigned kPendingCampaignWarning=1u<<1;
constexpr unsigned kPendingSessionContentWarning=1u<<2;

inline bool TraceEnabled() noexcept {
    const DWORD a=GetFileAttributesW(L".\\Mods\\MissionBundles\\.trace_lobby_safety");
    return a!=INVALID_FILE_ATTRIBUTES && !(a&FILE_ATTRIBUTE_DIRECTORY);
}
inline void LogLine(const char* line) noexcept {
    if(!TraceEnabled())return;
    CreateDirectoryW(L".\\Mods\\MissionBundles",nullptr);
    CreateDirectoryW(L".\\Mods\\MissionBundles\\_runtime",nullptr);
    HANDLE h=CreateFileW(L".\\Mods\\MissionBundles\\_runtime\\LOBBY_SAFETY_TRACE.tsv",FILE_APPEND_DATA,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return;
    DWORD n=0;WriteFile(h,line,DWORD(std::strlen(line)),&n,nullptr);WriteFile(h,"\r\n",2,&n,nullptr);CloseHandle(h);
}
inline int ActivePack() noexcept {
    if(!gEdfBase)return -1;
    auto mgr=*reinterpret_cast<std::uint8_t**>(gEdfBase+kMissionMgrGlobalRva);
    if(!mgr)return -1;
    const int p=*reinterpret_cast<volatile int*>(mgr+kActivePackOffset);
    return IsKnownPack(p)?p:-1;
}
inline Family DurableFamily() noexcept { return Family(gFamily.load(std::memory_order_acquire)); }
inline bool HostOwnsLock() noexcept { return gHostOwnedLock.load(std::memory_order_acquire); }
inline bool PendingLocalCreateMatches(int pack) noexcept {
    return IsKnownPack(pack) && gPendingCreatePack.load(std::memory_order_acquire)==pack;
}
using ResetObserverFn=void(*)() noexcept;
inline std::atomic<ResetObserverFn> gResetObserver{nullptr};
inline void SetResetObserver(ResetObserverFn fn) noexcept { gResetObserver.store(fn,std::memory_order_release); }
using HostObserverFn=void(*)(bool) noexcept;
inline std::atomic<HostObserverFn> gHostObserver{nullptr};
inline void SetHostObserver(HostObserverFn fn) noexcept {gHostObserver.store(fn,std::memory_order_release);}
using PackTranslatorFn=int(*)(int) noexcept;
inline std::atomic<PackTranslatorFn> gPackTranslator{nullptr};
inline void SetPackTranslator(PackTranslatorFn fn) noexcept { gPackTranslator.store(fn,std::memory_order_release); }
using PackCommitObserverFn=void(*)(int) noexcept;
inline std::atomic<PackCommitObserverFn> gPackCommitObserver{nullptr};
inline void SetPackCommitObserver(PackCommitObserverFn fn) noexcept {gPackCommitObserver.store(fn,std::memory_order_release);}
inline void ObservePublishedPack(int slot) noexcept {if(slot>=0)if(const auto fn=gPackCommitObserver.load(std::memory_order_acquire))fn(slot);}
inline int TranslatePublishedPack(int desired) noexcept {const auto fn=gPackTranslator.load(std::memory_order_acquire);const int out=fn?fn(desired):desired;ObservePublishedPack(out);return out;}
inline Family EffectiveFamily() noexcept {
    const int active=ActivePack();
    const Family durable=DurableFamily();
    // Safety invariant: a vanilla-created room must never remain public if any
    // unknown/later native writer manages to publish a custom pack despite the
    // campaign guard. Keep the durable VANILLA_LOCK for campaign policy, but
    // treat the escaped active pack as MODDED for visibility enforcement.
    if(HostOwnsLock() && durable==Family::Vanilla && FamilyForPack(active)==Family::Modded)
        return Family::Modded;
    return EffectiveVisibilityFamily(HostOwnsLock(),durable,active);
}
inline void NormalizeVisibilitySnapshot(int roomType,int inviteType) noexcept {
    if(!gEdfBase)return;
    auto mgr=*reinterpret_cast<std::uint8_t**>(gEdfBase+kMissionMgrGlobalRva);
    if(!mgr)return;
    *reinterpret_cast<volatile int*>(mgr+0x14C5C)=roomType;
    *reinterpret_cast<volatile int*>(mgr+0x14C6C)=inviteType;
}
inline void QueueWarningOnce(std::atomic<bool>& latch,unsigned bit) noexcept {
    bool expected=false;
    if(latch.compare_exchange_strong(expected,true,std::memory_order_acq_rel))
        gPendingNativeWarnings.fetch_or(bit,std::memory_order_acq_rel);
}
inline void PublicWarning() noexcept {QueueWarningOnce(gPublicWarnShown,kPendingPublicWarning);}
inline void CampaignWarning() noexcept {QueueWarningOnce(gCampaignWarnShown,kPendingCampaignWarning);}
inline void SessionContentWarning() noexcept {QueueWarningOnce(gSessionContentWarnShown,kPendingSessionContentWarning);}
inline void ClearSessionContentWarning() noexcept {
    gSessionContentWarnShown.store(false,std::memory_order_release);
    gPendingNativeWarnings.fetch_and(~kPendingSessionContentWarning,std::memory_order_acq_rel);
}
inline const wchar_t* WarningText(unsigned bit) noexcept {
    if(bit==kPendingCampaignWarning)
        return L"This lobby was created for vanilla EDF6.\n\nCreate a new lobby before switching to a custom MissionPack.";
    if(bit==kPendingPublicWarning)
        return L"Custom MissionPack lobbies cannot use public/list-visible room modes.\n\nThe lobby was kept private using 'Friends of participating members/invite only'.\nCreate a new vanilla EDF6 lobby if you want public visibility.";
    if(bit==kPendingSessionContentWarning)
        return L"The lobby uses a custom MissionPack that could not be mapped to a unique local mod.\n\nInstall the same mod and version as the host, then leave and rejoin or recreate the lobby.";
    return nullptr;
}
// Presentation is deliberately pumped only from proven synchronous UI seams.
// Async/network defense paths may queue a warning but never instantiate HUi objects.
inline bool TryPresentWarning(unsigned bit) noexcept {
    const unsigned known=kPendingPublicWarning|kPendingCampaignWarning|kPendingSessionContentWarning;
    if((bit&known)==0 || (bit&~known)!=0)return false;
    const unsigned pending=gPendingNativeWarnings.load(std::memory_order_acquire);
    if((pending&bit)==0)return false;
    const wchar_t* text=WarningText(bit);
    if(!text)return false;
    if(!mppp::nativeui::ShowMessageBox(text))return false;
    gPendingNativeWarnings.fetch_and(~bit,std::memory_order_acq_rel);
    return true;
}
inline bool TryPresentPendingWarning() noexcept {
    const unsigned pending=gPendingNativeWarnings.load(std::memory_order_acquire);
    if(!pending)return false;
    const unsigned bit=(pending&kPendingSessionContentWarning)?kPendingSessionContentWarning:
        ((pending&kPendingCampaignWarning)?kPendingCampaignWarning:kPendingPublicWarning);
    return TryPresentWarning(bit);
}
inline void ResetLocalLock(const char* reason,bool clearPendingCreate=true) noexcept {
    const bool wasHost=gHostOwnedLock.exchange(false,std::memory_order_acq_rel);
    if(const auto observer=gHostObserver.load(std::memory_order_acquire))observer(false);
    const Family old=Family(gFamily.exchange(int(Family::None),std::memory_order_acq_rel));
    gLastAllowedPack.store(0,std::memory_order_release);
    if(clearPendingCreate){
        gPendingCreatePack.store(-1,std::memory_order_release);
        gPendingCreateSurvivedJoin.store(false,std::memory_order_release);
    }
    gPublicWarnShown.store(false,std::memory_order_release);
    gCampaignWarnShown.store(false,std::memory_order_release);
    gSessionContentWarnShown.store(false,std::memory_order_release);
    gPendingNativeWarnings.store(0,std::memory_order_release);
    if(wasHost||old!=Family::None){char line[160];std::snprintf(line,sizeof(line),"RESET_LOCK\treason=%s\tpending_preserved=%d",reason?reason:"unknown",clearPendingCreate?0:1);LogLine(line);}
    if(const auto observer=gResetObserver.load(std::memory_order_acquire))observer();
}
inline void ResetJoinLock() noexcept {
    const int pending=gPendingCreatePack.load(std::memory_order_acquire);
    const bool already=gPendingCreateSurvivedJoin.load(std::memory_order_acquire);
    const int active=ActivePack();
    const bool preserve=mppp::lobby::PreservePendingLocalCreateAcrossJoin(pending,already);
    if(preserve){
        gPendingCreateSurvivedJoin.store(true,std::memory_order_release);
        char line[176];std::snprintf(line,sizeof(line),"ROOM_JOIN_PRESERVE_CREATE_ONESHOT\tpending=%d\tactive=%d",pending,active);LogLine(line);
    }else if(IsKnownPack(pending)){
        char line[176];std::snprintf(line,sizeof(line),"ROOM_JOIN_CLEAR_CREATE\tpending=%d\tactive=%d\talready_preserved=%d",pending,active,already?1:0);LogLine(line);
    }
    ResetLocalLock("room_join",!preserve);
}
// EDF+0x91AA55 is a pre-create selected-pack commit, not proof that a room
// already exists. Runtime FIX8 therefore stages the local selection only.
// A durable host lock is activated later from a room-confirmed seam.
inline void StageLocalCreatePack(int pack) noexcept {
    if(HostOwnsLock()) return;
    if(!IsKnownPack(pack)){
        gPendingCreatePack.store(-1,std::memory_order_release);
        gPendingCreateSurvivedJoin.store(false,std::memory_order_release);
        return;
    }
    gPendingCreateSurvivedJoin.store(false,std::memory_order_release);
    gPendingCreatePack.store(pack,std::memory_order_release);
    char line[112];std::snprintf(line,sizeof(line),"STAGE_CREATE_PACK\tpack=%d\toneshoot=armed",pack);LogLine(line);
}
inline bool ConfirmPendingLocalLobby(const char* source) noexcept {
    if(HostOwnsLock()) return true;
    const int pending=gPendingCreatePack.exchange(-1,std::memory_order_acq_rel);
    const bool survivedJoin=gPendingCreateSurvivedJoin.exchange(false,std::memory_order_acq_rel);
    const int active=ActivePack();
    if(!mppp::lobby::ConfirmPendingLocalCreateAtRoomEnter(pending,active,survivedJoin)){
        if(IsKnownPack(pending)){
            char line[192];std::snprintf(line,sizeof(line),"CREATE_CONFIRM_REJECT\tpending=%d\tactive=%d\tsurvived_join=%d\tsource=%s",pending,active,survivedJoin?1:0,source?source:"unknown");LogLine(line);
        }
        return false;
    }
    const int pack=pending;
    const Family f=FamilyForPack(pack);
    if(f==Family::None) return false;
    gLastAllowedPack.store(pack,std::memory_order_release);
    gPublicWarnShown.store(false,std::memory_order_release);
    gCampaignWarnShown.store(false,std::memory_order_release);
    ClearSessionContentWarning();
    gFamily.store(int(f),std::memory_order_release);
    gHostOwnedLock.store(true,std::memory_order_release);
    if(const auto observer=gHostObserver.load(std::memory_order_acquire))observer(true);
    char line[176];std::snprintf(line,sizeof(line),"NEW_LOBBY_CONFIRMED\tpack=%d\tpending=%d\tfamily=%s\tsource=%s",pack,pending,f==Family::Modded?"MODDED_LOCK":"VANILLA_LOCK",source?source:"unknown");LogLine(line);
    return true;
}

inline void TraceSessionTranslate(int desired,bool hostOwns,bool pendingCreate,
                                  bool mapValid,int hostSlot,int localSlot,int result) noexcept {
    char line[256];
    std::snprintf(line,sizeof(line),
        "SESSION_TRANSLATE\tdesired=%d\thost_owned=%d\tpending_create=%d\tmap_valid=%d\thost=%d\tlocal=%d\tresult=%d\tactive=%d",
        desired,hostOwns?1:0,pendingCreate?1:0,mapValid?1:0,hostSlot,localSlot,result,ActivePack());
    LogLine(line);
}

inline void EnforceCampaignField(void* obj,std::size_t offset) noexcept {
    if(!obj||!HostOwnsLock())return;
    auto* p=static_cast<std::uint8_t*>(obj);
    const int desired=*reinterpret_cast<volatile int*>(p+offset);
    if(!IsKnownPack(desired))return;
    const int last=gLastAllowedPack.load(std::memory_order_acquire);
    const auto d=EnforceCampaign(true,DurableFamily(),desired,last);
    if(!d.allow){
        char line[128];std::snprintf(line,sizeof(line),"BLOCK_CAMPAIGN\tdesired=%d\tkept=%d",desired,d.effectivePack);LogLine(line);
        *reinterpret_cast<volatile int*>(p+offset)=d.effectivePack;CampaignWarning();return;
    }
    gLastAllowedPack.store(desired,std::memory_order_release);
    gCampaignWarnShown.store(false,std::memory_order_release);
}

inline int RetainedVanillaPack() noexcept;
struct ModeIdentity { int pack=-1; int type=-1; bool valid=false; };
inline ModeIdentity ModeIdentityForOuterIndex(void* missionMgr,int index) noexcept {
    ModeIdentity out{};
    if(!missionMgr || index<0) return out;
    auto* mgr=static_cast<std::uint8_t*>(missionMgr);
    const auto count=*reinterpret_cast<volatile std::uint64_t*>(mgr+0x30);
    if(static_cast<std::uint64_t>(index)>=count) return out;
    auto** outerArray=*reinterpret_cast<std::uint8_t***>(mgr+0x20);
    if(!outerArray) return out;
    auto* outer=outerArray[index];
    if(!outer) return out;
    auto* mode=*reinterpret_cast<std::uint8_t**>(outer+0x10);
    if(!mode) return out;
    const int selected=*reinterpret_cast<volatile int*>(mode+0x8);
    // Mirrors canonical EDF+0xDBD00: selected offset indexes the active row.
    out.pack=*reinterpret_cast<volatile int*>(mode+selected+0x74);
    out.type=*reinterpret_cast<volatile int*>(mode+selected+0x80);
    out.valid=IsKnownPack(out.pack);
    return out;
}
// FIX16 primary seam: the script-facing bool SetMode(int) wrapper has already
// validated its MissionMgr pointer and reaches EDF+0x70FABE before it calls
// MissionMgr::SetMode.  For a locally-owned VANILLA_LOCK custom selection we
// reject the wrapper call outright.  No native SetMode call, model mutation,
// mode-change event, or HUiRoom request is produced by the veto path.
inline bool BlockScriptSetMode(void* missionMgr,int desiredIndex) noexcept {
    if(!missionMgr || !HostOwnsLock() || DurableFamily()!=Family::Vanilla)
        return false;
    const ModeIdentity desired=ModeIdentityForOuterIndex(missionMgr,desiredIndex);
    if(!desired.valid || !IsModdedPack(desired.pack)) return false;
    const int keep=RetainedVanillaPack();
    gLastAllowedPack.store(keep,std::memory_order_release);
    char line[176];std::snprintf(line,sizeof(line),
        "BLOCK_SCRIPT_SETMODE\tdesired_index=%d\tdesired_pack=%d\tkept_pack=%d\tnative_setmode_calls=0",
        desiredIndex,desired.pack,keep);LogLine(line);
    CampaignWarning();
    return true;
}
inline int RetainedVanillaPack() noexcept {
    int keep=ActivePack();
    if(FamilyForPack(keep)!=Family::Vanilla)
        keep=gLastAllowedPack.load(std::memory_order_acquire);
    if(FamilyForPack(keep)!=Family::Vanilla) keep=0;
    return keep;
}
// FIX16 request defense does not call MissionMgr::SetMode and does not mutate MissionMgr/ModeList.
// The native HUiRoom callback has already loaded the selected MissionPack into EDI
// at EDF+0x904DE4. We replace only that request-local value. Native code then uses
// its own resolver (0x9542B0) and normal request builder (0x9002D0), so the veto
// stays inside the game's existing request/response lifecycle.
inline int FilterDLCSelectRequestPack(int desired) noexcept {
    if(!IsKnownPack(desired)) return desired;
    if(!HostOwnsLock() || DurableFamily()!=Family::Vanilla || !IsModdedPack(desired))
        return desired;
    const int keep=RetainedVanillaPack();
    gLastAllowedPack.store(keep,std::memory_order_release);
    char line[176];std::snprintf(line,sizeof(line),
        "NORMALIZE_DLCSELECT_REQUEST\tdesired=%d\tkept=%d\tnative_request=sent",desired,keep);LogLine(line);
    CampaignWarning();
    return keep;
}

inline int FilterAsyncCampaignCommit(int desired) noexcept {
    if(!IsKnownPack(desired)) return desired;
    if(!HostOwnsLock()) return desired;
    if(DurableFamily()==Family::Vanilla && IsModdedPack(desired)){
        const int keep=RetainedVanillaPack();
        gLastAllowedPack.store(keep,std::memory_order_release);
        char line[160];std::snprintf(line,sizeof(line),
            "BLOCK_ASYNC_COMMIT\tdesired=%d\tkept=%d",desired,keep);LogLine(line);
        CampaignWarning();
        return keep;
    }
    gLastAllowedPack.store(desired,std::memory_order_release);
    return desired;
}

inline int FilterFinalCampaignCommit(int desired) noexcept {
    if(!IsKnownPack(desired)) return desired;
    if(!HostOwnsLock()) return desired;
    const Family durable=DurableFamily();
    if(durable==Family::Vanilla && IsModdedPack(desired)){
        int keep=ActivePack();
        if(FamilyForPack(keep)!=Family::Vanilla)
            keep=gLastAllowedPack.load(std::memory_order_acquire);
        if(FamilyForPack(keep)!=Family::Vanilla) keep=0;
        char line[144];std::snprintf(line,sizeof(line),"BLOCK_FINAL_COMMIT\tdesired=%d\tkept=%d",desired,keep);LogLine(line);
        gLastAllowedPack.store(keep,std::memory_order_release);
        CampaignWarning();
        return keep;
    }
    gLastAllowedPack.store(desired,std::memory_order_release);
    gCampaignWarnShown.store(false,std::memory_order_release);
    return desired;
}

template<size_t N> inline bool Exact(PBYTE b,std::uintptr_t rva,const std::array<std::uint8_t,N>& sig) noexcept {
    return b && std::memcmp(b+rva,sig.data(),N)==0;
}
inline bool ValidateSites(PBYTE b) noexcept {
    if(!mppp::nativeui::ValidateSites(b))return false;
    return Exact(b,kCreateCaptureRva,kSigCreateCapture)&&Exact(b,kFinalCampaignCommitRva,kSigFinalCampaignCommit)&&Exact(b,kDLCSelectRequestRva,kSigDLCSelectRequest)&&Exact(b,kScriptSetModeGateRva,kSigScriptSetModeGate)&&Exact(b,kAsyncCampaignCommitRva,kSigAsyncCampaignCommit)&&
           Exact(b,kPublicGuardRva,kSigPublicGuard)&&
           Exact(b,kRoomSettingsRva,kSigRoomSettings)&&Exact(b,kCampaignCommitRva,kSigCampaignCommit)&&
           Exact(b,kCampaign904BRva,kSigCampaign904B)&&Exact(b,kCampaign925ARva,kSigCampaign925A)&&
           Exact(b,kRoomExitRva,kSigRoomExit)&&Exact(b,kJoinRva,kSigJoin)&&Exact(b,kRoomEnterRva,kSigRoomEnter);
}
inline void PrepareAddresses(PBYTE b) noexcept {
    gEdfBase=b;
    mppp::nativeui::Prepare(b);
    lobbyMissionMgrGlobalAddr=reinterpret_cast<std::uintptr_t>(b+kMissionMgrGlobalRva);
    lobbyGetOnlineRoomTypeAddr=reinterpret_cast<std::uintptr_t>(b+kGetOnlineRoomTypeRva);
    lobbyPublicZeroBranchAddr=reinterpret_cast<std::uintptr_t>(b+kPublicZeroBranchRva);
    lobbyCreateRetAddr=reinterpret_cast<std::uintptr_t>(b+kCreateCaptureRva+kSigCreateCapture.size());
    lobbyPublicRetAddr=reinterpret_cast<std::uintptr_t>(b+kPublicGuardRva+kSigPublicGuard.size());
    lobbySettingsRetAddr=reinterpret_cast<std::uintptr_t>(b+kRoomSettingsRva+kSigRoomSettings.size());
    lobbyCampaignRetAddr=reinterpret_cast<std::uintptr_t>(b+kCampaignCommitRva+kSigCampaignCommit.size());
    lobbyCampaign904BRetAddr=reinterpret_cast<std::uintptr_t>(b+kCampaign904BRva+kSigCampaign904B.size());
    lobbyCampaign925ARetAddr=reinterpret_cast<std::uintptr_t>(b+kCampaign925ARva+kSigCampaign925A.size());
    lobbyRoomExitRetAddr=reinterpret_cast<std::uintptr_t>(b+kRoomExitRva+kSigRoomExit.size());
    lobbyJoinRetAddr=reinterpret_cast<std::uintptr_t>(b+kJoinRva+kSigJoin.size());
    lobbyRoomEnterRetAddr=reinterpret_cast<std::uintptr_t>(b+kRoomEnterRva+kSigRoomEnter.size());
    lobbyHUiRoomVtableAddr=reinterpret_cast<std::uintptr_t>(b+kHUiRoomVtableRva);
    lobbyFinalCampaignCommitRetAddr=reinterpret_cast<std::uintptr_t>(b+kFinalCampaignCommitRva+kSigFinalCampaignCommit.size());
    lobbyDLCSelectRequestRetAddr=reinterpret_cast<std::uintptr_t>(b+kDLCSelectRequestRva+kSigDLCSelectRequest.size());
    lobbyScriptSetModeCallAddr=reinterpret_cast<std::uintptr_t>(b+kNativeSetModeFnRva);
    lobbyScriptSetModeSuccessAddr=reinterpret_cast<std::uintptr_t>(b+0x70FACE);
    lobbyScriptSetModeFalseAddr=reinterpret_cast<std::uintptr_t>(b+0x70FAD5);
    lobbyAsyncCampaignCommitRetAddr=reinterpret_cast<std::uintptr_t>(b+kAsyncCampaignCommitRva+kSigAsyncCampaignCommit.size());
}
inline bool InstallIntoTransaction(PBYTE b,mppp::hook::Transaction& tx) noexcept {
    PrepareAddresses(b);
    return mppp::hook::ApplyAbsoluteJump(tx,b+kCreateCaptureRva,reinterpret_cast<std::uintptr_t>(ASMLobbyCreateCapture),kSigCreateCapture.size())&&
           mppp::hook::ApplyAbsoluteJump(tx,b+kDLCSelectRequestRva,reinterpret_cast<std::uintptr_t>(ASMLobbyDLCSelectRequest),kSigDLCSelectRequest.size())&&
           mppp::hook::ApplyAbsoluteJump(tx,b+kScriptSetModeGateRva,reinterpret_cast<std::uintptr_t>(ASMLobbyScriptSetModeGate),kSigScriptSetModeGate.size())&&
           mppp::hook::ApplyAbsoluteJump(tx,b+kAsyncCampaignCommitRva,reinterpret_cast<std::uintptr_t>(ASMLobbyAsyncCampaignCommit),kSigAsyncCampaignCommit.size())&&
           mppp::hook::ApplyAbsoluteJump(tx,b+kFinalCampaignCommitRva,reinterpret_cast<std::uintptr_t>(ASMLobbyFinalCampaignCommit),kSigFinalCampaignCommit.size())&&
           mppp::hook::ApplyAbsoluteJump(tx,b+kPublicGuardRva,reinterpret_cast<std::uintptr_t>(ASMLobbyPublicGuard),kSigPublicGuard.size())&&
           mppp::hook::ApplyAbsoluteJump(tx,b+kRoomSettingsRva,reinterpret_cast<std::uintptr_t>(ASMLobbyRoomSettings),kSigRoomSettings.size())&&
           mppp::hook::ApplyAbsoluteJump(tx,b+kCampaignCommitRva,reinterpret_cast<std::uintptr_t>(ASMLobbyCampaignCommit),kSigCampaignCommit.size())&&
           mppp::hook::ApplyAbsoluteJump(tx,b+kCampaign904BRva,reinterpret_cast<std::uintptr_t>(ASMLobbyCampaignField904B),kSigCampaign904B.size())&&
           mppp::hook::ApplyAbsoluteJump(tx,b+kCampaign925ARva,reinterpret_cast<std::uintptr_t>(ASMLobbyCampaignField925A),kSigCampaign925A.size())&&
           mppp::hook::ApplyAbsoluteJump(tx,b+kRoomExitRva,reinterpret_cast<std::uintptr_t>(ASMLobbyRoomExitReset),kSigRoomExit.size())&&
           mppp::hook::ApplyAbsoluteJump(tx,b+kJoinRva,reinterpret_cast<std::uintptr_t>(ASMLobbyJoinReset),kSigJoin.size())&&
           mppp::hook::ApplyAbsoluteJump(tx,b+kRoomEnterRva,reinterpret_cast<std::uintptr_t>(ASMLobbyRoomEnter),kSigRoomEnter.size());
}
} // namespace mppp::lobby::runtime


extern "C" int __fastcall hook_lobbyDLCSelectRequest(int desiredPack){auto r=mppp::lobby::runtime::FilterDLCSelectRequestPack(desiredPack);mppp::lobby::runtime::ObservePublishedPack(r);mppp::lobby::runtime::TryPresentPendingWarning();return r;}
extern "C" bool __fastcall hook_lobbyScriptSetModeGate(void* missionMgr,int desiredIndex){const bool blocked=mppp::lobby::runtime::BlockScriptSetMode(missionMgr,desiredIndex);if(blocked){mppp::lobby::runtime::TryPresentPendingWarning();return true;}const auto desired=mppp::lobby::runtime::ModeIdentityForOuterIndex(missionMgr,desiredIndex);if(desired.valid)mppp::lobby::runtime::ObservePublishedPack(desired.pack);return false;}
extern "C" int __fastcall hook_lobbyAsyncCampaignCommit(int desiredPack){return mppp::lobby::runtime::TranslatePublishedPack(mppp::lobby::runtime::FilterAsyncCampaignCommit(desiredPack));}
extern "C" int __fastcall hook_lobbyFinalCampaignCommit(int desiredPack){
    return mppp::lobby::runtime::TranslatePublishedPack(mppp::lobby::runtime::FilterFinalCampaignCommit(desiredPack));
}
extern "C" int __fastcall hook_lobbyTranslatePublishedPack(int desiredPack){return mppp::lobby::runtime::TranslatePublishedPack(desiredPack);}
extern "C" void __fastcall hook_lobbyCreateCapture(int desiredPack){mppp::lobby::runtime::StageLocalCreatePack(desiredPack);mppp::lobby::runtime::ObservePublishedPack(desiredPack);}
extern "C" void __fastcall hook_lobbyPublicGuard(void* roomMgr){
    using namespace mppp::lobby;using namespace mppp::lobby::runtime;
    if(!roomMgr)return;
    auto* p=static_cast<std::uint8_t*>(roomMgr);
    // +0x994 is native RoomInfo_RoomType presence/state at this seam, not a
    // lifecycle proof.  Durable ownership is established only by HUiRoom enter.
    if(*reinterpret_cast<volatile std::uint8_t*>(p+0x994)==0)return;
    const Family f=EffectiveFamily();if(f!=Family::Modded)return;
    const int room=*reinterpret_cast<volatile int*>(p+0x998),invite=*reinterpret_cast<volatile int*>(p+0x99c);
    const auto d=EnforceVisibility(f,room,invite);
    if(d.changed){
        char line[128];std::snprintf(line,sizeof(line),"NORMALIZE_VISIBILITY\tsource=room_manager\tfrom=%d,%d\tto=1,2",room,invite);LogLine(line);
        *reinterpret_cast<volatile int*>(p+0x998)=d.roomType;
        *reinterpret_cast<volatile int*>(p+0x99c)=d.inviteType;
        NormalizeVisibilitySnapshot(d.roomType,d.inviteType);
        PublicWarning();
        // FIX18: EDF+0x902B30 is a synchronous HUiRoom refresh reached only
        // from the HUiRoom UI update path at EDF+0x8FFE67 (flag +0x7A8 bit 2).
        // Present the public-visibility normalization here, at the same UI
        // refresh that applies it, so the warning cannot leak into a later
        // unrelated SetMode/DLC action. If HUi is temporarily unavailable,
        // TryPresentPendingWarning leaves the pending bit set for a later
        // qualified synchronous UI pump.
        TryPresentWarning(kPendingPublicWarning);
    }
}
extern "C" void __fastcall hook_lobbyRoomSettings(void* ui){
    using namespace mppp::lobby;using namespace mppp::lobby::runtime;
    if(!ui)return;
    const Family f=EffectiveFamily();
    if(f!=Family::Modded)return;
    auto* p=static_cast<std::uint8_t*>(ui);
    const int room=*reinterpret_cast<volatile int*>(p+0x930),invite=*reinterpret_cast<volatile int*>(p+0x940);
    const auto d=EnforceVisibility(f,room,invite);
    if(d.changed){char line[128];std::snprintf(line,sizeof(line),"NORMALIZE_VISIBILITY\tsource=room_settings\tfrom=%d,%d\tto=1,2",room,invite);LogLine(line);*reinterpret_cast<volatile int*>(p+0x930)=d.roomType;*reinterpret_cast<volatile int*>(p+0x940)=d.inviteType;NormalizeVisibilitySnapshot(d.roomType,d.inviteType);PublicWarning();}
    TryPresentPendingWarning();
}
extern "C" void __fastcall hook_lobbyCampaignCommit(void* ui){mppp::lobby::runtime::EnforceCampaignField(ui,0x8b0);}
extern "C" void __fastcall hook_lobbyCampaignField904B(void* obj){mppp::lobby::runtime::EnforceCampaignField(obj,0x20);}
extern "C" void __fastcall hook_lobbyCampaignField925A(void* obj){mppp::lobby::runtime::EnforceCampaignField(obj,0x20);}
extern "C" void __fastcall hook_lobbyRoomEnter(){mppp::lobby::runtime::ConfirmPendingLocalLobby("hui_room_ctor");}
extern "C" void __fastcall hook_lobbyRoomExitReset(){mppp::lobby::runtime::ResetLocalLock("room_exit");}
extern "C" void __fastcall hook_lobbyJoinReset(){mppp::lobby::runtime::ResetJoinLock();}
