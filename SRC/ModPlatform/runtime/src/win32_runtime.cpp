#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <limits>
#include <string>
#include <string_view>
#include <vector>
#include "edf6ml/bootstrap_state.hpp"
#include "edf6ml/smoke_profile.hpp"
#include "edf6ml/absolute_jump.hpp"
#include "edf6ml/PluginAPI_legacy.h"
#include "edf6ml/cri_path.hpp"
#include "edf6ml/resource_index.hpp"
#include "edf6ml/resource_map.hpp"
#include "edf6ml/core_api.hpp"
#include "edf6ml/legacy_plugin_host.hpp"
#include "edf6ml/managed_plan.hpp"
#include "edf6ml/music_banks.hpp"
#include "edf6ml/plugin_ownership_policy.hpp"
#include "edf6ml/patcher_runtime_status.hpp"
#include "edf6ml/mission_scope.hpp"
#include "edf6ml/session_runtime.hpp"
#include "edf6ml/session_v3_event_runtime.hpp"
#include "edf6ml/session_legacy_config.hpp"
#include "edf6ml/session_v3_eos_adapter.hpp"
#include "edf6ml/session_v3_feature_flag.hpp"
#include "edf6ml/session_v3_native_adapter.hpp"
#include "edf6ml/configless_scope.hpp"
#include "edf6ml/dialog_list_limit.hpp"
#include "edf6ml/dialog_list_mouse.hpp"
#include "edf6ml/hook_transaction.hpp"
#include "edf6ml/sha256_tiny.hpp"
#include "edf6ml/source_snapshot.hpp"
#include "edf6ml/fix19/lobbySafetyV0H.hpp"
// BUILD.ps1 generates edf6ml_build_id.h (version, commit); other builds stay "unversioned".
#if __has_include("edf6ml_build_id.h")
#include "edf6ml_build_id.h"
#endif
#ifndef EDF6ML_BUILD_ID
#define EDF6ML_BUILD_ID "unversioned"
#endif

extern "C" bool edf6mlWinmmProxyInit() noexcept;

namespace edf6ml::win32 {
using namespace edf6ml::runtime;
static_assert(sizeof(::PluginInfo)==sizeof(edf6ml::legacy::PluginInfo));
static_assert(offsetof(::PluginInfo,infoVersion)==offsetof(edf6ml::legacy::PluginInfo,infoVersion));
static_assert(offsetof(::PluginInfo,name)==offsetof(edf6ml::legacy::PluginInfo,name));
static_assert(offsetof(::PluginInfo,version)==offsetof(edf6ml::legacy::PluginInfo,version));
constexpr std::uintptr_t kCriOpenRva=0x741C0;
constexpr std::uintptr_t kOnBootRva=0x707130;
constexpr std::uintptr_t kOnBootNativeSlotRva=0x20B3708;
constexpr std::uintptr_t kMissionMgrGlobalRva=0x20B2890;
constexpr std::uintptr_t kActivePackOffset=0x14FD0;
constexpr std::uintptr_t kSelectedModeOffset=0x38;
constexpr std::uintptr_t kLoadConfigRva=0xDA8E0;
constexpr std::uintptr_t kConfigInitHookRva=0xD66CA;
constexpr std::uintptr_t kConfigReloadHookRva=0xDB65B;
constexpr std::uintptr_t kMissionPackVerifyRva=0xD92B0;
constexpr std::uintptr_t kMissionPackNameRva=0xE3F80;
constexpr std::uintptr_t kSessionOwnerObserveRva=0x12BDF22;
constexpr std::uintptr_t kSessionOwnerHelperRva=0x12AEBD0;
constexpr std::uintptr_t kExecScopeCommit708ARva=0x708A06;
constexpr std::uintptr_t kExecScopeCommit70C3Rva=0x70C331;
constexpr std::uintptr_t kSessionUserSyncRva=0x79155C;
constexpr std::uintptr_t kSessionMissionStartRva=0x904810;
constexpr std::uintptr_t kSessionPuidToStringIatRva=0x17550A0;
constexpr std::uintptr_t kSessionPuidFromStringIatRva=0x17550A8;
constexpr std::uintptr_t kSessionLobbyOwnerIatRva=0x1755120;
constexpr std::uintptr_t kSessionLobbyCountIatRva=0x1755138;
constexpr std::uintptr_t kSessionLobbyMemberIatRva=0x1755140;
constexpr std::uintptr_t kSessionLobbyCopyIatRva=0x17551D8;
constexpr std::uintptr_t kSessionPuidIsValidIatRva=0x1755298;
constexpr std::uintptr_t kSessionLobbyReleaseIatRva=0x1755318;
constexpr std::uintptr_t kSessionReceiveIatRva=0x1755058;
constexpr std::uintptr_t kSessionReadyWaitRva=0x8FD8F0;
// Canonical +0x12C8BC0 hard-codes EOS Channel=0; its fifth argument is
// EOS_EPacketReliability, not a channel selector.  R25C therefore calls the
// EOS SendPacket IAT directly with an explicitly constructed options block.
constexpr std::uintptr_t kSessionEosSendIatRva=0x1755050;
constexpr std::uintptr_t kSessionEosAcceptIatRva=0x17553F8;
constexpr std::array<std::uint8_t,17> kCriPrologue={0x48,0x89,0x5c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x55,0x57,0x41,0x56,0x48,0x8b,0xec};
constexpr std::array<std::uint8_t,16> kOnBootPrologue={0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0x0d,0xcb,0xc5,0x9a,0x01,0x48,0x85,0xc9};
constexpr std::array<std::uint8_t,14> kConfigInitPrologue={0x48,0x8d,0x54,0x24,0x58,0x49,0x8b,0xce,0xe8,0x09,0x42,0x00,0x00,0x90};
constexpr std::array<std::uint8_t,15> kConfigReloadPrologue={0x48,0x8d,0x54,0x24,0x20,0x48,0x8b,0xcf,0xe8,0x78,0xf2,0xff,0xff,0x84,0xc0};
constexpr std::array<std::uint8_t,18> kMissionPackVerifyPrologue={0x4c,0x8b,0x81,0xe0,0x00,0x00,0x00,0x49,0x8b,0xc8,0x49,0x8b,0x40,0x08,0x80,0x78,0x19,0x00};
constexpr std::array<std::uint8_t,18> kMissionPackNamePrologue={0x48,0x83,0xec,0x28,0x48,0xc7,0x04,0x24,0x00,0x00,0x00,0x00,0x48,0x8d,0x05,0xd5,0x43,0x68};
constexpr std::array<std::uint8_t,15> kSessionOwnerObservePrologue={0x48,0x8d,0x8d,0xe0,0x02,0x00,0x00,0xe8,0xa2,0x0c,0xff,0xff,0x4c,0x8b,0xe8};
constexpr std::array<std::uint8_t,14> kSessionMissionStartPrologue={0x40,0x53,0x48,0x83,0xec,0x20,0x8b,0x02,0x48,0x8b,0xd9,0x83,0xf8,0x04};
constexpr std::array<std::uint8_t,14> kExecScopeCommit708APrologue={0x41,0x89,0x80,0xd0,0x4f,0x01,0x00,0x49,0x8b,0x46,0x40,0x48,0x8b,0x10};
constexpr std::array<std::uint8_t,17> kExecScopeCommit70C3Prologue={0x89,0x82,0xd0,0x4f,0x01,0x00,0x48,0x8b,0x1d,0x52,0x65,0x9a,0x01,0x4c,0x8d,0x45,0x50};
constexpr std::array<std::uint8_t,17> kSessionUserSyncPrologue={0x48,0x8b,0x05,0x2d,0x13,0x92,0x01,0x8b,0x4c,0x24,0x54,0x89,0x88,0xd0,0x4f,0x01,0x00};
constexpr std::array<std::uint8_t,15> kSessionReadyWaitPrologue={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x7c,0x24,0x20};
constexpr std::uint32_t kEdfTimestamp=0x678CCB46;
constexpr std::array<std::uint8_t,15> kDialogListPrologue={0x49,0x83,0xbe,0x68,0x01,0x00,0x00,0x00,0x75,0x13,0x41,0xb0,0x01,0x33,0xd2};
constexpr std::uint32_t kEdfSizeOfImage=0x022CE000;

extern "C" void ASMedf6mlCriEntry();
extern "C" void ASMedf6mlOnBootEntry();
extern "C" void ASMedf6mlConfiglessInitLoad();
extern "C" void ASMedf6mlDialogListLimit();
extern "C" void ASMedf6mlDialogRowVisible();
extern "C" void ASMedf6mlDialogMouseFocusA();
extern "C" void ASMedf6mlDialogMouseFocusB();
extern "C" void ASMedf6mlDialogListUpdate();
extern "C" void ASMedf6mlConfiglessReloadLoad();
extern "C" bool ASMedf6mlCheckMissionPackVerification(void*,int);
extern "C" void ASMedf6mlSessionOwnerObserve();
extern "C" void ASMedf6mlSessionOwnerRoomObserveV3();
extern "C" void ASMedf6mlExecScopeCommit708A();
extern "C" void ASMedf6mlExecScopeCommit70C3();
extern "C" void ASMedf6mlSessionUserSyncCommit();
extern "C" void ASMedf6mlSessionMissionStartGate();
extern "C" void ASMedf6mlSessionReadyWaitGateCandidate();
extern "C" {
std::uintptr_t g_edf6ml_cri_return=0;
std::uintptr_t g_edf6ml_onboot_return=0;
std::uintptr_t g_edf6ml_onboot_native_slot=0;
std::uintptr_t g_edf6ml_config_loadconfig=0;
std::uintptr_t g_edf6ml_config_init_return=0;
std::uintptr_t g_edf6ml_dialog_list_no_buttons=0;
std::uintptr_t g_edf6ml_dialog_list_has_buttons=0;
std::uintptr_t g_edf6ml_dialog_row_native=0;
std::uintptr_t g_edf6ml_dialog_row_noscroll=0;
std::uintptr_t g_edf6ml_dialog_row_visible=0;
std::uintptr_t g_edf6ml_dialog_row_hidden=0;
std::uintptr_t g_edf6ml_dialog_focus_a_return=0;
std::uintptr_t g_edf6ml_dialog_focus_b_return=0;
std::uintptr_t g_edf6ml_dialog_update_return=0;
std::uintptr_t g_edf6ml_config_reload_return=0;
std::uintptr_t g_edf6ml_session_owner_helper=0;
std::uintptr_t g_edf6ml_session_owner_return=0;
std::uintptr_t g_edf6ml_session_usersync_return=0;
std::uintptr_t g_edf6ml_session_missionstart_return=0;
std::uintptr_t g_edf6ml_session_readywait_return=0;
alignas(4) std::int32_t g_edf6ml_session_host_owned=0;
alignas(4) std::int32_t g_edf6ml_session_pending_host_slot=-1;
std::uintptr_t g_edf6ml_session_missionmgr_global_addr=0;
std::uintptr_t g_edf6ml_exec_scope_cell_addr=0;
std::uintptr_t g_edf6ml_exec_scope_commit708a_return=0;
std::uintptr_t g_edf6ml_exec_scope_commit70c3_return=0;
alignas(4) std::int32_t g_edf6ml_session_map_valid=0;
alignas(4) std::int32_t g_edf6ml_session_map_host_slot=-1;
alignas(4) std::int32_t g_edf6ml_session_map_local_slot=-1;
}
static_assert(sizeof(g_edf6ml_session_map_valid)==sizeof(std::int32_t));
static std::atomic_ref<std::int32_t> SessionHostAtomic() noexcept {return std::atomic_ref<std::int32_t>(g_edf6ml_session_host_owned);}
static std::atomic_ref<std::int32_t> SessionPendingAtomic() noexcept {return std::atomic_ref<std::int32_t>(g_edf6ml_session_pending_host_slot);}
static std::atomic_ref<std::int32_t> SessionMapValidAtomic() noexcept {return std::atomic_ref<std::int32_t>(g_edf6ml_session_map_valid);}
static std::atomic_ref<std::int32_t> SessionMapHostAtomic() noexcept {return std::atomic_ref<std::int32_t>(g_edf6ml_session_map_host_slot);}
static std::atomic_ref<std::int32_t> SessionMapLocalAtomic() noexcept {return std::atomic_ref<std::int32_t>(g_edf6ml_session_map_local_slot);}

static BootstrapStateMachine g_boot;
static ResourceIndex g_index;
static ResourceMap g_routes;
static HMODULE g_core_module=nullptr;
static volatile std::int32_t* g_exec_scope_cell=nullptr;
static edf6ml::mission::State g_mission;
static std::array<std::atomic<bool>,100> g_base_owned_entitlement_slots{};
static std::array<edf6ml::mission::ProviderRootsUtf8,100> g_mission_provider_roots{};
static edf6ml::mission::FileRouteMap g_mission_file_routes;
static std::uint8_t* g_edf_base=nullptr;
using NativeWStringAssignFn=void*(__fastcall*)(void*,const wchar_t*,std::size_t);
static NativeWStringAssignFn g_native_wstring_assign=nullptr;
struct PreparedModeConfig { int slot=-1;std::array<wchar_t,384> app_path{};std::size_t app_len=0;std::array<std::uint8_t,32> sha{}; };
static std::array<PreparedModeConfig,97> g_config_prepared{};
static std::size_t g_config_prepared_count=0;
static bool g_configless_active=false;
static bool g_mode_composite_active=false;
static bool g_mission_runtime_present=false;
static HANDLE g_thread=nullptr;
static std::atomic<bool> g_stop{false};
static std::atomic<bool> g_onboot_hook{false};
static std::atomic<bool> g_runtime_init{false};
static std::FILE* g_log=nullptr;
static SmokeProfile g_smoke_profile=SmokeProfile::Full;
static bool g_session_v3_experimental=false;
static std::vector<edf6ml::managedplan::ModuleRow> g_isolated_module_plan;
static bool g_runtime_install_requires_abort=false;
static volatile const char g_build_marker[]="EDF6ML_RUNTIME_V2E9_PRE_RUNTIME_HARDENED_2026-09-24";
[[maybe_unused]] static constexpr char kMp06RequestIdentityFixMarker[]="EDF6ML_MP06_REQUEST_IDENTITY_FIX_R2_2026-09-30";
static constexpr std::size_t kWinPathCap=32768;
static std::array<wchar_t,kWinPathCap> g_game_root{};
static std::size_t g_game_root_len=0;
static bool g_game_root_ready=false;

static bool CaptureGameRoot(HMODULE self) noexcept {
    // Called once during process attach. Use the unpublished root buffer directly.
    // A local 64 KiB array can be inlined into DllMain even for thread attach.
    auto& path=g_game_root;
    const DWORD n=GetModuleFileNameW(self,path.data(),DWORD(path.size()));
    if(n==0 || n>=path.size())return false;
    std::size_t slash=std::wstring_view(path.data(),n).find_last_of(L"\\/");
    if(slash==std::wstring_view::npos)return false;
    // Preserve a drive root (e.g. C:\\) but otherwise omit the trailing separator.
    std::size_t rootLen=(slash==2 && n>=3 && path[1]==L':')?3:slash;
    if(rootLen==0 || rootLen>=g_game_root.size())return false;
    g_game_root[rootLen]=0;g_game_root_len=rootLen;g_game_root_ready=true;return true;
}
static bool GamePath(const wchar_t* relative,std::array<wchar_t,kWinPathCap>& out) noexcept {
    if(!g_game_root_ready||!relative||!*relative)return false;
    while(*relative==L'.' && (relative[1]==L'\\'||relative[1]==L'/'))relative+=2;
    std::size_t rn=0;while(relative[rn])++rn;
    const bool rootHasSep=g_game_root_len>0&&(g_game_root[g_game_root_len-1]==L'\\'||g_game_root[g_game_root_len-1]==L'/');
    const std::size_t need=g_game_root_len+(rootHasSep?0:1)+rn;
    if(need+1>out.size())return false;
    std::wmemcpy(out.data(),g_game_root.data(),g_game_root_len);std::size_t at=g_game_root_len;
    if(!rootHasSep)out[at++]=L'\\';
    std::wmemcpy(out.data()+at,relative,rn);out[at+rn]=0;return true;
}
static bool CurrentDirectoryMatchesGameRoot(std::array<wchar_t,kWinPathCap>* observed=nullptr) noexcept {
    if(!g_game_root_ready)return false;
    std::array<wchar_t,kWinPathCap> cwd{};
    const DWORD n=GetCurrentDirectoryW(DWORD(cwd.size()),cwd.data());
    if(n==0||n>=cwd.size())return false;
    std::size_t len=n;
    while(len>3&&(cwd[len-1]==L'\\'||cwd[len-1]==L'/'))cwd[--len]=0;
    if(observed)*observed=cwd;
    const int eq=CompareStringOrdinal(g_game_root.data(),int(g_game_root_len),cwd.data(),int(len),TRUE);
    return eq==CSTR_EQUAL;
}

struct CriScratch { bool in_use=false;std::array<wchar_t,kWinPathCap> path{}; };
static thread_local CriScratch g_cri_scratch{};
struct CriScratchLease { CriScratch* p=nullptr;CriScratchLease() noexcept {if(!g_cri_scratch.in_use){g_cri_scratch.in_use=true;p=&g_cri_scratch;}}~CriScratchLease(){if(p)p->in_use=false;}explicit operator bool()const noexcept{return p!=nullptr;} };

static bool ProfileHasVfs() noexcept { return SmokeHasVfs(g_smoke_profile); }
static bool ProfileHasLegacy() noexcept { return SmokeHasLegacy(g_smoke_profile); }
static bool ProfileHasMission() noexcept { return SmokeHasMission(g_smoke_profile); }
static SmokeProfile ReadSmokeProfile() noexcept {
    wchar_t valueW[32]{};
    std::array<wchar_t,kWinPathCap> ini{};
    if(!GamePath(L"EDF6ML.ini",ini))return SmokeProfile::Full;
    const DWORD n=GetPrivateProfileStringW(L"Runtime",L"SmokeProfile",L"full",valueW,DWORD(std::size(valueW)),ini.data());
    if(n==0)return SmokeProfile::Full;
    char value[32]{};
    for(DWORD i=0;i<n;++i){wchar_t c=valueW[i];if(c>=L'A'&&c<=L'Z')c=wchar_t(c-L'A'+L'a');if(c>0x7f)return SmokeProfile::Bootstrap;value[i]=char(c);}
    bool recognized=false;
    const auto p=ParseSmokeProfile(std::string_view(value,n),&recognized);
    return recognized?p:SmokeProfile::Bootstrap;
}
static bool ReadSessionV3Experimental() noexcept {
    wchar_t valueW[32]{};std::array<wchar_t,kWinPathCap> ini{};
    if(!GamePath(L"EDF6ML.ini",ini))return edf6ml::sessionv3::ProductExperimentalDefault();
    const DWORD n=GetPrivateProfileStringW(L"Runtime",L"SessionV3Experimental",L"0",valueW,DWORD(std::size(valueW)),ini.data());
    if(n==0)return edf6ml::sessionv3::ProductExperimentalDefault();
    char value[32]{};
    for(DWORD i=0;i<n;++i){wchar_t c=valueW[i];if(c>=L'A'&&c<=L'Z')c=wchar_t(c-L'A'+L'a');if(c>0x7f)return false;value[i]=char(c);}
    return edf6ml::sessionv3::ParseExperimentalFlag(std::string_view(value,n));
}


static void Log(const char* fmt,...) noexcept {
    if(!g_log||!fmt)return;
    va_list ap;va_start(ap,fmt);std::vfprintf(g_log,fmt,ap);va_end(ap);
    std::fputc('\n',g_log);std::fflush(g_log);
}
static void OpenLog() noexcept {
    if(g_log)return;
    std::array<wchar_t,kWinPathCap> path{};if(!GamePath(L"EDF6ModLoader.log",path))return;
    g_log=_wfopen(path.data(),L"wb");
    if(g_log)Log("%s",const_cast<const char*>(g_build_marker));
}

static bool IsRegularFile(const wchar_t* path) noexcept {
    const DWORD a=GetFileAttributesW(path);
    return a!=INVALID_FILE_ATTRIBUTES && !(a&FILE_ATTRIBUTE_DIRECTORY);
}
static bool ValidatePeIdentity(HMODULE h) noexcept {
    if(!h) return false;
    auto* base=reinterpret_cast<std::uint8_t*>(h);
    auto* dos=reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE) return false;
    auto* nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(base+dos->e_lfanew);
    return nt->Signature==IMAGE_NT_SIGNATURE && nt->OptionalHeader.Magic==IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
           nt->FileHeader.TimeDateStamp==kEdfTimestamp && nt->OptionalHeader.SizeOfImage==kEdfSizeOfImage;
}

template<std::size_t N>
static bool WriteAbsoluteJump(std::uint8_t* site,const void* target,const std::array<std::uint8_t,N>& expected) noexcept {
    static_assert(N>=14);
    if(!site||!target||std::memcmp(site,expected.data(),N)!=0) return false;
    std::array<std::uint8_t,N> original{};std::memcpy(original.data(),site,N);
    const auto patch=BuildAbsoluteIndirectJump<N>(reinterpret_cast<std::uintptr_t>(target));
    DWORD old=0;if(!VirtualProtect(site,N,PAGE_EXECUTE_READWRITE,&old))return false;
    std::memcpy(site,patch.data(),N);
    const bool flushOk=FlushInstructionCache(GetCurrentProcess(),site,N)!=FALSE;
    DWORD tmp=0;const bool protectOk=VirtualProtect(site,N,old,&tmp)!=FALSE;
    const bool verifyOk=std::memcmp(site,patch.data(),N)==0;
    if(flushOk&&protectOk&&verifyOk)return true;
    // Publication failed after mutation: restore exact original bytes before fail.
    DWORD ro=0;if(VirtualProtect(site,N,PAGE_EXECUTE_READWRITE,&ro)){
        std::memcpy(site,original.data(),N);
        (void)FlushInstructionCache(GetCurrentProcess(),site,N);
        DWORD ignored=0;(void)VirtualProtect(site,N,old,&ignored);
    }
    return false;
}

static void ObserveCommittedMissionSlot(int slot) noexcept {
    if(!g_exec_scope_cell)return;
    const LONG value=(slot>=0&&slot<=99)?LONG(slot):LONG(-1);
    (void)InterlockedExchange(reinterpret_cast<volatile LONG*>(const_cast<std::int32_t*>(g_exec_scope_cell)),value);
}
static int ExecScopeSlot() noexcept {
    if(!g_exec_scope_cell)return -1;
    return int(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(const_cast<std::int32_t*>(g_exec_scope_cell)),-1,-1));
}

static int ActiveMissionSlot() noexcept {
    if(!g_edf_base)return -1;
    auto* mgr=*reinterpret_cast<std::uint8_t**>(g_edf_base+kMissionMgrGlobalRva);if(!mgr)return -1;
    // The game writes +0x14FD0 only from the online room screens: offline it stays empty, or keeps
    // the pack of the last room. The selected row of the mode table is what a mission is started from
    // in both cases; SetMode (EDF+0xDC460) stores its index last, after the mode has been loaded.
    const auto selected=mppp::lobby::runtime::ModeIdentityForOuterIndex(mgr,*reinterpret_cast<volatile int*>(mgr+kSelectedModeOffset));
    if(selected.valid)return edf6ml::mission::ValidSlot(selected.pack)?selected.pack:-1;
    const int slot=*reinterpret_cast<volatile int*>(mgr+kActivePackOffset);return edf6ml::mission::ValidSlot(slot)?slot:-1;
}

static bool BuildMissionProviderCandidate(const edf6ml::mission::ProviderRootsUtf8& roots,bool pack,
                                          std::wstring_view tail,wchar_t* out,std::size_t cap,
                                          std::size_t& out_len) noexcept {
    if(!roots.valid||!out||cap==0)return false;
    const char* raw=pack?roots.pack.data():roots.bundle.data();
    const std::size_t rawLen=pack?roots.pack_len:roots.bundle_len;
    if(rawLen==0)return false;
    const int wide=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,raw,int(rawLen),nullptr,0);
    if(wide<=0)return false;
    const bool needSep=rawLen>0&&raw[rawLen-1]!='/'&&raw[rawLen-1]!='\\';
    const std::size_t need=std::size_t(wide)+(needSep?1:0)+tail.size();if(need+1>cap)return false;
    if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,raw,int(rawLen),out,wide)!=wide)return false;
    std::size_t pos=std::size_t(wide);if(needSep)out[pos++]=L'/';
    std::wmemcpy(out+pos,tail.data(),tail.size());pos+=tail.size();out[pos]=0;out_len=pos;return true;
}
static bool TryMissionScope(EdfWString* wstr,std::uint32_t flags,wchar_t* candidate,std::size_t cap) noexcept {
    if(!edf6ml::mission::IsReadOnlyOpen(flags)||!wstr||!g_native_wstring_assign)return false;
    auto* text=WstrData(wstr);if(!text)return false;const std::wstring_view original(text,wstr->size);if(!SafeCriPath(original))return false;
    bool explicitList=false,explicitPayload=false;
    const int explicitSlot=edf6ml::mission::RequestedMissionSlotAny(original,&explicitList,&explicitPayload);
    // Payload identity is a safe early *invalidation* signal, never an activation
    // authority. This closes the transition window before a later exact commit
    // seam mirrors the new slot, without letting menu LIST enumeration grant scope.
    if(explicitPayload&&explicitSlot>=0&&explicitSlot<=99&&explicitSlot!=ExecScopeSlot())ObserveCommittedMissionSlot(-1);
    const int requested=edf6ml::mission::ValidSlot(explicitSlot)?explicitSlot:-1;
    const bool requestAuthority=g_mission.Managed(requested);
    const int slot=edf6ml::mission::ResolveScopeSlot(g_mission,requested,ActiveMissionSlot());
    if(!g_mission.RedirectAllowed(slot)||slot<0||slot>=100)return false;
    const auto& provider=g_mission_provider_roots[std::size_t(slot)];
    if(!provider.valid)return false;
    const auto tail=original.substr(kCriPrefix.size());
    auto probe_physical=[&](bool pack)->bool{
        std::size_t len=0;
        if(!BuildMissionProviderCandidate(provider,pack,tail,candidate,cap,len))return false;
        if(!IsRegularFile(candidate))return false;
        (void)g_native_wstring_assign(wstr,candidate,len);
        return true;
    };
    auto probe_route=[&](edf6ml::mission::Scope scope)->bool{
        const auto* routed=g_mission_file_routes.Resolve(slot,scope,tail);
        if(!routed||routed->empty()||routed->size()+1>cap||!IsRegularFile(routed->c_str()))return false;
        std::wmemcpy(candidate,routed->data(),routed->size());candidate[routed->size()]=0;
        (void)g_native_wstring_assign(wstr,candidate,routed->size());
        return true;
    };
    // Preserve authored override precedence without materializing copies in PackView.
    // Explicit pack routes represent override-tree files and therefore precede the
    // generated PackView body; bundle scope follows pack scope, then generic VFS.
    const bool redirected=probe_route(edf6ml::mission::Scope::Pack)||probe_physical(true)||probe_route(edf6ml::mission::Scope::Bundle)||probe_physical(false);
    if(redirected&&requestAuthority)Log("mission-scope request-identity redirect slot=%d provider=direct",slot);
    return redirected;
}

static bool TryConfiglessPreparedShadow(EdfWString* wstr,std::uint32_t flags,wchar_t* candidate,std::size_t cap) noexcept {
    if(!g_configless_active||!edf6ml::mission::IsReadOnlyOpen(flags)||!wstr||!g_native_wstring_assign)return false;
    auto* text=WstrData(wstr);if(!text)return false;const std::wstring_view original(text,wstr->size);if(!SafeCriPath(original))return false;
    for(std::size_t i=0;i<g_config_prepared_count;++i){const auto& p=g_config_prepared[i];const std::wstring_view app(p.app_path.data(),p.app_len);if(!edf6ml::configless::PreparedAppPathMatchesCri(app,original))continue;std::size_t len=0;if(!BuildShadowCandidate(original,candidate,cap,len)||!IsRegularFile(candidate))return false;(void)g_native_wstring_assign(wstr,candidate,len);Log("configless-vfs redirect slot=%d shadow",p.slot);return true;}
    return false;
}

// One CRI hook owns the complete precedence chain. Managed MissionPack
// providers are resolved directly from immutable Core-published roots, then
// generated global shadow, exact legacy
// loose Mods, and finally the unmodified native /cri_bind/ path.
extern "C" void __fastcall edf6mlCriPrepare(void*,EdfWString* wstr,void* pR8) noexcept {
    const std::uint32_t flags=pR8?*reinterpret_cast<const std::uint32_t*>(pR8):0u;
    if((flags&1u)==0||(flags&2u)!=0||!wstr||wstr->size==0||wstr->size>32767||wstr->capacity<wstr->size)return;
    auto* text=WstrData(wstr);if(!text)return;const std::wstring_view original(text,wstr->size);if(!SafeCriPath(original))return;
    CriScratchLease lease;if(!lease)return;auto* candidate=lease.p->path.data();const auto cap=lease.p->path.size();
    if(ProfileHasMission()&&TryConfiglessPreparedShadow(wstr,flags,candidate,cap))return;
    if(g_mission_runtime_present&&ProfileHasMission()&&TryMissionScope(wstr,flags,candidate,cap))return;
    if(const auto* routed=g_routes.ResolveCri(original)){
        if(!g_native_wstring_assign||routed->size()+1>cap)return;
        std::wmemcpy(candidate,routed->data(),routed->size());candidate[routed->size()]=0;
        if(IsRegularFile(candidate))(void)g_native_wstring_assign(wstr,candidate,routed->size());
        return;
    }
    if(g_index.ContainsCri(original)){
        if(!g_native_wstring_assign)return;
        std::size_t shadowLen=0;if(!BuildShadowCandidate(original,candidate,cap,shadowLen))return;
        (void)g_native_wstring_assign(wstr,candidate,shadowLen);return;
    }
    if(!ProfileHasLegacy())return;
    const auto tail=original.substr(kCriPrefix.size());if(kLegacyModsPrefix.size()+tail.size()+1>cap)return;
    std::wmemcpy(candidate,kLegacyModsPrefix.data(),kLegacyModsPrefix.size());std::wmemcpy(candidate+kLegacyModsPrefix.size(),tail.data(),tail.size());candidate[kLegacyModsPrefix.size()+tail.size()]=0;
    if(IsRegularFile(candidate))(void)RewriteToLegacyMods(wstr);
}

static std::FILE* OpenGameFile(const wchar_t* relative,const wchar_t* mode) noexcept {
    std::array<wchar_t,kWinPathCap> path{};if(!GamePath(relative,path))return nullptr;return _wfopen(path.data(),mode);
}

static int HexNibble(char c) noexcept;
static bool DecodeHexUtf8ToWide(std::string_view hx,std::wstring& out){
    if(hx.size()%2)return false;
    std::string raw;raw.reserve(hx.size()/2);
    for(std::size_t i=0;i<hx.size();i+=2){const int a=HexNibble(hx[i]),b=HexNibble(hx[i+1]);if(a<0||b<0)return false;raw.push_back(char((a<<4)|b));}
    if(raw.empty()){out.clear();return true;}
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,raw.data(),int(raw.size()),nullptr,0);if(n<=0)return false;
    out.assign(std::size_t(n),L'\0');return MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,raw.data(),int(raw.size()),out.data(),n)==n;
}
static bool LoadResourceRouting() {
    // Native RC2 route map points directly at isolated package files; only
    // genuinely generated/merged resources need bytes under shadow.
    if(std::FILE* f=OpenGameFile(L"Mods\\.edf6ml\\shadow\\RESOURCE_MAP.tsv",L"rb")){
        char line[32768];if(!std::fgets(line,sizeof(line),f)){std::fclose(f);return false;}
        std::string head(line);while(!head.empty()&&(head.back()=='\n'||head.back()=='\r'))head.pop_back();
        if(head!="EDF6ML_RESOURCE_MAP_V1"){std::fclose(f);Log("resource-map bad header");return false;}
        std::vector<ResourceRoute> routes;bool eof=false;
        while(std::fgets(line,sizeof(line),f)){
            std::string row(line);while(!row.empty()&&(row.back()=='\n'||row.back()=='\r'))row.pop_back();
            if(eof){if(!row.empty()){std::fclose(f);Log("resource-map trailing data after EOF");return false;}continue;}
            if(row=="EOF"){eof=true;continue;}if(row.empty())continue;
            const auto tab=row.find('\t');if(tab==std::string::npos){std::fclose(f);return false;}
            std::wstring logical,target;if(!DecodeHexUtf8ToWide(std::string_view(row).substr(0,tab),logical)||!DecodeHexUtf8ToWide(std::string_view(row).substr(tab+1),target)){std::fclose(f);return false;}
            routes.push_back({std::move(logical),std::move(target)});
        }
        std::fclose(f);if(!eof)return false;std::string err;const bool ok=g_routes.Assign(routes,&err);
        Log("resource-map %s generation=%llu entries=%llu%s%s",ok?"OK":"FAIL",static_cast<unsigned long long>(g_routes.Generation()),static_cast<unsigned long long>(g_routes.Size()),err.empty()?"":" error=",err.empty()?"":err.c_str());
        return ok;
    }
    // Compatibility with the qualified R4H shadow-only generation.
    std::FILE* f=OpenGameFile(L"Mods\\.edf6ml\\shadow\\RESOURCE_INDEX.txt",L"rb");
    if(!f){std::string e;const bool ok=g_index.Assign({},&e);Log("resource-routing absent -> empty: %s",ok?"OK":"FAIL");return ok;}
    std::vector<std::wstring> paths;char line[8192];
    while(std::fgets(line,sizeof(line),f)){std::string q(line);while(!q.empty()&&(q.back()=='\n'||q.back()=='\r'))q.pop_back();if(q.empty()||q[0]=='#')continue;const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,q.data(),int(q.size()),nullptr,0);if(n<=0){std::fclose(f);return false;}std::wstring w(std::size_t(n),L'\0');if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,q.data(),int(q.size()),w.data(),n)!=n){std::fclose(f);return false;}paths.push_back(std::move(w));}
    std::fclose(f);std::string error;const bool ok=g_index.Assign(paths,&error);Log("resource-index-compat %s generation=%llu entries=%llu%s%s",ok?"OK":"FAIL",static_cast<unsigned long long>(g_index.Generation()),static_cast<unsigned long long>(g_index.Size()),error.empty()?"":" error=",error.empty()?"":error.c_str());return ok;
}

template <typename Fn>
static Fn GetProcTyped(HMODULE module,const char* name) noexcept {
    FARPROC raw=GetProcAddress(module,name);
    Fn out=nullptr;
    static_assert(sizeof(out)==sizeof(raw));
    std::memcpy(&out,&raw,sizeof(out));
    return out;
}

static edf6ml::legacy::ModuleApi ModuleApiAnsiCb(void*,const std::string& p){
    HMODULE h=LoadLibraryA(p.c_str());edf6ml::legacy::ModuleApi a{};a.module=h;
    if(h){a.eml6_load=GetProcTyped<decltype(a.eml6_load)>(h,"EML6_Load");a.initialize_asi=GetProcTyped<decltype(a.initialize_asi)>(h,"InitializeASI");}
    return a;
}
static edf6ml::legacy::ModuleApi ModuleApiUtf8Cb(void*,const std::string& p){
    edf6ml::legacy::ModuleApi a{};const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,p.data(),int(p.size()),nullptr,0);if(n<=0)return a;
    std::wstring w(std::size_t(n),L'\0');if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,p.data(),int(p.size()),w.data(),n)!=n)return a;
    HMODULE h=LoadLibraryW(w.c_str());a.module=h;if(h){a.eml6_load=GetProcTyped<decltype(a.eml6_load)>(h,"EML6_Load");a.initialize_asi=GetProcTyped<decltype(a.initialize_asi)>(h,"InitializeASI");}return a;
}
static void FreeModuleCb(void*,void* h){if(h)FreeLibrary(reinterpret_cast<HMODULE>(h));}
static int HexNibble(char c) noexcept {
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    if(c>='A'&&c<='F')return c-'A'+10;
    return -1;
}
static void DiscoverPass(edf6ml::legacy::LegacyPluginHostCore& host,const char* pattern,bool asi){
    WIN32_FIND_DATAA fd{};HANDLE h=FindFirstFileA(pattern,&fd);if(h==INVALID_HANDLE_VALUE)return;
    std::string base(pattern);const auto slash=base.find_last_of("/\\");base=slash==std::string::npos?std::string():base.substr(0,slash+1);
    do{if(!(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)){const std::string path=base+fd.cFileName;const bool ok=host.LoadOne(path,asi);Log("legacy-module %s %s",ok?"retained":"skipped",path.c_str());}}while(FindNextFileA(h,&fd));FindClose(h);
}
static bool FileSha256Hex(const std::filesystem::path& path,std::string& digest){
    std::ifstream in(path,std::ios::binary);if(!in)return false;mppp::sha256tiny::Ctx ctx;mppp::sha256tiny::init(ctx);std::array<char,65536> block{};
    while(in){in.read(block.data(),block.size());auto n=in.gcount();if(n>0)mppp::sha256tiny::update(ctx,reinterpret_cast<const std::uint8_t*>(block.data()),std::size_t(n));}
    if(in.bad())return false;const auto bytes=mppp::sha256tiny::final(ctx);static constexpr char d[]="0123456789abcdef";digest.clear();digest.reserve(64);for(auto b:bytes){digest+=d[b>>4];digest+=d[b&15];}return true;
}
static bool AppendGlobalModuleIdentities(const char* pattern,std::vector<edf6ml::managedplan::ExternalModuleIdentity>& out){
    WIN32_FIND_DATAA fd{};HANDLE h=FindFirstFileA(pattern,&fd);if(h==INVALID_HANDLE_VALUE){const DWORD e=GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND;}
    std::string base(pattern);const auto slash=base.find_last_of("/\\");base=slash==std::string::npos?std::string():base.substr(0,slash+1);
    do{if(!(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)){std::string digest;const std::string path=base+fd.cFileName;if(!FileSha256Hex(std::filesystem::path(path),digest)){FindClose(h);return false;}out.push_back({fd.cFileName,std::move(digest)});}}while(FindNextFileA(h,&fd));FindClose(h);return true;
}
static bool DiscoverGlobalModuleIdentities(std::vector<edf6ml::managedplan::ExternalModuleIdentity>& out){out.clear();return AppendGlobalModuleIdentities(".\\Mods\\Plugins\\*.dll",out)&&AppendGlobalModuleIdentities(".\\Mods\\Plugins\\*.asi",out)&&AppendGlobalModuleIdentities(".\\*.asi",out);}
static bool ClearPatcherRuntimeStatus(){
    std::array<wchar_t,kWinPathCap> status{};if(!GamePath(edf6ml::patchstatus::kRelativePath,status))return false;
    if(DeleteFileW(status.data()))return true;const DWORD e=GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND;
}
static bool ReadPatcherRuntimeStatus(bool& ok){
    ok=false;std::array<wchar_t,kWinPathCap> status{};if(!GamePath(edf6ml::patchstatus::kRelativePath,status))return false;
    std::FILE*f=_wfopen(status.data(),L"rb");if(!f)return false;std::string text;char buf[256];for(;;){const std::size_t n=std::fread(buf,1,sizeof(buf),f);if(n)text.append(buf,n);if(n<sizeof(buf)){const bool good=!std::ferror(f);std::fclose(f);if(!good)return false;break;}if(text.size()>4096){std::fclose(f);return false;}}
    return edf6ml::patchstatus::Parse(text,ok);
}
static bool LoadLegacyModules(){
    std::array<wchar_t,kWinPathCap> patcher{};if(!GamePath(L"Mods\\Plugins\\Patcher.dll",patcher)){Log("patcher-runtime path FAIL");return false;}
    const DWORD pa=GetFileAttributesW(patcher.data());if(pa==INVALID_FILE_ATTRIBUTES||(pa&FILE_ATTRIBUTE_DIRECTORY)){Log("required Patcher.dll missing");return false;}
    if(!ClearPatcherRuntimeStatus()){Log("patcher-runtime stale-status cleanup FAIL");return false;}
    edf6ml::legacy::HostCallbacks cb{};cb.load_module=ModuleApiAnsiCb;cb.free_module=FreeModuleCb;
    static edf6ml::legacy::LegacyPluginHostCore host(cb);
    // Exact BlueAmulet v1.0.10 compatibility pass order; preserve FindFirstFile order.
    DiscoverPass(host,".\\Mods\\Plugins\\*.dll",false);
    DiscoverPass(host,".\\Mods\\Plugins\\*.asi",true);
    DiscoverPass(host,".\\*.asi",true);
    bool patchOk=false;const bool statusOk=ReadPatcherRuntimeStatus(patchOk);
    Log("patcher-runtime-status %s",statusOk?(patchOk?"PASS":"FAIL"):"MISSING_OR_INVALID");
    Log("legacy-module-summary retained=%llu events=%llu",static_cast<unsigned long long>(host.loaded().size()),static_cast<unsigned long long>(host.events().size()));
    return statusOk&&patchOk;
}

static bool ReadWholeFile(const wchar_t* path,std::string& out){
    std::FILE* f=_wfopen(path,L"rb");if(!f)return false;if(std::fseek(f,0,SEEK_END)!=0){std::fclose(f);return false;}const long n=std::ftell(f);if(n<0||std::fseek(f,0,SEEK_SET)!=0){std::fclose(f);return false;}out.assign(std::size_t(n),'\0');const bool ok=n==0||std::fread(out.data(),1,std::size_t(n),f)==std::size_t(n);std::fclose(f);return ok;
}
static bool ReadGameFile(const wchar_t* relative,std::string& out){
    std::array<wchar_t,kWinPathCap> path{};if(!GamePath(relative,path))return false;return ReadWholeFile(path.data(),out);
}

// R25C custom-session transport.  Channel 0xE6 is intentionally left to the
// independent Hard Reconnect protocol; Mod Platform owns only 0xE7 + E6MS.
constexpr std::size_t kSessionPuidTextBytes=128;
constexpr std::int32_t kSessionReliabilityReliableUnordered=1; // EOS_PR_ReliableUnordered
struct SessionRecvOptions {
    std::int32_t ApiVersion;
    void* LocalUserId;
    std::uint32_t MaxDataSizeBytes;
    std::uint32_t pad;
    const std::uint8_t* RequestedChannel;
};
using SessionPuidToStringFn=int (__cdecl*)(void*,char*,std::int32_t*);
using SessionReceiveFn=int (__cdecl*)(void*,const SessionRecvOptions*,void**,void*,std::uint8_t*,void*,std::uint32_t*);
struct SessionSendOptions {
    std::int32_t ApiVersion;
    std::uint32_t pad0;
    void* LocalUserId;
    void* RemoteUserId;
    const void* SocketId;
    std::uint8_t Channel;
    std::uint8_t pad1[3];
    std::uint32_t DataLengthBytes;
    const void* Data;
    std::int32_t bAllowDelayedDelivery;
    std::int32_t Reliability;
    std::int32_t bDisableAutoAcceptConnection;
    std::uint32_t pad2;
};
static_assert(offsetof(SessionSendOptions,LocalUserId)==0x08);
static_assert(offsetof(SessionSendOptions,RemoteUserId)==0x10);
static_assert(offsetof(SessionSendOptions,SocketId)==0x18);
static_assert(offsetof(SessionSendOptions,Channel)==0x20);
static_assert(offsetof(SessionSendOptions,DataLengthBytes)==0x24);
static_assert(offsetof(SessionSendOptions,Data)==0x28);
static_assert(offsetof(SessionSendOptions,bAllowDelayedDelivery)==0x30);
static_assert(offsetof(SessionSendOptions,Reliability)==0x34);
static_assert(offsetof(SessionSendOptions,bDisableAutoAcceptConnection)==0x38);
static_assert(sizeof(SessionSendOptions)==0x40);
struct SessionAcceptOptions {
    std::int32_t ApiVersion;
    std::uint32_t pad0;
    void* LocalUserId;
    void* RemoteUserId;
    const void* SocketId;
};
static_assert(offsetof(SessionAcceptOptions,LocalUserId)==0x08);
static_assert(offsetof(SessionAcceptOptions,RemoteUserId)==0x10);
static_assert(offsetof(SessionAcceptOptions,SocketId)==0x18);
static_assert(sizeof(SessionAcceptOptions)==0x20);
using SessionEosSendFn=int (__cdecl*)(void*,const SessionSendOptions*);
using SessionEosAcceptFn=int (__cdecl*)(void*,const SessionAcceptOptions*);
inline constexpr std::size_t kSessionPeerStateCapacity=32;
static_assert(kSessionPeerStateCapacity>=8);
struct SessionHelloSent {
    std::string peer,logical_key,content_sha256,schema_sha256;
    int host_slot=-1;
    ULONGLONG last_tx_tick=0;
    bool terminal=false;
    edf6ml::sessionrt::Status reply_status=edf6ml::sessionrt::Status::InvalidMessage;
};
static SessionPuidToStringFn g_session_puid_to_string=nullptr;
static SessionReceiveFn g_session_receive_downstream=nullptr;
static SessionEosSendFn g_session_eos_send=nullptr;
static SessionEosAcceptFn g_session_eos_accept=nullptr;
static void** g_session_receive_iat_slot=nullptr;
static SRWLOCK g_session_lock=SRWLOCK_INIT;
static std::array<char,kSessionPuidTextBytes> g_session_owner_puid{};
static bool g_session_owner_valid=false;
static std::vector<edf6ml::sessionrt::Entry> g_session_catalog;
static std::vector<SessionHelloSent> g_session_hello_sent;
static std::vector<edf6ml::sessionrt::sourcebridge::Alias> g_session_v3_aliases;
static std::vector<edf6ml::sessionv3::eventrt::ExplicitLegacyGrant> g_session_v3_legacy_grants;
static edf6ml::sessionv3::eosadapter::Functions g_session_v3_eos{};
static edf6ml::sessionv3::eventrt::Runtime g_session_v3_runtime{};
static SRWLOCK g_session_v3_lock=SRWLOCK_INIT;
static std::uint64_t g_session_v3_room_epoch=0;
static std::string g_session_v3_room_digest;
static std::string g_session_v3_owner_text;
inline constexpr std::uint64_t kSessionV3AttemptTimeoutMs=15000;

struct SessionV3Exclusive {
    SessionV3Exclusive() noexcept {AcquireSRWLockExclusive(&g_session_v3_lock);}
    ~SessionV3Exclusive(){ReleaseSRWLockExclusive(&g_session_v3_lock);}
    SessionV3Exclusive(const SessionV3Exclusive&)=delete;
    SessionV3Exclusive& operator=(const SessionV3Exclusive&)=delete;
};

struct SessionExclusive {
    SessionExclusive() noexcept {AcquireSRWLockExclusive(&g_session_lock);}
    ~SessionExclusive(){ReleaseSRWLockExclusive(&g_session_lock);}
    SessionExclusive(const SessionExclusive&)=delete;
    SessionExclusive& operator=(const SessionExclusive&)=delete;
};
struct SessionShared {
    SessionShared() noexcept {AcquireSRWLockShared(&g_session_lock);}
    ~SessionShared(){ReleaseSRWLockShared(&g_session_lock);}
    SessionShared(const SessionShared&)=delete;
    SessionShared& operator=(const SessionShared&)=delete;
};
static bool SessionPuidText(void* puid,std::array<char,kSessionPuidTextBytes>& out) noexcept {
    out.fill(0);if(!puid||!g_session_puid_to_string)return false;
    std::int32_t n=static_cast<std::int32_t>(out.size());
    return g_session_puid_to_string(puid,out.data(),&n)==0 && out[0]!=0;
}
static bool SessionV3Copy(std::uintptr_t lobby,std::uintptr_t local,const char* id,void** out) noexcept {return edf6ml::sessionv3::eosadapter::CopyDetails(g_session_v3_eos,lobby,local,id,out);}
static std::uint32_t SessionV3Count(void* d) noexcept {return edf6ml::sessionv3::eosadapter::Count(g_session_v3_eos,d);}
static void* SessionV3Member(void* d,std::uint32_t i) noexcept {return edf6ml::sessionv3::eosadapter::Member(g_session_v3_eos,d,i);}
static void* SessionV3Owner(void* d) noexcept {return edf6ml::sessionv3::eosadapter::Owner(g_session_v3_eos,d);}
static bool SessionV3ToText(void* p,std::string& out) {return edf6ml::sessionv3::eosadapter::ToText(g_session_v3_eos,p,out);}
static void SessionV3Release(void* d) noexcept {edf6ml::sessionv3::eosadapter::Release(g_session_v3_eos,d);}
static std::uintptr_t SessionV3Resolve(const char* text) noexcept {return edf6ml::sessionv3::eosadapter::Resolve(g_session_v3_eos,text);}
static bool SessionV3Send(const edf6ml::sessionv3::OutboundSnapshot& snap,std::uintptr_t remote,const std::vector<std::uint8_t>& frame) noexcept {return edf6ml::sessionv3::eosadapter::Send(g_session_v3_eos,snap,remote,frame);}
static edf6ml::sessionv3::QueryApi SessionV3QueryApi() noexcept {return {SessionV3Copy,SessionV3Count,SessionV3Member,SessionV3Owner,SessionV3ToText,SessionV3Release};}
static edf6ml::sessionv3::SendApi SessionV3SendApi() noexcept {return {SessionV3Resolve,SessionV3Send};}
static std::pair<unsigned,unsigned> SessionV3PrimeRoster(const edf6ml::sessionv3::NativeValues& v) noexcept {
    unsigned attempted=0,accepted=0;
    try{
        const auto roster=edf6ml::sessionv3::FreshRoster(v.lobby_query,SessionV3QueryApi(),v.room_epoch,v.owner);
        if(!roster.ok())return {0,0};
        for(const auto& peer:roster.members){
            if(peer==v.owner)continue; // never prime a loopback connection to self
            const auto h=SessionV3Resolve(peer.c_str());if(!h)continue;++attempted;
            if(edf6ml::sessionv3::eosadapter::Accept(g_session_v3_eos,v.outbound,h))++accepted;
        }
    }catch(...){return {attempted,accepted};}
    return {attempted,accepted};
}
static void SessionClearTranslation() noexcept;
static void SessionV3ResetState() noexcept {
    if(!g_session_v3_experimental)return;
    SessionV3Exclusive lock;g_session_v3_runtime.room_reset();SessionClearTranslation();g_session_v3_room_digest.clear();g_session_v3_owner_text.clear();
}
static bool SessionV3ObserveRoomLocked(void* room,std::string_view owner) {
    if(!room||owner.empty())return false;
    std::uint64_t epoch=g_session_v3_room_epoch?g_session_v3_room_epoch:1;
    edf6ml::sessionv3::NativeValues v{};
    if(!edf6ml::sessionv3::nativeadapter::BuildNativeValues(v,room,epoch,owner))return false;
    const bool changed=!g_session_v3_room_epoch||v.room_sha256!=g_session_v3_room_digest||owner!=g_session_v3_owner_text;
    if(changed){
        if(g_session_v3_room_epoch==std::numeric_limits<std::uint64_t>::max())return false;
        epoch=g_session_v3_room_epoch+1;if(epoch==0)epoch=1;
        if(!edf6ml::sessionv3::nativeadapter::BuildNativeValues(v,room,epoch,owner))return false;
        const auto prime=SessionV3PrimeRoster(v);
        Log("session-v3 transport-prime attempted=%u accepted=%u delayed=1",prime.first,prime.second);
        g_session_v3_runtime.room_reset();SessionClearTranslation();g_session_v3_room_epoch=epoch;g_session_v3_room_digest=v.room_sha256;g_session_v3_owner_text=std::string(owner);
    }
    g_session_v3_runtime.set_host_owned(SessionHostAtomic().load(std::memory_order_acquire)!=0);
    return g_session_v3_runtime.observe(std::move(v));
}
static edf6ml::sessionv3::eventrt::TriggerEffect SessionV3SelectionLocked(int slot) {
    if(!g_session_v3_experimental)return edf6ml::sessionv3::eventrt::TriggerEffect::Disabled;
    return g_session_v3_runtime.local_selection(slot,SessionV3QueryApi(),SessionV3SendApi(),GetTickCount64(),kSessionV3AttemptTimeoutMs).effect;
}

static void SessionClearTranslation() noexcept {
    SessionMapValidAtomic().store(0,std::memory_order_release);
    SessionMapHostAtomic().store(-1,std::memory_order_relaxed);
    SessionMapLocalAtomic().store(-1,std::memory_order_relaxed);
}
static void SessionSetTranslation(int hostSlot,int localSlot) noexcept {
    SessionMapValidAtomic().store(0,std::memory_order_release);
    SessionMapHostAtomic().store(hostSlot,std::memory_order_relaxed);
    SessionMapLocalAtomic().store(localSlot,std::memory_order_relaxed);
    SessionMapValidAtomic().store(1,std::memory_order_release);
}
static std::atomic<bool> g_session_unmapped_latch{false};
// Every caller behind lobby SetPackTranslator is one of the six binary-backed
// LOCAL room/lobby active-pack writers. Network UserSync has its own dedicated
// EDF+0x79155C assembly seam and never calls this function. Keep the origins
// separated so a client does not accept a host physical slot merely because it
// numerically collides with the client's local slot.
static int SessionTranslateLocalPublishedPack(int desired) noexcept {
    const bool hostOwns=mppp::lobby::runtime::HostOwnsLock();
    if(g_session_v3_experimental&&hostOwns&&desired>=0){
        try{
            SessionV3Exclusive lock;g_session_v3_runtime.set_host_owned(true);
            const auto effect=SessionV3SelectionLocked(desired);
            if(effect==edf6ml::sessionv3::eventrt::TriggerEffect::BroadcastPartial||
               effect==edf6ml::sessionv3::eventrt::TriggerEffect::VanillaResetPartial||
               effect==edf6ml::sessionv3::eventrt::TriggerEffect::Refused)
                Log("session-v3 selection slot=%d effect=%u",desired,unsigned(effect));
        }catch(...){Log("session-v3 selection exception -> fail-closed");}
    }
    if(desired<3){g_session_unmapped_latch.store(false,std::memory_order_release);return desired;}
    const bool mapValid=SessionMapValidAtomic().load(std::memory_order_acquire)!=0;
    const int host=SessionMapHostAtomic().load(std::memory_order_relaxed);
    const int local=SessionMapLocalAtomic().load(std::memory_order_relaxed);
    const bool pendingLocalCreate=mppp::lobby::runtime::PendingLocalCreateMatches(desired);
    const int translated=edf6ml::sessionrt::TranslateLocalPublishedPack(
        desired,hostOwns,pendingLocalCreate,mapValid,host,local);
    mppp::lobby::runtime::TraceSessionTranslate(desired,hostOwns,pendingLocalCreate,mapValid,host,local,translated);
    if(translated>=0){
        g_session_unmapped_latch.store(false,std::memory_order_release);
        if(!hostOwns&&pendingLocalCreate)
            Log("session-local-create prehost allow desired=%d pending-create=1",desired);
        return translated;
    }
    // SessionPendingAtomic is network-host-slot state owned by the UserSync
    // seam. A local writer must never overwrite it with a client-local slot.
    mppp::lobby::runtime::SessionContentWarning();
    bool expected=false;if(g_session_unmapped_latch.compare_exchange_strong(expected,true,std::memory_order_acq_rel))
        Log("session-map/local-origin rejected desired=%d host=%d local=%d map=%d -> defer publication",
            desired,host,local,int(mapValid));
    return -1;
}
static void SessionResetLobbyState() noexcept {
    ObserveCommittedMissionSlot(-1);
    SessionHostAtomic().store(0,std::memory_order_release);
    SessionPendingAtomic().store(-1,std::memory_order_release);
    SessionClearTranslation();
    {SessionExclusive lock;g_session_owner_puid.fill(0);g_session_owner_valid=false;g_session_hello_sent.clear();g_session_unmapped_latch.store(false,std::memory_order_release);}
    SessionV3ResetState();
}
static void SessionObserveHostOwnership(bool host) noexcept {
    SessionHostAtomic().store(host?1:0,std::memory_order_release);
    if(host){
        SessionPendingAtomic().store(-1,std::memory_order_release);
        mppp::lobby::runtime::ClearSessionContentWarning();
    }
    if(g_session_v3_experimental){SessionV3Exclusive lock;g_session_v3_runtime.set_host_owned(host);}
    Log("session-host-ownership host=%d",host?1:0);
}
extern "C" void __fastcall edf6mlSessionObserveLobbyOwner(void* owner) noexcept {
    std::array<char,kSessionPuidTextBytes> text{};
    if(!SessionPuidText(owner,text)){
        {SessionExclusive lock;g_session_owner_puid.fill(0);g_session_owner_valid=false;g_session_hello_sent.clear();}
        SessionPendingAtomic().store(-1,std::memory_order_release);
        SessionClearTranslation();g_session_unmapped_latch.store(false,std::memory_order_release);
        return;
    }
    bool changed=false;
    {
        SessionExclusive lock;
        changed=!g_session_owner_valid||std::strcmp(g_session_owner_puid.data(),text.data())!=0;
        g_session_owner_puid=text;g_session_owner_valid=true;
        if(changed)g_session_hello_sent.clear();
    }
    if(changed){
        // Pending host-slot and translation are both owner-bound. Never allow a
        // stale UserSync from the previous owner to satisfy a later state-4
        // check merely because the next host reused the same physical MPxx.
        SessionPendingAtomic().store(-1,std::memory_order_release);
        SessionClearTranslation();g_session_unmapped_latch.store(false,std::memory_order_release);
        Log("session-owner observed puid=%s -> owner-bound session state reset",text.data());
    }
}
extern "C" void __fastcall edf6mlSessionObserveLobbyOwnerAndRoom(void* owner,void* room) noexcept {
    edf6mlSessionObserveLobbyOwner(owner);
    if(!g_session_v3_experimental)return;
    try{
        std::array<char,kSessionPuidTextBytes> text{};
        if(!SessionPuidText(owner,text)||!room){SessionV3ResetState();return;}
        SessionV3Exclusive lock;
        if(!SessionV3ObserveRoomLocked(room,text.data())){g_session_v3_runtime.room_reset();SessionClearTranslation();g_session_v3_room_digest.clear();g_session_v3_owner_text.clear();Log("session-v3 room snapshot FAIL");return;}
        if(SessionHostAtomic().load(std::memory_order_acquire)!=0){
            const int active=mppp::lobby::runtime::ActivePack();
            if(active>=3){const auto e=SessionV3SelectionLocked(active);if(e==edf6ml::sessionv3::eventrt::TriggerEffect::BroadcastSent)Log("session-v3 proactive HELLO slot=%d",active);}
        }
    }catch(...){SessionV3ResetState();Log("session-v3 owner/room exception -> state reset");}
}
static bool SessionPeerIsOwner(void* peer) noexcept {
    std::array<char,kSessionPuidTextBytes> text{};if(!SessionPuidText(peer,text))return false;
    SessionShared lock;return g_session_owner_valid&&std::strcmp(g_session_owner_puid.data(),text.data())==0;
}
static bool SessionOwnerResolved() noexcept {SessionShared lock;return g_session_owner_valid;}
static const edf6ml::sessionrt::Entry* SessionEntryByPhysicalSlot(int slot) noexcept {
    const edf6ml::sessionrt::Entry* found=nullptr;
    for(const auto& e:g_session_catalog)if(e.physical_slot==slot){if(found)return nullptr;found=&e;}
    return found;
}
static bool LoadSessionCatalog(){
    g_session_catalog.clear();SessionResetLobbyState();
    std::string text;
    if(!ReadGameFile(L"Mods\\.edf6ml\\shadow\\SESSION_CONTENT_V1.tsv",text)){
        Log("session-catalog missing");return false;
    }
    try{
        if(!edf6ml::sessionrt::ParseCatalog(text,g_session_catalog)){Log("session-catalog parse FAIL");return false;}
        g_session_v3_aliases.clear();g_session_v3_legacy_grants.clear();
        if(g_session_v3_experimental){
            std::string bridge;
            if(ReadGameFile(L"Mods\\.edf6ml\\shadow\\SOURCE_BRIDGE_V1.tsv",bridge)){
                if(!edf6ml::sessionrt::sourcebridge::ParseReport(bridge,g_session_v3_aliases)){Log("session-v3 source-bridge parse FAIL");return false;}
            }else Log("session-v3 source-bridge absent -> direct identity only");
            std::string legacy;
            if(ReadGameFile(L"Mods\\.edf6ml\\LEGACY_SESSION_AUTH_V1.tsv",legacy)){
                std::vector<edf6ml::sessionv3::legacycfg::Grant> parsed;
                if(!edf6ml::sessionv3::legacycfg::Parse(legacy,parsed)){
                    g_session_v3_legacy_grants.clear();
                    Log("session-v3 explicit legacy auth malformed -> all legacy grants refused");
                }else{
                    g_session_v3_legacy_grants.reserve(parsed.size());
                    for(auto& grant:parsed)g_session_v3_legacy_grants.push_back({std::move(grant.puid),grant.slot});
                }
            }
        }
        g_session_v3_runtime.configure(g_session_v3_experimental,g_session_catalog,g_session_v3_aliases,g_session_v3_legacy_grants);
    }catch(...){g_session_catalog.clear();g_session_v3_aliases.clear();g_session_v3_legacy_grants.clear();Log("session-catalog allocation/parse FAIL");return false;}
    Log("session-catalog PASS entries=%llu channel=0x%02x v3=%u aliases=%llu explicit-legacy=%llu",
        static_cast<unsigned long long>(g_session_catalog.size()),unsigned(edf6ml::sessionrt::kChannel),g_session_v3_experimental?1u:0u,
        static_cast<unsigned long long>(g_session_v3_aliases.size()),static_cast<unsigned long long>(g_session_v3_legacy_grants.size()));
    return true;
}
static bool SessionSend(void* handle,const SessionRecvOptions* receiveOptions,const void* socket,void* peer,const std::vector<std::uint8_t>& frame) noexcept {
    if(!handle||!receiveOptions||!receiveOptions->LocalUserId||!socket||!peer||frame.empty()||frame.size()>std::numeric_limits<std::uint32_t>::max()||!g_session_eos_send)return false;
    SessionSendOptions options{};
    options.ApiVersion=3;
    options.LocalUserId=receiveOptions->LocalUserId;
    options.RemoteUserId=peer;
    options.SocketId=socket;
    options.Channel=edf6ml::sessionrt::kChannel;
    options.DataLengthBytes=static_cast<std::uint32_t>(frame.size());
    options.Data=frame.data();
    options.bAllowDelayedDelivery=0;
    options.Reliability=kSessionReliabilityReliableUnordered;
    options.bDisableAutoAcceptConnection=1;
    const int result=g_session_eos_send(handle,&options);
    if(result==0)return true;
    if(result==1&&g_session_eos_accept){
        SessionAcceptOptions accept{};
        accept.ApiVersion=1;
        accept.LocalUserId=receiveOptions->LocalUserId;
        accept.RemoteUserId=peer;
        accept.SocketId=socket;
        (void)g_session_eos_accept(handle,&accept);
    }
    return false;
}
static bool SessionHelloSuppressed(std::string_view peer,const edf6ml::sessionrt::Entry& e,ULONGLONG now) noexcept {
    SessionShared lock;
    for(const auto& row:g_session_hello_sent){
        if(row.peer!=peer||row.logical_key!=e.logical_key||row.host_slot!=e.physical_slot||
           !edf6ml::sessionrt::SameDigest(row.content_sha256,e.content_sha256)||
           !edf6ml::sessionrt::SameDigest(row.schema_sha256,e.schema_sha256))continue;
        if(row.terminal)return true;
        return now>=row.last_tx_tick && now-row.last_tx_tick<1500;
    }
    return false;
}
static void SessionRememberHello(std::string peer,const edf6ml::sessionrt::Entry& e,ULONGLONG now){
    SessionExclusive lock;
    for(auto& row:g_session_hello_sent)if(row.peer==peer){
        row.peer=std::move(peer);row.logical_key=e.logical_key;row.content_sha256=e.content_sha256;row.schema_sha256=e.schema_sha256;
        row.host_slot=e.physical_slot;row.last_tx_tick=now;row.terminal=false;row.reply_status=edf6ml::sessionrt::Status::InvalidMessage;return;
    }
    if(g_session_hello_sent.size()>=kSessionPeerStateCapacity)g_session_hello_sent.erase(g_session_hello_sent.begin());
    SessionHelloSent row;row.peer=std::move(peer);row.logical_key=e.logical_key;row.content_sha256=e.content_sha256;row.schema_sha256=e.schema_sha256;
    row.host_slot=e.physical_slot;row.last_tx_tick=now;g_session_hello_sent.push_back(std::move(row));
}
static void SessionMarkVerifiedMatch(std::string_view peer,const edf6ml::sessionrt::Entry& e) noexcept {
    SessionExclusive lock;
    for(auto& row:g_session_hello_sent){
        if(row.peer==peer&&row.logical_key==e.logical_key&&row.host_slot==e.physical_slot&&
           edf6ml::sessionrt::SameDigest(row.content_sha256,e.content_sha256)&&
           edf6ml::sessionrt::SameDigest(row.schema_sha256,e.schema_sha256)){
            row.terminal=true;row.reply_status=edf6ml::sessionrt::Status::Match;return;
        }
    }
}
static void SessionMaybeHostHello(void* handle,const SessionRecvOptions* receiveOptions,const void* socket,void* peer) noexcept {
    if(!peer||!mppp::lobby::runtime::HostOwnsLock())return;
    const int active=mppp::lobby::runtime::ActivePack();if(active<3)return;
    const auto* entry=SessionEntryByPhysicalSlot(active);
    if(!entry){Log("session-host active custom slot=%d missing/ambiguous catalog -> fail-closed",active);return;}
    std::array<char,kSessionPuidTextBytes> peerText{};if(!SessionPuidText(peer,peerText))return;
    const ULONGLONG now=GetTickCount64();
    if(SessionHelloSuppressed(peerText.data(),*entry,now))return;
    try{
        auto frame=edf6ml::sessionrt::Encode(edf6ml::sessionrt::Type::Hello,edf6ml::sessionrt::Status::Match,active,entry->logical_key,entry->content_sha256,entry->schema_sha256);
        if(SessionSend(handle,receiveOptions,socket,peer,frame)){
            SessionRememberHello(peerText.data(),*entry,now);
            Log("session-hello tx peer=%s logical=%s host-slot=%d",peerText.data(),entry->logical_key.c_str(),active);
        }
    }catch(...){Log("session-hello allocation FAIL");}
}
static void SessionHandleHello(void* handle,const SessionRecvOptions* receiveOptions,const void* socket,void* peer,const edf6ml::sessionrt::Frame& hello) noexcept {
    if(!SessionPeerIsOwner(peer)){
        // Once owner identity is known, foreign peers cannot invalidate a valid
        // owner-derived translation by sending an E6MS-looking HELLO. If owner
        // identity is unresolved, fail closed and discard owner-bound state.
        if(!SessionOwnerResolved()){
            SessionPendingAtomic().store(-1,std::memory_order_release);
            SessionClearTranslation();g_session_unmapped_latch.store(false,std::memory_order_release);
            Log("session-hello rejected: owner unresolved -> owner-bound state cleared");
        }else Log("session-hello ignored from authenticated non-owner peer");
        return;
    }
    const auto resolution=edf6ml::sessionrt::Resolve(hello,g_session_catalog);
    int replySlot=3;std::string_view content=hello.content_sha256,schema=hello.schema_sha256;
    if(resolution.entry){replySlot=resolution.local_slot;content=resolution.entry->content_sha256;schema=resolution.entry->schema_sha256;}
    try{
        auto reply=edf6ml::sessionrt::Encode(edf6ml::sessionrt::Type::Reply,resolution.status,replySlot,hello.logical_key,content,schema);
        if(resolution.status==edf6ml::sessionrt::Status::Match){
            // Owner-verified matching HELLO is sufficient to install the local
            // translation. REPLY delivery is diagnostic/host admission state.
            SessionSetTranslation(hello.slot,resolution.local_slot);
        }else{
            SessionClearTranslation();
            // EOS receive callbacks never create HUi objects. Queue a once-per-lobby
            // warning and let an existing synchronous HUi seam present it later.
            mppp::lobby::runtime::SessionContentWarning();
        }
        const bool sent=SessionSend(handle,receiveOptions,socket,peer,reply);
        Log("session-hello %s logical=%s host-slot=%d local-slot=%d reply=%s",edf6ml::sessionrt::StatusName(resolution.status),hello.logical_key.c_str(),hello.slot,resolution.local_slot,sent?"sent":"not-sent");
    }catch(...){SessionClearTranslation();Log("session-reply allocation FAIL");}
}
static void SessionHandleReply(void* peer,const edf6ml::sessionrt::Frame& reply) noexcept {
    if(!mppp::lobby::runtime::HostOwnsLock())return;
    const int active=mppp::lobby::runtime::ActivePack();const auto* entry=SessionEntryByPhysicalSlot(active);
    std::array<char,kSessionPuidTextBytes> peerText{};const bool havePeer=SessionPuidText(peer,peerText);
    const bool identity=entry&&reply.logical_key==entry->logical_key;
    // A wire MATCH cannot be trusted without the matching local content and
    // session schema. The remote peer's physical MPxx may legitimately differ.
    const bool match=identity&&reply.status==edf6ml::sessionrt::Status::Match&&
        edf6ml::sessionrt::ValidSlot(reply.slot)&&
        edf6ml::sessionrt::SameDigest(reply.content_sha256,entry->content_sha256)&&
        edf6ml::sessionrt::SameDigest(reply.schema_sha256,entry->schema_sha256);
    if(reply.status==edf6ml::sessionrt::Status::Match&&!match){
        Log("session-reply peer=%s rejected unverified MATCH logical=%s client-slot=%d -> retry",havePeer?peerText.data():"<unknown>",reply.logical_key.c_str(),reply.slot);
        return;
    }
    // Only an exact verified MATCH is terminally suppressible in V1. Negative
    // replies do not echo a request generation and Hash/Schema mismatch frames
    // may carry client-local digests, so treating them as terminal can bind a
    // stale refusal to a later same-key/same-slot HELLO.
    if(havePeer&&entry&&match)SessionMarkVerifiedMatch(peerText.data(),*entry);
    Log("session-reply peer=%s status=%s logical=%s client-slot=%d identity=%s",havePeer?peerText.data():"<unknown>",edf6ml::sessionrt::StatusName(reply.status),reply.logical_key.c_str(),reply.slot,match?"MATCH":"FAIL");
}
static void SessionHandleFrame(void* handle,const SessionRecvOptions* receiveOptions,const void* socket,void* peer,const void* data,std::size_t bytes) noexcept {
    edf6ml::sessionrt::Frame frame;
    try{
        if(!edf6ml::sessionrt::Decode(data,bytes,frame)){Log("session-rx invalid E6MS frame bytes=%llu",static_cast<unsigned long long>(bytes));return;}
        if(frame.type==edf6ml::sessionrt::Type::Hello)SessionHandleHello(handle,receiveOptions,socket,peer,frame);
        else SessionHandleReply(peer,frame);
    }catch(...){SessionClearTranslation();Log("session-rx exception -> fail-closed");}
}
static bool SessionLooksLikeOwnedFrame(const void* data,std::size_t bytes) noexcept {
    if(!data||bytes<edf6ml::sessionrt::kMagic.size())return false;
    return std::memcmp(data,edf6ml::sessionrt::kMagic.data(),edf6ml::sessionrt::kMagic.size())==0;
}
extern "C" int __cdecl edf6mlSessionHookEosReceive(void* handle,const SessionRecvOptions* opt,void** outPeer,void* outSocket,std::uint8_t* outChannel,void* outData,std::uint32_t* outBytes) noexcept {
    if(!g_session_receive_downstream)return -1;
    for(;;){
        const int r=g_session_receive_downstream(handle,opt,outPeer,outSocket,outChannel,outData,outBytes);
        if(r!=0)return r;
        void* peer=(outPeer&&*outPeer)?*outPeer:nullptr;
        if(outChannel&&*outChannel==edf6ml::sessionrt::kChannel&&outBytes&&SessionLooksLikeOwnedFrame(outData,*outBytes)){
            if(peer&&g_session_v3_experimental){
                const auto kind=edf6ml::sessionrt::dispatch::Classify(outData,*outBytes,true);
                if(kind==edf6ml::sessionrt::dispatch::Kind::V1)SessionHandleFrame(handle,opt,outSocket,peer,outData,*outBytes);
                else if(kind==edf6ml::sessionrt::dispatch::Kind::V3){
                    try{
                        std::array<char,kSessionPuidTextBytes> peerText{};
                        if(SessionPuidText(peer,peerText)){
                            SessionV3Exclusive lock;
                            const auto vr=g_session_v3_runtime.receive(peerText.data(),outData,*outBytes,SessionV3SendApi(),GetTickCount64(),kSessionV3AttemptTimeoutMs);
                            if(vr.invalidate_mapping)SessionClearTranslation();
                            if(vr.vanilla_reset_applied&&vr.vanilla_slot>=0&&vr.vanilla_slot<3){
                                // Authenticated owner+room+generation control frame. This is the
                                // only V3 path allowed to disarm a stale custom pending slot; a
                                // transient native MP00/01 UserSync alone still cannot do so.
                                SessionPendingAtomic().store(-1,std::memory_order_release);SessionClearTranslation();
                                g_session_unmapped_latch.store(false,std::memory_order_release);
                                Log("session-v3 vanilla reset applied slot=%d",vr.vanilla_slot);
                            }
                            if(vr.mapping_ready&&vr.host_slot>=3&&vr.local_slot>=3){SessionSetTranslation(vr.host_slot,vr.local_slot);Log("session-v3 client mapping host=%d local=%d",vr.host_slot,vr.local_slot);}
                        }
                    }catch(...){SessionClearTranslation();Log("session-v3 rx exception -> translation cleared");}
                }else Log("session-v3 unsupported owned frame version");
            }else if(peer)SessionHandleFrame(handle,opt,outSocket,peer,outData,*outBytes);
            continue; // consume only channel 0xE7 packets carrying E6MS magic
        }
        if(peer&&!g_session_v3_experimental)SessionMaybeHostHello(handle,opt,outSocket,peer);
        return r; // all vanilla, 0xE6 Hard Reconnect and foreign 0xE7 traffic pass through
    }
}
extern "C" int __fastcall edf6mlSessionReadyWaitShouldEnter(void*) noexcept {
    if(!g_session_v3_experimental)return 1;
    if(SessionHostAtomic().load(std::memory_order_acquire)==0)return 1; // client remains protected by state-4 map gate
    const int active=mppp::lobby::runtime::ActivePack();
    try{
        SessionV3Exclusive lock;
        const auto r=g_session_v3_runtime.readywait(active,SessionV3QueryApi(),SessionV3SendApi(),GetTickCount64(),kSessionV3AttemptTimeoutMs);
        const bool allow=r.effect==edf6ml::admission::v3integration::ReadyEffect::Allow||r.effect==edf6ml::admission::v3integration::ReadyEffect::NativeVanilla;
        if(allow&&active>=3)Log("session-v3 ReadyWait verified permit slot=%d",active);
        else if(!allow)Log("session-v3 ReadyWait veto slot=%d effect=%u state=%u reason=%u",active,unsigned(r.effect),unsigned(r.barrier.state),unsigned(r.barrier.reason));
        return allow?1:0;
    }catch(...){Log("session-v3 ReadyWait exception -> veto");return 0;}
}
// Called ONLY at the proven synchronous HUiRoom state-4 callback. Fail-stop
// rather than applying a guessed MPxx or replaying one-shot MissionWait events.
extern "C" int __fastcall edf6mlSessionCanEnterState4() noexcept {
    const int desired=SessionPendingAtomic().load(std::memory_order_acquire);
    const int active=mppp::lobby::runtime::ActivePack();
    const int sessionHost=SessionHostAtomic().load(std::memory_order_acquire);
    const int lobbyHost=mppp::lobby::runtime::HostOwnsLock()?1:0;
    if(sessionHost!=0&&active>=3){
        // State-4 is the final authority. Do not depend on the native UI calling
        // ReadyWait a second time after asynchronous peer replies arrive: re-run
        // the same fresh owner/room/roster/selection barrier here. If replies are
        // already complete this grants the permit; otherwise it remains blocked.
        try{
            SessionV3Exclusive lock;
            const auto vr=g_session_v3_runtime.readywait(active,SessionV3QueryApi(),SessionV3SendApi(),GetTickCount64(),kSessionV3AttemptTimeoutMs);
            const bool verified=vr.effect==edf6ml::admission::v3integration::ReadyEffect::Allow;
            if(verified){
                Log("session-state4 ALLOW host freshly-verified slot=%d desired=%d lobby-host=%d",active,desired,lobbyHost);
                return 1;
            }
            Log("session-state4 BLOCK host custom active=%d desired=%d effect=%u state=%u reason=%u lobby-host=%d",
                active,desired,unsigned(vr.effect),unsigned(vr.barrier.state),unsigned(vr.barrier.reason),lobbyHost);
        }catch(...){Log("session-state4 BLOCK host custom barrier exception active=%d desired=%d",active,desired);}
        return 0;
    }
    if(desired<3){
        Log("session-state4 ALLOW native desired=%d active=%d session-host=%d lobby-host=%d",desired,active,sessionHost,lobbyHost);
        return 1;
    }
    if(sessionHost!=0){
        Log("session-state4 ALLOW host noncustom desired=%d active=%d session-host=%d lobby-host=%d",desired,active,sessionHost,lobbyHost);
        return 1;
    }
    const int host=SessionMapHostAtomic().load(std::memory_order_relaxed);
    const int local=SessionMapLocalAtomic().load(std::memory_order_relaxed);
    bool matched=SessionMapValidAtomic().load(std::memory_order_acquire)!=0 &&
        host==desired && edf6ml::sessionrt::ValidSlot(local) &&
        SessionEntryByPhysicalSlot(local)!=nullptr;
    if(matched&&g_session_v3_experimental){
        SessionV3Exclusive lock;
        const auto verified=g_session_v3_runtime.client_user_sync(desired,GetTickCount64());
        matched=verified.effect==edf6ml::admission::v3model::PublishEffect::PublishLocal&&verified.slot==local;
        if(!matched)SessionClearTranslation();
    }
    // A late MATCH does not rewind an already-consumed UserSync. Demand that
    // the native active slot is actually the matched local MP before state-4.
    if(matched && active==local){
        Log("session-state4 ALLOW client desired=%d host=%d local=%d active=%d",desired,host,local,active);
        return 1;
    }
    Log("session-state4 BLOCK custom desired=%d host=%d local=%d active=%d matched=%d; rejoin required",
        desired,host,local,active,int(matched));
    mppp::lobby::runtime::SessionContentWarning();
    (void)mppp::lobby::runtime::TryPresentPendingWarning();
    return 0;
}
static bool InstallSessionReceiveIat(std::uint8_t* base,edf6ml::hook::Transaction& tx) noexcept {
    g_session_receive_iat_slot=reinterpret_cast<void**>(base+kSessionReceiveIatRva);
    if(!g_session_receive_iat_slot||!*g_session_receive_iat_slot)return false;
    if(*g_session_receive_iat_slot==reinterpret_cast<void*>(&edf6mlSessionHookEosReceive))return false;
    g_session_receive_downstream=reinterpret_cast<SessionReceiveFn>(*g_session_receive_iat_slot);
    void* hook=reinterpret_cast<void*>(&edf6mlSessionHookEosReceive);
    return tx.Apply(g_session_receive_iat_slot,&hook,sizeof(hook));
}

static bool Utf8Path(std::string_view u,std::wstring& out){
    if(u.empty()||u.size()>32767)return false;
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,u.data(),int(u.size()),nullptr,0);
    if(n<=0)return false;
    out.assign(std::size_t(n),L'\0');
    return MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,u.data(),int(u.size()),out.data(),n)==n;
}
static bool RegularUtf8Path(std::string_view u){std::wstring w;if(!Utf8Path(u,w))return false;const DWORD a=GetFileAttributesW(w.c_str());return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)==0;}
static bool ModuleFileDigestMatches(const edf6ml::managedplan::ModuleRow& r){if(!r.required)return true;std::wstring path;if(!Utf8Path(r.path,path))return false;std::string digest;return FileSha256Hex(std::filesystem::path(path),digest)&&digest==r.sha256;}
static bool ValidateOrdinaryModuleContentAgainstBundles(const std::vector<edf6ml::managedplan::ModuleRow>& rows,std::string& error){
    std::set<std::string> bdl;for(const auto&r:rows)if(r.required)bdl.insert(r.sha256);if(bdl.empty())return true;
    for(const auto&r:rows)if(!r.required){std::wstring path;if(!Utf8Path(r.path,path)){error="ordinary module path invalid";return false;}std::string digest;if(!FileSha256Hex(std::filesystem::path(path),digest)){error="ordinary module hash failed";return false;}if(bdl.count(digest)){error="bundle/package module content collision: "+edf6ml::managedplan::module_basename_key(r.path);return false;}}
    return true;
}
static bool LoadManagedPlanMetadata(bool includeLegacyModules,bool includeBundleModules){
    std::string mt,pt,error;std::vector<edf6ml::managedplan::ModuleRow> modules,selected;std::vector<edf6ml::managedplan::PatchSourceRow> patches;
    if(!ReadGameFile(L"Mods\\.edf6ml\\shadow\\MODULE_PLAN.txt",mt)){Log("module-plan missing");return false;}
    if(!edf6ml::managedplan::ParseModulePlan(mt,modules,&error)){Log("module-plan invalid: %s",error.c_str());return false;}
    selected.reserve(modules.size());
    for(const auto&r:modules){
        const bool bundle=r.required;
        if((bundle&&!includeBundleModules)||(!bundle&&!includeLegacyModules))continue;
        if(!RegularUtf8Path(r.path)){Log("module-plan path missing/invalid UTF-8");return false;}
        if(!ModuleFileDigestMatches(r)){Log("bundle-module SHA mismatch during preflight");return false;}
        selected.push_back(r);
    }
    if(includeLegacyModules){
        if(!ReadGameFile(L"Mods\\.edf6ml\\shadow\\PATCH_SOURCES_V1.tsv",pt)){Log("patch-source-plan missing");return false;}
        error.clear();if(!edf6ml::managedplan::ParsePatchSources(pt,patches,&error)){Log("patch-source-plan invalid: %s",error.c_str());return false;}
        for(const auto&r:patches){std::wstring display;if(!RegularUtf8Path(r.path)||!Utf8Path(r.display,display)){Log("patch-source-plan path/display missing or invalid UTF-8");return false;}}
    }
    std::vector<edf6ml::managedplan::ExternalModuleIdentity> globals;
    if(includeLegacyModules&&!DiscoverGlobalModuleIdentities(globals)){Log("global module identity preflight FAIL");return false;}
    if(includeLegacyModules){std::vector<std::string> globalNames;globalNames.reserve(globals.size());for(const auto&g:globals)globalNames.push_back(g.name);error.clear();if(!edf6ml::pluginownership::validate_global_dlls(globalNames,&error)){Log("plugin ownership preflight FAIL: %s",error.c_str());return false;}}
    error.clear();if(!ValidateOrdinaryModuleContentAgainstBundles(selected,error)){Log("module collision preflight FAIL: %s",error.c_str());return false;}
    error.clear();if(!edf6ml::managedplan::ValidateModuleCollisionPolicy(selected,includeBundleModules?globals:std::vector<edf6ml::managedplan::ExternalModuleIdentity>{},&error)){Log("module collision preflight FAIL: %s",error.c_str());return false;}
    g_isolated_module_plan=std::move(selected);
    Log("managed-plans OK modules=%llu patches=%llu legacy=%u bundle=%u",static_cast<unsigned long long>(g_isolated_module_plan.size()),static_cast<unsigned long long>(patches.size()),includeLegacyModules?1u:0u,includeBundleModules?1u:0u);return true;
}

// ---- Bundle music banks (see edf6ml/music_banks.hpp) -------------------------------------------------------------
// RVAs for EDF.dll 678CCB46. Every site is checked to still call what it called in that build before any is changed.
constexpr std::uintptr_t kMusicBankLoadRva=0x7AA440;      // (BankRef* out, wstring* path, type, flag, byte) -> bool
constexpr std::uintptr_t kMusicCueIdRva=0x7AA150;         // (BankRef*, const char* cue) -> cue id or -1
constexpr std::uintptr_t kMusicPlayNameRva=0x7AA7B0;      // (BankRef*, const char* cue, float, float, handle*, u64) -> bool
constexpr std::uintptr_t kMusicPlayIdRva=0x7AA700;        // (BankRef*, PlayParams*, handle*, u64) -> bool
constexpr std::uintptr_t kMusicNowIdRva=0x7A8920;         // (handle*) -> id of the cue playing on it
constexpr std::uintptr_t kMusicBankReleaseRva=0x7AAD00;   // (BankRef*): the cache reference given back
constexpr std::uintptr_t kMusicLoadSite=0x7B095C;         // SeManager constructor: the game's music bank
constexpr std::uintptr_t kMusicReleaseSite=0x7B0DDA;      // SeManager destructor: the music bank given back
constexpr std::uintptr_t kMusicNowSite=0x7B27E3;          // Bgm
constexpr std::uintptr_t kMusicCueIdSites[]={0x7B27F8,0x7B2F3B,0x7B2E7B};   // Bgm, Bgm2, CrossFadeBgm2
constexpr std::uintptr_t kMusicPlayNameSites[]={0x7B283D,0x7B162C};          // Bgm, CrossFadeBgm
constexpr std::uintptr_t kMusicPlayIdSites[]={0x7B2F76,0x7B2EB5};            // Bgm2, CrossFadeBgm2
constexpr std::uintptr_t kPresetByNameRva=0x7B16F0;       // (SeManager*, SePreset* out, const wchar_t* name, bool) -> known
// PlaySe(name) of a mission (0x1B7F40 -> 0x7B2860, unplaced) and Object.PlaySe(name) (0x1C10F0 -> 0x7B2A80, placed).
constexpr std::uintptr_t kPresetSites[]={0x7B289E,0x7B2AC2};
constexpr std::ptrdiff_t kBankInNode=0x48;                // the SoundBank a preset points at lies here in a bank's cache node
constexpr int kEffectBankFlag=1;     // as the game loads TIKYUUX_SE.ACB (0x7B21F9): the effects player, mono HCA voices only
constexpr float kEffectReference=100.0f,kEffectCull=8.0f;   // metres at full volume; not started beyond 8 times that
constexpr int kMusicBankType=0x4D;   // a type no cue lookup asks for (SE 0, voices and music 1, EDF 4.1's bank 0x41)
// The flag the loader keeps at bank+0 picks the player a cue of the bank plays on (0x7ABBF0 -> 0x7AE0E0: 2 the music
// player, anything else player 0, which plays the effects). The game loads its music bank with 2 (0x7B094A); the
// loader itself does nothing else with it (0x7AA1E0 stores it, 0x7AE910 files the bank by address). 1.2.4-test.2 used
// 1, the flag of EDF 4.1's effects bank: its cues started (log "music-bank play") on the effects player and were not
// heard in the game (2026-12-20).
constexpr int kMusicBankFlag=2;
// CRI's own error messages, which this game build never shows (its callback 0x7AD140 hands them to an empty printf,
// 0x526B0), go to this log while Bundle music is on.
constexpr std::uintptr_t kCriErrSetCallbackRva=0x1082938;  // criErr_SetCallback(callback)
constexpr std::uintptr_t kCriErrCallbackSlotRva=0x210EFE8; // the callback criErr_Notify (0x10827F8) calls
constexpr std::uintptr_t kCriErrMessageRva=0x1082A24;      // (id, p1, p2) -> message, as the game's callback asks
constexpr std::uint8_t kCriErrSetCallbackStart[]={0x48,0x89,0x5C,0x24,0x08,0x57,0x48,0x83,0xEC,0x30,0x48,0x8B,0xD9};
constexpr std::uint8_t kCriErrMessageStart[]={0x48,0x83,0xEC,0x38,0x4C,0x8D,0x0D};
struct MusicBankRef { void* node; void* cache; };
struct MusicGameString { const wchar_t* data; std::uint64_t spare; std::uint64_t size; std::uint64_t capacity; };
struct MusicPlayParams { std::int32_t id; float volume; float pitch; std::int32_t pad; std::int64_t start_ms; std::int32_t a; std::int32_t b; };
static_assert(sizeof(MusicPlayParams)==0x20);
using MusicBankLoadFn=bool(__fastcall*)(MusicBankRef*,const MusicGameString*,int,int,std::uint64_t);
using MusicCueIdFn=std::int32_t(__fastcall*)(MusicBankRef*,const char*);
using MusicPlayNameFn=bool(__fastcall*)(MusicBankRef*,const char*,float,float,void*,std::uint64_t);
using MusicPlayIdFn=bool(__fastcall*)(MusicBankRef*,const MusicPlayParams*,void*,std::uint64_t);
using MusicNowIdFn=std::int32_t(__fastcall*)(void*);
using MusicReleaseFn=void(__fastcall*)(MusicBankRef*);
struct MusicBankSlot { MusicBankRef ref{}; std::wstring path; std::string logical; bool effects=false; };
struct PresetCue { void* bank; std::int32_t cue; std::int32_t pad; };
// What 0x7B3200 clears and 0x7B3840 fills from a SEPRESET row; five cues, one for each kind of ground.
struct SePreset { float position[4]; float interior; float reference; float cull; std::uint8_t flag; std::uint8_t pad[3]; PresetCue cues[5]; float pitch; float volume; std::uint8_t tail[8]; };
static_assert(sizeof(SePreset)==0x80&&offsetof(SePreset,cues)==0x20&&offsetof(SePreset,pitch)==0x70);
using PresetByNameFn=bool(__fastcall*)(void*,SePreset*,const wchar_t*,bool);
static std::vector<edf6ml::music::BankRow> g_music_rows,g_voice_rows;
static std::unordered_map<std::string,edf6ml::music::VoiceCaption> g_voice_captions;
static std::array<MusicBankSlot,edf6ml::music::kMaxBanks> g_music_banks{};
static std::size_t g_music_bank_count=0;            // loaded banks (game thread: SeManager constructor / destructor)
static std::int32_t g_music_now_bank=-1,g_music_now_raw=-1;   // a Bundle cue started on the music handle
static std::atomic<long> g_music_plays{0};
static edf6ml::hook::NearThunks g_music_thunks;
using CriErrCallbackFn=void(__fastcall*)(const char*,std::uint32_t,std::uint32_t,std::uint32_t*);
using CriErrSetCallbackFn=void(__fastcall*)(CriErrCallbackFn);
using CriErrMessageFn=const char*(__fastcall*)(const char*,std::uint32_t,std::uint32_t);
static CriErrCallbackFn g_cri_err_next=nullptr;
static std::atomic<long> g_cri_err_lines{0};

static void __fastcall CriErrorLog(const char* id,std::uint32_t p1,std::uint32_t p2,std::uint32_t* params){
    const long n=++g_cri_err_lines;
    if(n<=64){
        const char* text=reinterpret_cast<CriErrMessageFn>(g_edf_base+kCriErrMessageRva)(id,p1,p2);
        std::array<char,640> line{};std::snprintf(line.data(),line.size(),"cri %s",text?text:(id?id:"?"));
        for(char& c:line)if(c=='\r'||c=='\n')c=' ';
        Log("%s",line.data());
    }else if(n==65)Log("cri: further messages not logged");
    if(g_cri_err_next)g_cri_err_next(id,p1,p2,params);
}
// After CRI is up (the SeManager constructor runs after it): ours first, then whatever the game had set.
static void LogCriErrors(){
    if(!g_edf_base||g_cri_err_next||std::memcmp(g_edf_base+kCriErrSetCallbackRva,kCriErrSetCallbackStart,sizeof kCriErrSetCallbackStart)!=0||
            std::memcmp(g_edf_base+kCriErrMessageRva,kCriErrMessageStart,sizeof kCriErrMessageStart)!=0){
        if(g_cri_err_next==nullptr&&g_edf_base)Log("cri-errors not logged: CRI's error functions are not where this build has them");
        return;
    }
    CriErrCallbackFn current=nullptr;std::memcpy(&current,g_edf_base+kCriErrCallbackSlotRva,sizeof current);
    if(current==&CriErrorLog)return;
    g_cri_err_next=current;
    reinterpret_cast<CriErrSetCallbackFn>(g_edf_base+kCriErrSetCallbackRva)(&CriErrorLog);
    Log("cri-errors logged (game callback %s)",current?"kept after ours":"none");
}

static void LoadMusicBankPlan(){
    g_music_rows.clear();g_voice_rows.clear();g_voice_captions.clear();std::string text;
    if(!ReadGameFile(L"Mods\\.edf6ml\\shadow\\MUSIC_BANKS_V1.tsv",text)){Log("music-banks none");return;}
    std::vector<edf6ml::music::BankRow> rows;std::string error;
    if(!edf6ml::music::ParsePlan(text,rows,&error)){Log("music-banks plan invalid (%s): Bundle music off",error.c_str());return;}
    for(const auto& r:rows){
        std::wstring rel;if(!Utf8Path("Mods/"+r.logical,rel)){Log("music-banks path not UTF-8: Bundle music off");return;}
        std::array<wchar_t,kWinPathCap> full{};if(!GamePath(rel.c_str(),full)||!IsRegularFile(full.data())){Log("music-banks missing %s: Bundle music off",r.logical.c_str());return;}
        std::string digest;if(!FileSha256Hex(std::filesystem::path(full.data()),digest)||digest!=r.sha256){Log("music-banks sha256 mismatch %s: Bundle music off",r.logical.c_str());return;}
    }
    for(auto& r:rows){if(!r.voice)g_music_rows.push_back(std::move(r));else if(!r.list)g_voice_rows.push_back(std::move(r));}
    Log("music-banks plan OK banks=%llu voice-banks=%llu",static_cast<unsigned long long>(g_music_rows.size()),static_cast<unsigned long long>(g_voice_rows.size()));
    if(!g_voice_rows.empty()){
        std::string captions;
        if(!ReadGameFile(L"Mods\\.edf6ml\\shadow\\VOICE_CAPTIONS_V1.tsv",captions)||!edf6ml::music::ParseCaptions(captions,g_voice_captions))Log("voice-captions plan missing or invalid: Bundle voices play without captions");
        else Log("voice-captions plan OK lines=%llu",static_cast<unsigned long long>(g_voice_captions.size()));
    }
}
// The Bundle banks load right after the game's music bank, through the same cached loader, with a path relative to the
// game folder that no prefix rule rewrites (./Mods/...): the game's stream and CRI's own file system both open it as is.
static void LoadMusicBanks(){
    if(g_music_bank_count||!g_edf_base)return;
    LogCriErrors();
    const auto load=reinterpret_cast<MusicBankLoadFn>(g_edf_base+kMusicBankLoadRva);
    for(const auto& r:g_music_rows){
        if(g_music_bank_count>=g_music_banks.size())break;
        auto& slot=g_music_banks[g_music_bank_count];
        if(!Utf8Path("./Mods/"+r.logical,slot.path)){continue;}
        for(auto& c:slot.path)if(c==L'\\')c=L'/';
        const MusicGameString gs{slot.path.c_str(),0,slot.path.size(),slot.path.size()<8?8:slot.path.size()};
        MusicBankRef ref{};
        const bool ok=load(&ref,&gs,kMusicBankType,r.effects?kEffectBankFlag:kMusicBankFlag,0);
        if(!ok||!ref.node||!ref.cache){Log("music-bank load FAIL %s (ok=%d)",r.logical.c_str(),ok?1:0);slot=MusicBankSlot{};continue;}
        slot.ref=ref;slot.logical=r.logical;slot.effects=r.effects;++g_music_bank_count;
        Log("%s-bank loaded %s",r.effects?"effect":"music",r.logical.c_str());
    }
}
static bool __fastcall MusicLoadHook(MusicBankRef* out,const MusicGameString* path,int type,int flag,std::uint64_t extra){
    const bool ok=reinterpret_cast<MusicBankLoadFn>(g_edf_base+kMusicBankLoadRva)(out,path,type,flag,extra);
    LoadMusicBanks();
    return ok;
}
static void __fastcall MusicReleaseHook(MusicBankRef* stock){
    const auto release=reinterpret_cast<MusicReleaseFn>(g_edf_base+kMusicBankReleaseRva);
    release(stock);
    for(std::size_t i=0;i<g_music_bank_count;++i){if(g_music_banks[i].ref.cache)release(&g_music_banks[i].ref);g_music_banks[i]=MusicBankSlot{};}
    if(g_music_bank_count)Log("music-banks released=%llu",static_cast<unsigned long long>(g_music_bank_count));
    g_music_bank_count=0;g_music_now_bank=-1;g_music_now_raw=-1;
}
// The first Bundle bank of the kind that knows the cue, or -1. The game's bank is always asked first.
static int MusicFindBank(const char* cue,std::int32_t& raw,bool effects=false){
    const auto id=reinterpret_cast<MusicCueIdFn>(g_edf_base+kMusicCueIdRva);
    for(std::size_t i=0;i<g_music_bank_count;++i){if(g_music_banks[i].effects!=effects)continue;const auto r=id(&g_music_banks[i].ref,cue);if(r!=-1&&edf6ml::music::Mappable(i,r)){raw=r;return int(i);}}
    return -1;
}
static void MusicSaid(const char* how,const char* cue,int bank){
    const long n=++g_music_plays;
    if(n<=16||(n&(n-1))==0)Log("music-bank %s '%s' from %s (play %ld)",how,cue?cue:"?",g_music_banks[std::size_t(bank)].logical.c_str(),n);
}
static std::int32_t __fastcall MusicCueIdHook(MusicBankRef* stock,const char* cue){
    const auto id=reinterpret_cast<MusicCueIdFn>(g_edf_base+kMusicCueIdRva);
    const auto r=id(stock,cue);if(r!=-1||!cue)return r;
    std::int32_t raw=-1;const int bank=MusicFindBank(cue,raw);
    return bank<0?-1:edf6ml::music::MapId(std::size_t(bank),raw);
}
static bool __fastcall MusicPlayNameHook(MusicBankRef* stock,const char* cue,float volume,float pitch,void* handle,std::uint64_t extra){
    const auto play=reinterpret_cast<MusicPlayNameFn>(g_edf_base+kMusicPlayNameRva);
    if(cue&&g_music_bank_count&&reinterpret_cast<MusicCueIdFn>(g_edf_base+kMusicCueIdRva)(stock,cue)==-1){
        std::int32_t raw=-1;const int bank=MusicFindBank(cue,raw);
        if(bank>=0){
            const bool ok=play(&g_music_banks[std::size_t(bank)].ref,cue,volume,pitch,handle,extra);
            if(ok){g_music_now_bank=bank;g_music_now_raw=raw;MusicSaid("play",cue,bank);}
            else Log("music-bank play FAIL '%s'",cue);
            return ok;
        }
    }
    const bool ok=play(stock,cue,volume,pitch,handle,extra);
    if(ok){g_music_now_bank=-1;g_music_now_raw=-1;}
    return ok;
}
static bool __fastcall MusicPlayIdHook(MusicBankRef* stock,const MusicPlayParams* params,void* handle,std::uint64_t extra){
    const auto play=reinterpret_cast<MusicPlayIdFn>(g_edf_base+kMusicPlayIdRva);
    if(params&&edf6ml::music::IsMapped(params->id)){
        const auto bank=edf6ml::music::BankOf(params->id);if(bank>=g_music_bank_count)return false;
        MusicPlayParams own=*params;own.id=edf6ml::music::RawOf(params->id);
        const bool ok=play(&g_music_banks[bank].ref,&own,handle,extra);
        if(ok){g_music_now_bank=int(bank);g_music_now_raw=own.id;MusicSaid("play-at",nullptr,int(bank));}
        else Log("music-bank play-at FAIL id=%d",own.id);
        return ok;
    }
    const bool ok=play(stock,params,handle,extra);
    if(ok){g_music_now_bank=-1;g_music_now_raw=-1;}
    return ok;
}
static std::int32_t __fastcall MusicNowIdHook(void* handle){
    const auto now=reinterpret_cast<MusicNowIdFn>(g_edf_base+kMusicNowIdRva)(handle);
    if(g_music_now_bank>=0&&now==g_music_now_raw)return edf6ml::music::MapId(std::size_t(g_music_now_bank),g_music_now_raw);
    return now;
}
// The game first. A name it does not have leaves the preset empty (no bank) and the sound silent; then a Bundle's cue
// of that name is put in, with the distances 0x7B3200 set for such a preset (full volume to 1000 m, heard to 4000 m)
// brought down to those of a sound of the field.
static bool __fastcall PresetByNameHook(void* manager,SePreset* out,const wchar_t* name,bool extra){
    const bool known=reinterpret_cast<PresetByNameFn>(g_edf_base+kPresetByNameRva)(manager,out,name,extra);
    std::array<char,65> cue{};std::int32_t raw=-1;
    if(known||!out||out->cues[0].bank||!edf6ml::music::CueFromWide(name,cue))return known;
    const int bank=MusicFindBank(cue.data(),raw,true);
    if(bank<0)return known;
    auto* owner=static_cast<std::uint8_t*>(g_music_banks[std::size_t(bank)].ref.node)+kBankInNode;
    for(auto& c:out->cues)c={owner,raw,0};
    out->reference=kEffectReference;out->cull=kEffectCull;
    MusicSaid("effect",cue.data(),bank);
    return true;
}
// ---- Bundle voice banks -------------------------------------------------------------------------------------------
// 7B2500(SeManager, path, by_language) loads a bank and appends it to the list at SeManager+0xE0; Voice and the Talk
// lines ask that list in order. 7044A0 drops the banks loaded with by_language=1 (7B2CD0) and loads those of the voice
// language, at start-up and whenever the language changes. Ours follow its last load the same way: the game's lines
// stay first, and each pass drops and loads ours with them. A bank that did not load leaves an empty entry nobody hears.
constexpr std::uintptr_t kVoiceBankLoadRva=0x7B2500;
constexpr std::uintptr_t kVoiceLastLoadSite=0x704C8F;        // tikyuu6_voice_dlc2.%LOCALE%.awb
constexpr std::uintptr_t kVoiceCueIdSites[]={0x7B2B97,0x7B2C67};   // the two walks of the list: only listened to, for the log
constexpr std::ptrdiff_t kVoiceListInManager=0xE0;
using VoiceBankLoadFn=void(__fastcall*)(void*,const wchar_t*,std::uint8_t);
struct VoiceListNode { VoiceListNode* next; VoiceListNode* prev; MusicBankRef ref; };
static std::vector<std::pair<void*,std::string>> g_voice_nodes;   // cache node of a loaded bank, its path (game thread)
static std::atomic<long> g_voice_plays{0};
// What the sites called when ours went in: the game's functions, or the hooks a plugin put there.
static VoiceBankLoadFn g_voice_load_next=nullptr;
static std::array<MusicCueIdFn,std::size(kVoiceCueIdSites)> g_voice_cue_next{};
static void __fastcall VoiceLastLoadHook(void* manager,const wchar_t* path,std::uint8_t by_language){
    const auto load=reinterpret_cast<VoiceBankLoadFn>(g_edf_base+kVoiceBankLoadRva);
    g_voice_load_next(manager,path,by_language);g_voice_nodes.clear();
    LogCriErrors();
    if(!manager)return;
    for(const auto& r:g_voice_rows){
        std::wstring own;if(!Utf8Path("./Mods/"+r.logical,own))continue;
        for(auto& c:own)if(c==L'\\')c=L'/';
        load(manager,own.c_str(),1);
        const auto* head=*reinterpret_cast<VoiceListNode* const*>(static_cast<const std::uint8_t*>(manager)+kVoiceListInManager);
        const auto* last=head?head->prev:nullptr;
        if(!last||last==head||!last->ref.node||!last->ref.cache){Log("voice-bank load FAIL %s",r.logical.c_str());continue;}
        g_voice_nodes.emplace_back(last->ref.node,r.logical);
        Log("voice-bank loaded %s",r.logical.c_str());
    }
}
template<std::size_t Site> static std::int32_t __fastcall VoiceCueIdHook(MusicBankRef* bank,const char* cue){
    const auto id=g_voice_cue_next[Site](bank,cue);
    if(id!=-1&&bank)for(const auto& n:g_voice_nodes)if(n.first==bank->node){
        const long k=++g_voice_plays;if(k<=16||(k&(k-1))==0)Log("voice-bank play '%s' from %s (play %ld)",cue?cue:"?",n.second.c_str(),k);
        break;
    }
    return id;
}
// The caption of a line, 7B17F0(SeManager, out, key): the row of EDF6_VOICETABLE.<text language>.SGO, or a text that
// says the key is unknown. Only that answer is replaced, and only for a line a Bundle's bank has: the table, which other
// mods change too, stays as it is, and its rows win. A line without a caption shows none, as the game does it.
constexpr std::uintptr_t kVoiceCaptionRva=0x7B17F0;
constexpr std::uintptr_t kVoiceCaptionSites[]={0x5DB6A7,0x5DB99F,0x5DD5C5};
constexpr std::uintptr_t kVoiceCueSecondsRva=0x7A9F40;       // (BankRef*, cue id) -> seconds, as 7B1EB1 asks
constexpr std::uintptr_t kTextLanguageRva=0x20B2B30;         // dword: 0 ja, 1 en, 2 kr, 3 cn, 4 sc
constexpr std::uintptr_t kUnknownCaptionRva=0x17F0B50;
struct GameWString {
    union { wchar_t inline_text[8]; const wchar_t* heap; };std::uint64_t size;std::uint64_t capacity;
    std::wstring_view view() const noexcept { return {capacity<8?inline_text:heap,static_cast<std::size_t>(size)}; }
};
struct VoiceCaptionRow { GameWString name; GameWString caption; float shown; float recording; };
static_assert(sizeof(GameWString)==0x20&&offsetof(VoiceCaptionRow,shown)==0x40);
using VoiceCaptionFn=VoiceCaptionRow*(__fastcall*)(void*,VoiceCaptionRow*,const GameWString*);
using VoiceCueSecondsFn=float(__fastcall*)(MusicBankRef*,std::int32_t);
static std::array<VoiceCaptionFn,std::size(kVoiceCaptionSites)> g_voice_caption_next{};
static std::atomic<long> g_voice_captions_shown{0};
// The captions looked up and not yet on screen. The game puts a caption into its list of messages (7D7660, called at
// 7D9C21) with the scroll times ready; there a Bundle's one gets times that fit its recording.
constexpr std::uintptr_t kCaptionInsertSite=0x7D9C21;
constexpr std::uintptr_t kCaptionInsertRva=0x7D7660;
struct CaptionMessage {
    GameWString text;std::uint8_t unread[0x58];
    std::uint8_t scrolls;std::uint8_t pad[3];float height;float start;float end;
};
static_assert(offsetof(CaptionMessage,scrolls)==0x78&&offsetof(CaptionMessage,end)==0x84);
using CaptionInsertFn=void*(__fastcall*)(void*,void*,CaptionMessage*);
static CaptionInsertFn g_caption_insert_next=nullptr;
struct CaptionWaiting { std::array<wchar_t,edf6ml::music::kMaxCaptionUnits> text;std::size_t size;float recording;ULONGLONG since; };
static SRWLOCK g_caption_waiting_lock=SRWLOCK_INIT;
static std::array<CaptionWaiting,4> g_caption_waiting{};
static std::size_t g_caption_waiting_next=0;
static void CaptionWaits(std::wstring_view text,float recording) noexcept {
    AcquireSRWLockExclusive(&g_caption_waiting_lock);
    auto& w=g_caption_waiting[g_caption_waiting_next++%g_caption_waiting.size()];
    std::copy(text.begin(),text.end(),w.text.begin());w.size=text.size();w.recording=recording;w.since=GetTickCount64();
    ReleaseSRWLockExclusive(&g_caption_waiting_lock);
}
static void* __fastcall CaptionInsertHook(void* list,void* at,CaptionMessage* m){
    if(m&&m->scrolls){
        const auto shown=m->text.view();const ULONGLONG now=GetTickCount64();float recording=0;
        AcquireSRWLockExclusive(&g_caption_waiting_lock);
        for(auto& w:g_caption_waiting)   // the game puts one sign before and one after the text
            if(w.size&&now-w.since<=500&&shown.size()==w.size+2&&shown.substr(1,w.size)==std::wstring_view(w.text.data(),w.size)){recording=w.recording;w.size=0;break;}
        ReleaseSRWLockExclusive(&g_caption_waiting_lock);
        const float start=m->start,end=m->end;
        if(recording>0&&edf6ml::music::CaptionScroll(recording,m->height,m->start,m->end))
            Log("voice-caption scroll %.1f-%.1f s instead of %.1f-%.1f s",static_cast<double>(m->start),static_cast<double>(m->end),static_cast<double>(start),static_cast<double>(end));
    }
    return g_caption_insert_next(list,at,m);
}
static void BundleCaption(void* manager,VoiceCaptionRow* out,const char* cue) noexcept {
    if(!manager||!out||out->caption.view()!=reinterpret_cast<const wchar_t*>(g_edf_base+kUnknownCaptionRva))return;
    const auto* head=*reinterpret_cast<VoiceListNode* const*>(static_cast<const std::uint8_t*>(manager)+kVoiceListInManager);
    if(!head)return;
    for(auto* n=head->next;n&&n!=head;n=n->next){
        const auto id=reinterpret_cast<MusicCueIdFn>(g_edf_base+kMusicCueIdRva)(&n->ref,cue);if(id==-1)continue;
        bool ours=false;for(const auto& v:g_voice_nodes)ours=ours||v.first==n->ref.node;
        if(!ours)return;   // the first bank that has the line plays it
        std::array<wchar_t,edf6ml::music::kMaxCaptionUnits> text{};int units=0;
        if(const auto c=g_voice_captions.find(cue);c!=g_voice_captions.end()){
            std::int32_t language=1;std::memcpy(&language,g_edf_base+kTextLanguageRva,sizeof language);
            const auto& s=edf6ml::music::CaptionFor(c->second,language);
            units=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),text.data(),static_cast<int>(text.size()));
        }
        const std::wstring_view shown=units>0?std::wstring_view(text.data(),static_cast<std::size_t>(units)):std::wstring_view(L"***no_subtitle***");
        (void)g_native_wstring_assign(&out->name,L"",0);
        (void)g_native_wstring_assign(&out->caption,shown.data(),shown.size());
        out->shown=units>0?edf6ml::music::CaptionSeconds(shown):0.0f;
        out->recording=reinterpret_cast<VoiceCueSecondsFn>(g_edf_base+kVoiceCueSecondsRva)(&n->ref,id);
        if(units>0)CaptionWaits(shown,out->recording);
        const long k=++g_voice_captions_shown;if(k<=16||(k&(k-1))==0)Log("voice-caption '%s' %s, recording %.1f s",cue,units>0?"shown":"none",static_cast<double>(out->recording));
        return;
    }
}
template<std::size_t Site> static VoiceCaptionRow* __fastcall VoiceCaptionHook(void* manager,VoiceCaptionRow* out,const GameWString* key){
    std::array<char,65> cue{};bool plain=false;
    if(key&&key->size<=64){const std::wstring k(key->view());plain=edf6ml::music::CueFromWide(k.c_str(),cue);}
    auto* row=g_voice_caption_next[Site](manager,out,key);
    if(plain)BundleCaption(manager,out,cue.data());
    return row;
}
// All three or none.
static bool InstallVoiceCaptionHooks(std::uint8_t* base,edf6ml::hook::Transaction& tx){
    using edf6ml::hook::CallTarget;
    constexpr wchar_t unknown[]=L"\uff0a\uff0a\u4e0d\u660e\u306a\u518d\u751f\u30ad\u30fc\uff0a\uff0a";
    const void* const hooks[]={reinterpret_cast<const void*>(&VoiceCaptionHook<0>),reinterpret_cast<const void*>(&VoiceCaptionHook<1>),reinterpret_cast<const void*>(&VoiceCaptionHook<2>)};
    static_assert(std::size(hooks)==std::size(kVoiceCaptionSites));
    bool sites=std::memcmp(base+kUnknownCaptionRva,unknown,sizeof unknown)==0;
    for(auto s:kVoiceCaptionSites)sites=sites&&CallTarget(base+s);
    if(!sites){Log("voice-captions SKIP: the game's caption lookup is not where this build has it");return true;}
    for(std::size_t i=0;i<std::size(hooks);++i){
        const auto* next=CallTarget(base+kVoiceCaptionSites[i]);
        g_voice_caption_next[i]=reinterpret_cast<VoiceCaptionFn>(reinterpret_cast<std::uintptr_t>(next));
        if(!tx.RedirectCall(base+kVoiceCaptionSites[i],next,hooks[i],g_music_thunks)){Log("voice-captions hook install FAIL");return false;}
    }
    if(CallTarget(base+kCaptionInsertSite)!=base+kCaptionInsertRva)Log("voice-captions: long ones scroll as the game has it, its message list is not where this build has it");
    else{
        g_caption_insert_next=reinterpret_cast<CaptionInsertFn>(base+kCaptionInsertRva);
        if(!tx.RedirectCall(base+kCaptionInsertSite,base+kCaptionInsertRva,reinterpret_cast<const void*>(&CaptionInsertHook),g_music_thunks)){Log("voice-captions hook install FAIL");return false;}
    }
    Log("voice-captions hooks PASS lines=%llu",static_cast<unsigned long long>(g_voice_captions.size()));
    return true;
}
// On top of whatever a plugin put at these sites, so a plugin's own voice banks and a Bundle's work together.
static bool InstallVoiceBankHooks(std::uint8_t* base,edf6ml::hook::Transaction& tx){
    if(g_voice_rows.empty())return true;
    using edf6ml::hook::CallTarget;
    const auto* load=CallTarget(base+kVoiceLastLoadSite);
    if(!load){Log("voice-banks SKIP: the voice load is no longer a call; Bundle voices off");g_voice_rows.clear();return true;}
    g_voice_load_next=reinterpret_cast<VoiceBankLoadFn>(reinterpret_cast<std::uintptr_t>(load));
    if(!tx.RedirectCall(base+kVoiceLastLoadSite,load,reinterpret_cast<const void*>(&VoiceLastLoadHook),g_music_thunks)){Log("voice-banks hook install FAIL");return false;}
    const void* const hooks[]={reinterpret_cast<const void*>(&VoiceCueIdHook<0>),reinterpret_cast<const void*>(&VoiceCueIdHook<1>)};
    static_assert(std::size(hooks)==std::size(kVoiceCueIdSites));
    int listened=0;
    for(std::size_t i=0;i<std::size(hooks);++i)if(const auto* next=CallTarget(base+kVoiceCueIdSites[i])){
        g_voice_cue_next[i]=reinterpret_cast<MusicCueIdFn>(reinterpret_cast<std::uintptr_t>(next));
        if(!tx.RedirectCall(base+kVoiceCueIdSites[i],next,hooks[i],g_music_thunks)){Log("voice-banks hook install FAIL");return false;}
        ++listened;
    }
    Log("voice-banks hooks PASS banks=%llu logged walks=%d after %s",static_cast<unsigned long long>(g_voice_rows.size()),listened,load==base+kVoiceBankLoadRva?"the game's load":"a plugin's hook");
    return InstallVoiceCaptionHooks(base,tx);
}
// All sites or none: a site another mod already changed leaves the game's music as it is.
static bool InstallMusicBankHooks(std::uint8_t* base,edf6ml::hook::Transaction& tx){
    if(g_music_rows.empty())return true;
    using edf6ml::hook::CallTargets;
    bool sites=CallTargets(base+kMusicLoadSite,base+kMusicBankLoadRva)&&CallTargets(base+kMusicReleaseSite,base+kMusicBankReleaseRva)&&CallTargets(base+kMusicNowSite,base+kMusicNowIdRva);
    for(auto s:kMusicCueIdSites)sites=sites&&CallTargets(base+s,base+kMusicCueIdRva);
    for(auto s:kMusicPlayNameSites)sites=sites&&CallTargets(base+s,base+kMusicPlayNameRva);
    for(auto s:kMusicPlayIdSites)sites=sites&&CallTargets(base+s,base+kMusicPlayIdRva);
    for(auto s:kPresetSites)sites=sites&&CallTargets(base+s,base+kPresetByNameRva);
    if(!sites){Log("music-banks SKIP: a sound call site is already changed by another mod; Bundle music off");g_music_rows.clear();return true;}
    auto at=[&](std::uintptr_t site,std::uintptr_t target,const void* hook){return tx.RedirectCall(base+site,base+target,hook,g_music_thunks);};
    bool ok=at(kMusicLoadSite,kMusicBankLoadRva,reinterpret_cast<const void*>(&MusicLoadHook))&&
            at(kMusicReleaseSite,kMusicBankReleaseRva,reinterpret_cast<const void*>(&MusicReleaseHook))&&
            at(kMusicNowSite,kMusicNowIdRva,reinterpret_cast<const void*>(&MusicNowIdHook));
    for(auto s:kMusicCueIdSites)ok=ok&&at(s,kMusicCueIdRva,reinterpret_cast<const void*>(&MusicCueIdHook));
    for(auto s:kMusicPlayNameSites)ok=ok&&at(s,kMusicPlayNameRva,reinterpret_cast<const void*>(&MusicPlayNameHook));
    for(auto s:kMusicPlayIdSites)ok=ok&&at(s,kMusicPlayIdRva,reinterpret_cast<const void*>(&MusicPlayIdHook));
    for(auto s:kPresetSites)ok=ok&&at(s,kPresetByNameRva,reinterpret_cast<const void*>(&PresetByNameHook));
    if(!ok){Log("music-banks hook install FAIL");return false;}
    Log("music-banks hooks PASS sites=12 banks=%llu",static_cast<unsigned long long>(g_music_rows.size()));
    return true;
}

static bool RunNativeCorePreparation() noexcept {
    if(g_core_module){
        Log("native-core already loaded");
    }else{
        std::array<wchar_t,kWinPathCap> core{};
        if(!GamePath(L"Mods\\.edf6ml\\EDF6MLCore.dll",core)){
            Log("native-core path FAIL");return false;
        }
        const DWORD a=GetFileAttributesW(core.data());
        if(a==INVALID_FILE_ATTRIBUTES || (a&FILE_ATTRIBUTE_DIRECTORY)){
            Log("native-core MISSING path=%ls",core.data());return false;
        }
        g_core_module=LoadLibraryW(core.data());
        if(!g_core_module){Log("native-core LoadLibrary FAIL error=%lu",static_cast<unsigned long>(GetLastError()));return false;}
    }
    const auto prepare=GetProcTyped<edf6ml::coreapi::PrepareFn>(g_core_module,"EDF6MLCore_PrepareW");
    const auto getProgress=GetProcTyped<edf6ml::coreapi::GetProgressFn>(g_core_module,"EDF6MLCore_GetProgress");
    const auto getExecScopeCell=GetProcTyped<edf6ml::coreapi::GetExecScopeCellFn>(g_core_module,"EDF6MLCore_GetExecScopeCell");
    if(!prepare||!getProgress||!getExecScopeCell){Log("native-core required ABI export missing");return false;}
    g_exec_scope_cell=getExecScopeCell();
    if(!g_exec_scope_cell){Log("native-core exec-scope cell missing");return false;}
    g_edf6ml_exec_scope_cell_addr=reinterpret_cast<std::uintptr_t>(g_exec_scope_cell);
    ObserveCommittedMissionSlot(-1);
    edf6ml::coreapi::Progress abiProbe{};abiProbe.abi=edf6ml::coreapi::kAbi;abiProbe.size=sizeof(abiProbe);
    const auto abiRc=getProgress(&abiProbe);
    if(abiRc!=edf6ml::coreapi::Ok||abiProbe.abi!=edf6ml::coreapi::kAbi||abiProbe.size!=sizeof(abiProbe)){Log("native-core ABI mismatch rc=%lu abi=0x%08lx size=%lu expected_abi=0x%08lx expected_size=%llu",static_cast<unsigned long>(abiRc),static_cast<unsigned long>(abiProbe.abi),static_cast<unsigned long>(abiProbe.size),static_cast<unsigned long>(edf6ml::coreapi::kAbi),static_cast<unsigned long long>(sizeof(abiProbe)));return false;}
    Log("native-core ABI PASS abi=0x%08lx size=%lu",static_cast<unsigned long>(abiProbe.abi),static_cast<unsigned long>(abiProbe.size));
    abiProbe.message[std::size(abiProbe.message)-1]=0;
    Log("native-core version %ls",abiProbe.message[0]?abiProbe.message:L"<older core without version>");
    if(std::wstring_view(abiProbe.message)!=L"EDF6MLCore " EDF6ML_BUILD_ID)Log("native-core version WARNING: winmm.dll and EDF6MLCore.dll come from different builds");
    Log("native-core prepare START");
    const ULONGLONG prepareStart=GetTickCount64();
    const std::uint32_t rc=prepare(g_game_root.data(),edf6ml::coreapi::InteractiveConflicts|edf6ml::coreapi::AllowProgressUi);
    const ULONGLONG prepareElapsed=GetTickCount64()-prepareStart;
    if(rc==edf6ml::coreapi::Ok){Log("native-core prepare PASS elapsed_ms=%llu",static_cast<unsigned long long>(prepareElapsed));return true;}
    if(rc==edf6ml::coreapi::Cancelled)Log("native-core USER_CANCELLED -> abort launch");
    else if(rc==edf6ml::coreapi::ConflictUnresolved)Log("native-core CONFLICT_UNRESOLVED -> abort launch");
    else if(rc==edf6ml::coreapi::Busy)Log("native-core BUSY -> abort launch");
    else Log("native-core FAIL rc=%lu -> abort launch",static_cast<unsigned long>(rc));
    std::fflush(g_log);ExitProcess(rc?rc:edf6ml::coreapi::Failed);return false;
}

static void LogMissionThumbnails(){
    std::string text;if(!ReadGameFile(L"Mods\\.edf6ml\\shadow\\MISSION_THUMBNAILS_V1.tsv",text)){Log("mission-thumbnails none");return;}
    std::size_t rows=0,pos=0;while(pos<text.size()){const auto nl=text.find('\n',pos);const auto end=nl==std::string::npos?text.size():nl;if(text.find('\t',pos)<end&&text[pos]!='#')++rows;pos=end+1;}
    Log("mission-thumbnails entries=%llu",static_cast<unsigned long long>(rows));
}

static bool LoadMissionFileRoutes(){
    std::string text;
    std::vector<edf6ml::mission::FileRoute> routes;
    std::string err;
    if(!ReadGameFile(L"Mods\\.edf6ml\\shadow\\MISSION_FILE_ROUTE_V1.tsv",text)){
        const bool ok=g_mission_file_routes.Assign({},&err);
        Log("mission-file-routes absent -> empty: %s%s%s",ok?"OK":"FAIL",err.empty()?"":" error=",err.empty()?"":err.c_str());
        return ok;
    }
    constexpr std::string_view header="EDF6ML_MISSION_FILE_ROUTE_V1";
    bool saw=false,eof=false;std::size_t pos=0;
    while(pos<=text.size()){
        const auto nl=text.find('\n',pos);const auto end=nl==std::string::npos?text.size():nl;std::string_view line(text.data()+pos,end-pos);
        if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
        if(!line.empty()){
            if(eof){Log("mission-file-routes trailing data after EOF");return false;}
            if(!saw){
                if(line.size()>=3&&static_cast<unsigned char>(line[0])==0xef&&static_cast<unsigned char>(line[1])==0xbb&&static_cast<unsigned char>(line[2])==0xbf)line.remove_prefix(3);
                if(line!=header){Log("mission-file-routes bad header");return false;}saw=true;
            }else if(line=="EOF")eof=true;
            else if(line.front()!='#'){
                std::array<std::string_view,4> f{};std::size_t at=0;
                for(std::size_t i=0;i<3;++i){const auto tab=line.find('\t',at);if(tab==std::string_view::npos){Log("mission-file-routes malformed row");return false;}f[i]=line.substr(at,tab-at);at=tab+1;}
                if(line.find('\t',at)!=std::string_view::npos){Log("mission-file-routes malformed row fields");return false;}f[3]=line.substr(at);
                if(f[0].size()!=2||f[0][0]<'0'||f[0][0]>'9'||f[0][1]<'0'||f[0][1]>'9'||f[1].size()!=1){Log("mission-file-routes bad slot/scope");return false;}
                const int slot=(f[0][0]-'0')*10+(f[0][1]-'0');
                const auto scope=f[1][0]=='P'?edf6ml::mission::Scope::Pack:(f[1][0]=='B'?edf6ml::mission::Scope::Bundle:edf6ml::mission::Scope::None);
                std::wstring tail,target;
                if(!edf6ml::mission::ValidSlot(slot)||scope==edf6ml::mission::Scope::None||!DecodeHexUtf8ToWide(f[2],tail)||!DecodeHexUtf8ToWide(f[3],target)||tail.empty()||target.empty()){
                    Log("mission-file-routes unsafe/undecodable row");return false;
                }
                routes.push_back({slot,scope,std::move(tail),std::move(target)});
            }
        }
        if(nl==std::string::npos) break;
        pos=nl+1;
    }
    if(!saw||!eof){Log("mission-file-routes missing header/EOF");return false;}
    const bool ok=g_mission_file_routes.Assign(routes,&err);
    Log("mission-file-routes %s entries=%llu%s%s",ok?"OK":"FAIL",static_cast<unsigned long long>(g_mission_file_routes.Size()),err.empty()?"":" error=",err.empty()?"":err.c_str());
    return ok;
}

static void ClearBaseOwnedEntitlementSlots() noexcept {for(auto&v:g_base_owned_entitlement_slots)v.store(false,std::memory_order_release);}
static bool LoadMissionScopeFile(){
    g_mission_runtime_present=false;g_mission_provider_roots.fill({});ClearBaseOwnedEntitlementSlots();
    std::array<bool,100> slots{};std::array<edf6ml::mission::ProviderRootsUtf8,100> providers{};std::string text,providerText;
    if(!ReadGameFile(L"Mods\\.edf6ml\\shadow\\MISSION_ACTIVE_SLOT_MAP.tsv",text)){
        g_mission.AssignManaged(slots);g_mission.SetConfigless(false,false);
        if(!LoadMissionFileRoutes())return false;
        Log("mission-scope absent -> generic loader only");return true;
    }
    if(!ReadGameFile(L"Mods\\.edf6ml\\shadow\\MISSION_PROVIDER_MAP_V1.tsv",providerText)||
       !edf6ml::mission::ParseManagedSlotMapText(text,slots)||
       !edf6ml::mission::ParseProviderRootsText(providerText,providers)){
        g_mission.AssignManaged({});g_mission.SetConfigless(false,false);Log("mission-scope malformed/provider-map-missing -> disabled");return false;
    }
    std::string entitlementText;std::array<bool,100> baseOwned{};
    if(ReadGameFile(L"Mods\\.edf6ml\\shadow\\MISSION_ENTITLEMENT_POLICY_V1.tsv",entitlementText)){
        if(!edf6ml::mission::ParseEntitlementPolicyText(entitlementText,slots,baseOwned)){
            g_mission.AssignManaged({});g_mission.SetConfigless(false,false);Log("mission entitlement policy malformed/mismatched -> disabled");return false;
        }
    }else{
        // Backward-compatible fail-safe for an old prepared generation: no slot
        // receives the base-owned bypass, so historical MPPP parity remains.
        Log("mission entitlement policy absent -> LEGACY_PARITY fallback");
    }
    for(std::size_t i=0;i<baseOwned.size();++i)g_base_owned_entitlement_slots[i].store(baseOwned[i],std::memory_order_release);
    for(std::size_t i=0;i<slots.size();++i)if(slots[i]!=providers[i].valid){
        g_mission.AssignManaged({});g_mission.SetConfigless(false,false);Log("mission-scope provider map mismatch -> disabled");return false;
    }
    LogMissionThumbnails();
    if(!LoadMissionFileRoutes()){
        g_mission.AssignManaged({});g_mission.SetConfigless(false,false);Log("mission-scope file-route map invalid -> disabled");return false;
    }
    g_mission_provider_roots=providers;g_mission.AssignManaged(slots);g_mission.SetConfigless(false,false);
    g_mission_runtime_present=g_mission.AnyManaged();
    std::size_t count=0;for(bool v:slots)if(v)++count;
    Log("mission-scope %s managed-slots=%llu providers=direct-roots file-routes=%llu",g_mission_runtime_present?"active":"empty",static_cast<unsigned long long>(count),static_cast<unsigned long long>(g_mission_file_routes.Size()));
    return true;
}
static bool HashFilePortable(const std::wstring& path,std::array<std::uint8_t,32>& out){
    std::FILE* f=_wfopen(path.c_str(),L"rb");if(!f)return false;mppp::sha256tiny::Ctx c;mppp::sha256tiny::init(c);std::array<std::uint8_t,1<<15> buf{};
    for(;;){const std::size_t n=std::fread(buf.data(),1,buf.size(),f);if(n)mppp::sha256tiny::update(c,buf.data(),n);if(n<buf.size()){if(std::ferror(f)){std::fclose(f);return false;}break;}}
    std::fclose(f);out=mppp::sha256tiny::final(c);return true;
}
// Identifies the DLLs that are really in the game folder, independent of the version text.
static void LogPlatformFiles(){
    for(const wchar_t*rel:{L"winmm.dll",L"Mods\\.edf6ml\\EDF6MLCore.dll",L"Mods\\Plugins\\Patcher.dll"}){
        std::array<wchar_t,kWinPathCap> path{};std::array<std::uint8_t,32> h{};
        if(!GamePath(rel,path)||!HashFilePortable(path.data(),h)){Log("platform-file %ls unreadable",rel);continue;}
        static constexpr char d[]="0123456789abcdef";char hex[65]{};for(std::size_t i=0;i<32;++i){hex[i*2]=d[h[i]>>4];hex[i*2+1]=d[h[i]&15];}
        Log("platform-file %ls sha256=%s",rel,hex);
    }
}
static bool AppPathToShadow(std::string_view app,std::wstring& out){
    constexpr std::string_view p="app:/";if(!app.starts_with(p)||app.size()<=p.size()||!g_game_root_ready)return false;
    out.assign(g_game_root.data(),g_game_root_len);if(out.empty()||(out.back()!=L'\\'&&out.back()!=L'/'))out.push_back(L'\\');out.append(L"Mods\\.edf6ml\\shadow\\");
    const auto rel=app.substr(p.size());
    std::size_t segStart=0;
    for(std::size_t i=0;i<=rel.size();++i){
        if(i==rel.size()||rel[i]=='/'){
            const auto seg=rel.substr(segStart,i-segStart);
            if(seg.empty()||seg=="."||seg=="..")return false;
            segStart=i+1;
        }else{
            const unsigned char u=static_cast<unsigned char>(rel[i]);if(u<0x20||u>0x7e||rel[i]=='\\'||rel[i]==':')return false;
        }
    }
    for(char c:rel)out.push_back(wchar_t(static_cast<unsigned char>(c)));
    return true;
}
static bool LoadConfiglessState(){
    g_config_prepared_count=0;g_configless_active=false;g_mode_composite_active=false;std::string modes;
    if(!ReadGameFile(L"Mods\\.edf6ml\\shadow\\MODE_CONFIG_LIST_V1.tsv",modes)){g_mission.SetConfigless(false,false);Log("configless absent");return true;}
    std::string active;if(!ReadGameFile(L"Mods\\.edf6ml\\shadow\\MISSION_ACTIVE_SLOT_MAP.tsv",active)){g_mission.SetConfigless(true,false);return false;}
    std::array<bool,100> slots{},modeRequired{};std::array<char,33> generation{};
    if(!edf6ml::configless::ParseActiveSlotMapGeneration(active,slots,modeRequired,generation)){g_mission.SetConfigless(true,false);Log("configless active-slot metadata parse FAIL");return false;}
    edf6ml::configless::ParsedModeConfigList parsed{};
    if(!edf6ml::configless::ParseModeConfigList(modes,modeRequired,std::string_view(generation.data()),parsed)){g_mission.SetConfigless(true,false);Log("configless mode-list metadata parse FAIL");return false;}
    if(parsed.count==0){g_mission.SetConfigless(true,false);Log("configless metadata present but empty/inactive");return true;}
    for(std::size_t i=0;i<parsed.count;++i){
        const auto& e=parsed.entries[i];auto& p=g_config_prepared[i];p.slot=e.slot;
        if(!edf6ml::configless::WidenAscii(e.app_path,p.app_path,p.app_len)||!edf6ml::configless::ParseSha(e.sha256,p.sha)){g_mission.SetConfigless(true,false);g_config_prepared_count=0;return false;}
        std::wstring disk;if(!AppPathToShadow(e.app_path,disk)){g_mission.SetConfigless(true,false);g_config_prepared_count=0;return false;}
        std::array<std::uint8_t,32> got{};if(!HashFilePortable(disk,got)||got!=p.sha){g_mission.SetConfigless(true,false);g_config_prepared_count=0;return false;}
        ++g_config_prepared_count;
    }
    // The Core-generated composite CONFIG is the only authoritative place for
    // MissionBundle ModeList entries. Validate its generation marker; never
    // accidentally consume the marker from another cached generation.
    std::string cm;
    if(ReadGameFile(L"Mods\\.edf6ml\\shadow\\MISSION_MODE_COMPOSITE_V1.txt",cm)){
        const std::string prefix="EDF6ML_MISSION_MODE_COMPOSITE_V1\n#generation\t"+std::string(generation.data())+"\n#rows\t";
        if(!cm.starts_with(prefix)||!cm.ends_with("\nEOF\n")){
            Log("mode-composite metadata generation/layout mismatch");g_mission.SetConfigless(true,false);return false;
        }
        const auto n=cm.substr(prefix.size(),cm.size()-prefix.size()-5);
        int count=0;for(const auto c:n){if(c<'0'||c>'9'||count>200){g_mission.SetConfigless(true,false);return false;}count=count*10+(c-'0');}
        if(count<int(g_config_prepared_count)||count>int(g_config_prepared_count)*2){
            Log("mode-composite metadata row count mismatch");g_mission.SetConfigless(true,false);return false;
        }
        g_mode_composite_active=true;
        Log("mode-composite prepared rows=%d",count);
    }else{Log("mode-composite marker absent: legacy configless path");}
    g_configless_active=true;g_mission.SetConfigless(true,true);
    Log("configless active entries=%llu composite=%d",static_cast<unsigned long long>(g_config_prepared_count),int(g_mode_composite_active));return true;
}

static bool LoadIsolatedModules(){
    edf6ml::legacy::HostCallbacks cb{};cb.load_module=ModuleApiUtf8Cb;cb.free_module=FreeModuleCb;static edf6ml::legacy::LegacyPluginHostCore host(cb);
    for(const auto&r:g_isolated_module_plan){
        if(!ModuleFileDigestMatches(r)){
            Log("bundle-module digest mismatch at load; aborting startup: %s",r.path.c_str());
            host.UnloadAll();
            return false;
        }
        const bool ok=host.LoadOne(r.path,r.asi);
        Log("isolated-module %s %s",ok?"retained":"skipped",r.path.c_str());
        if(r.required&&!ok){
            Log("required MissionBundle plugin could not initialize; rolling back isolated module batch: %s",r.path.c_str());
            host.UnloadAll();
            return false;
        }
    }
    Log("isolated-module-summary retained=%llu events=%llu",static_cast<unsigned long long>(host.loaded().size()),static_cast<unsigned long long>(host.events().size()));
    return true;
}

extern "C" bool __fastcall edf6mlUseBaseOwnedMissionEntitlement(int missionPackId) noexcept {
    return missionPackId>=edf6ml::mission::kMinCustomSlot && missionPackId<=edf6ml::mission::kMaxCustomSlot &&
           g_base_owned_entitlement_slots[std::size_t(missionPackId)].load(std::memory_order_acquire);
}

extern "C" const wchar_t* __fastcall edf6mlGetMissionPackVerificationName(int missionPackId) noexcept {
    // E3F80 classifies MissionPack validation/name identity; paid-content
    // membership is the separate D92B0 seam. Keep the runtime-qualified MPPP
    // parity class for every custom MissionPack so online enumeration retains
    // the established custom-pack identity. BASE_OWNED DLC neutrality remains
    // scoped to edf6mlUseBaseOwnedMissionEntitlement() at D92B0.
    if(missionPackId==0)return L"GameMode_OnlineScenario";
    return (missionPackId&1)?L"MissionPackName1":L"MissionPackName2";
}

// The bar of every limited list; see dialog_list_mouse.hpp.
static void __fastcall DialogBarNothing(void*,int) noexcept {}
static const void* const kDialogBarVtable[2]={reinterpret_cast<const void*>(&DialogBarNothing),reinterpret_cast<const void*>(&edf6ml::dialoglist::Draw)};
static const void* const kDialogBarCtrlVtable[2]={reinterpret_cast<const void*>(&DialogBarNothing),reinterpret_cast<const void*>(&DialogBarNothing)};
static edf6ml::dialoglist::Bar g_dialog_bar{kDialogBarVtable,kDialogBarCtrlVtable};
static bool g_dialog_mouse=false;

extern "C" int __fastcall edf6mlDialogRowVisible(const void* parent,const void* row) noexcept {return edf6ml::dialoglist::RowVisible(g_dialog_bar,parent,row);}
extern "C" void __fastcall edf6mlDialogMouseFocus(void* row) noexcept {edf6ml::dialoglist::MouseFocus(g_dialog_bar,reinterpret_cast<std::uintptr_t>(g_edf_base),row);}
extern "C" void __fastcall edf6mlDialogListUpdate(void* group,void* input) noexcept {
    const auto action=edf6ml::dialoglist::Update(g_dialog_bar,reinterpret_cast<std::uintptr_t>(g_edf_base),group,input);
    static std::atomic<bool> wheel{false},drag{false};
    if(action==edf6ml::dialoglist::MouseAction::Wheel&&!wheel.exchange(true))Log("dialog-list: scrolled with the mouse wheel");
    if(action==edf6ml::dialoglist::MouseAction::Drag&&!drag.exchange(true))Log("dialog-list: scrolled with the bar");
}

extern "C" void __fastcall edf6mlLimitDialogList(void* group,const void* param,const void* frame) noexcept {
    const auto edf=reinterpret_cast<std::uintptr_t>(g_edf_base);
    if(edf6ml::dialoglist::Limit(edf,group,edf6ml::dialoglist::CallerParam(edf,param,frame))){
        if(g_dialog_mouse)edf6ml::dialoglist::Attach(g_dialog_bar,edf,group);
        static std::atomic<bool> logged{false};
        if(!logged.exchange(true))Log("dialog-list: list is taller than the screen, scrolling enabled");
    }
}

static bool InstallRuntimeHooks(HMODULE edf){
    if(!ProfileHasVfs()){Log("hook-install SKIP profile=bootstrap");return true;}
    // From this point the process already carries the early OnBoot detour and
    // may receive additional writes/plugins. Any failure must terminate the
    // launch rather than pretend a partial install is a safe vanilla fallback.
    g_runtime_install_requires_abort=true;
    if(!ValidatePeIdentity(edf)){Log("hook-install EDF identity FAIL");return false;}
    auto* base=reinterpret_cast<std::uint8_t*>(edf);
    // Generic CRI/VFS ownership is always installed. Mission-specific hooks
    // are published only when a valid ACTIVE_SLOT_MAP contains at least one
    // managed custom slot. This keeps the no-mission path as close to vanilla
    // as possible while preserving loose Mods/plugin compatibility.
    const bool missionHooks=ProfileHasMission() && g_mission_runtime_present;
    // Generic VFS shadow routing and MissionPack direct providers both need EDF's
    // native wstring assign because their final paths are longer than /cri_bind/.
    if(!mppp::nativeui::ValidateWStringAssign(base)){Log("hook-install native-string assign validation FAIL");return false;}
    if(missionHooks && !mppp::lobby::runtime::ValidateSites(base)){Log("hook-install lobby/native-string site validation FAIL");return false;}
    g_native_wstring_assign=reinterpret_cast<NativeWStringAssignFn>(base+mppp::nativeui::kNativeWStringAssignRva);
    edf6ml::hook::Transaction tx;
    g_edf6ml_cri_return=reinterpret_cast<std::uintptr_t>(base+kCriOpenRva+kCriPrologue.size());
    if(!tx.AbsoluteJump(base+kCriOpenRva,reinterpret_cast<const void*>(&ASMedf6mlCriEntry),kCriPrologue))return false;
    // Long lists of game modes scroll instead of sliding under the title band.
    // Only a display aid: another plugin already at this site is not an error.
    if(!missionHooks)Log("dialog-list: SKIP no active managed missions");
    else if(std::memcmp(base+edf6ml::dialoglist::kHookRva,kDialogListPrologue.data(),kDialogListPrologue.size())!=0)Log("dialog-list: site already changed, long lists keep the native layout");
    else{
        g_edf6ml_dialog_list_no_buttons=reinterpret_cast<std::uintptr_t>(base+edf6ml::dialoglist::kNoButtonsRva);
        g_edf6ml_dialog_list_has_buttons=reinterpret_cast<std::uintptr_t>(base+edf6ml::dialoglist::kHasButtonsRva);
        if(!tx.AbsoluteJump(base+edf6ml::dialoglist::kHookRva,reinterpret_cast<const void*>(&ASMedf6mlDialogListLimit),kDialogListPrologue))return false;
        namespace dl=edf6ml::dialoglist;
        if(!dl::MouseSitesNative(base))Log("dialog-list: mouse sites already changed, long lists scroll with the keys only");
        else{
            const auto at=[&](std::uintptr_t rva){return reinterpret_cast<std::uintptr_t>(base+rva);};
            g_edf6ml_dialog_row_native=at(dl::kRowNativeRva);g_edf6ml_dialog_row_noscroll=at(dl::kRowNoScrollRva);
            g_edf6ml_dialog_row_visible=at(dl::kRowVisibleRva);g_edf6ml_dialog_row_hidden=at(dl::kRowHiddenRva);
            g_edf6ml_dialog_focus_a_return=at(dl::kFocusReturnARva);g_edf6ml_dialog_focus_b_return=at(dl::kFocusReturnBRva);
            g_edf6ml_dialog_update_return=at(dl::kUpdateReturnRva);
            if(!tx.AbsoluteJump(base+dl::kRowHookRva,reinterpret_cast<const void*>(&ASMedf6mlDialogRowVisible),dl::kRowPrologue)||
               !tx.AbsoluteJump(base+dl::kFocusHookARva,reinterpret_cast<const void*>(&ASMedf6mlDialogMouseFocusA),dl::kFocusAPrologue)||
               !tx.AbsoluteJump(base+dl::kFocusHookBRva,reinterpret_cast<const void*>(&ASMedf6mlDialogMouseFocusB),dl::kFocusBPrologue)||
               !tx.AbsoluteJump(base+dl::kUpdateHookRva,reinterpret_cast<const void*>(&ASMedf6mlDialogListUpdate),dl::kUpdatePrologue))return false;
            g_dialog_mouse=true;
        }
    }
    if(missionHooks){
        // MissionPack compatibility: only policy-marked authored slots use base-owned entitlement; official and legacy/import slots retain MPPP parity.
        if(!tx.Mppp15PlusNop3(base+kMissionPackVerifyRva,reinterpret_cast<const void*>(&ASMedf6mlCheckMissionPackVerification),kMissionPackVerifyPrologue))return false;
        if(!tx.Mppp15PlusNop3(base+kMissionPackNameRva,reinterpret_cast<const void*>(&edf6mlGetMissionPackVerificationName),kMissionPackNamePrologue))return false;
        if(g_configless_active){
            g_edf6ml_config_loadconfig=reinterpret_cast<std::uintptr_t>(base+kLoadConfigRva);
            g_edf6ml_config_init_return=reinterpret_cast<std::uintptr_t>(base+kConfigInitHookRva+kConfigInitPrologue.size());
            g_edf6ml_config_reload_return=reinterpret_cast<std::uintptr_t>(base+kConfigReloadHookRva+kConfigReloadPrologue.size());
            if(!tx.AbsoluteJump(base+kConfigInitHookRva,reinterpret_cast<const void*>(&ASMedf6mlConfiglessInitLoad),kConfigInitPrologue))return false;
            if(!tx.AbsoluteJump(base+kConfigReloadHookRva,reinterpret_cast<const void*>(&ASMedf6mlConfiglessReloadLoad),kConfigReloadPrologue))return false;
        }
        g_edf6ml_session_missionmgr_global_addr=reinterpret_cast<std::uintptr_t>(base+kMissionMgrGlobalRva);
        g_edf6ml_exec_scope_commit708a_return=reinterpret_cast<std::uintptr_t>(base+kExecScopeCommit708ARva+kExecScopeCommit708APrologue.size());
        g_edf6ml_exec_scope_commit70c3_return=reinterpret_cast<std::uintptr_t>(base+kExecScopeCommit70C3Rva+kExecScopeCommit70C3Prologue.size());
        if(!tx.AbsoluteJump(base+kExecScopeCommit708ARva,reinterpret_cast<const void*>(&ASMedf6mlExecScopeCommit708A),kExecScopeCommit708APrologue))return false;
        if(!tx.AbsoluteJump(base+kExecScopeCommit70C3Rva,reinterpret_cast<const void*>(&ASMedf6mlExecScopeCommit70C3),kExecScopeCommit70C3Prologue))return false;
        if(!mppp::lobby::runtime::InstallIntoTransaction(base,tx))return false;
        g_session_puid_to_string=*reinterpret_cast<SessionPuidToStringFn*>(base+kSessionPuidToStringIatRva);
        g_session_eos_send=*reinterpret_cast<SessionEosSendFn*>(base+kSessionEosSendIatRva);
        g_session_eos_accept=*reinterpret_cast<SessionEosAcceptFn*>(base+kSessionEosAcceptIatRva);
        if(!g_session_puid_to_string||!g_session_eos_send||!g_session_eos_accept){Log("hook-install session native transport helpers missing");return false;}
        if(g_session_v3_experimental){
            g_session_v3_eos.copy=*reinterpret_cast<edf6ml::sessionv3::eosabi::CopyLobbyDetailsFn*>(base+kSessionLobbyCopyIatRva);
            g_session_v3_eos.count=*reinterpret_cast<edf6ml::sessionv3::eosabi::GetMemberCountFn*>(base+kSessionLobbyCountIatRva);
            g_session_v3_eos.member=*reinterpret_cast<edf6ml::sessionv3::eosabi::GetMemberByIndexFn*>(base+kSessionLobbyMemberIatRva);
            g_session_v3_eos.owner=*reinterpret_cast<edf6ml::sessionv3::eosabi::GetLobbyOwnerFn*>(base+kSessionLobbyOwnerIatRva);
            g_session_v3_eos.release=*reinterpret_cast<edf6ml::sessionv3::eosabi::ReleaseLobbyDetailsFn*>(base+kSessionLobbyReleaseIatRva);
            g_session_v3_eos.from_string=*reinterpret_cast<edf6ml::sessionv3::eosabi::ProductUserIdFromStringFn*>(base+kSessionPuidFromStringIatRva);
            g_session_v3_eos.is_valid=*reinterpret_cast<edf6ml::sessionv3::eosabi::ProductUserIdIsValidFn*>(base+kSessionPuidIsValidIatRva);
            g_session_v3_eos.to_string=*reinterpret_cast<edf6ml::sessionv3::eosabi::ProductUserIdToStringFn*>(base+kSessionPuidToStringIatRva);
            g_session_v3_eos.send=*reinterpret_cast<edf6ml::sessionv3::eosabi::P2pSendFn*>(base+kSessionEosSendIatRva);
            g_session_v3_eos.accept=*reinterpret_cast<edf6ml::sessionv3::eosabi::P2pAcceptFn*>(base+kSessionEosAcceptIatRva);
            if(!g_session_v3_eos.copy||!g_session_v3_eos.count||!g_session_v3_eos.member||!g_session_v3_eos.owner||!g_session_v3_eos.release||!g_session_v3_eos.from_string||!g_session_v3_eos.is_valid||!g_session_v3_eos.to_string||!g_session_v3_eos.send||!g_session_v3_eos.accept){Log("hook-install session-v3 EOS ABI missing");return false;}
        }
        g_edf6ml_session_owner_helper=reinterpret_cast<std::uintptr_t>(base+kSessionOwnerHelperRva);
        g_edf6ml_session_owner_return=reinterpret_cast<std::uintptr_t>(base+kSessionOwnerObserveRva+kSessionOwnerObservePrologue.size());
        g_edf6ml_session_usersync_return=reinterpret_cast<std::uintptr_t>(base+kSessionUserSyncRva+kSessionUserSyncPrologue.size());
        g_edf6ml_session_missionstart_return=reinterpret_cast<std::uintptr_t>(base+kSessionMissionStartRva+kSessionMissionStartPrologue.size());
        g_edf6ml_session_readywait_return=reinterpret_cast<std::uintptr_t>(base+kSessionReadyWaitRva+kSessionReadyWaitPrologue.size());
        SessionClearTranslation();
        const void* ownerHook=g_session_v3_experimental?reinterpret_cast<const void*>(&ASMedf6mlSessionOwnerRoomObserveV3):reinterpret_cast<const void*>(&ASMedf6mlSessionOwnerObserve);
        if(!tx.AbsoluteJump(base+kSessionOwnerObserveRva,ownerHook,kSessionOwnerObservePrologue))return false;
        if(!tx.AbsoluteJump(base+kSessionUserSyncRva,reinterpret_cast<const void*>(&ASMedf6mlSessionUserSyncCommit),kSessionUserSyncPrologue))return false;
        if(!tx.AbsoluteJump(base+kSessionMissionStartRva,reinterpret_cast<const void*>(&ASMedf6mlSessionMissionStartGate),kSessionMissionStartPrologue))return false;
        if(g_session_v3_experimental&&!tx.AbsoluteJump(base+kSessionReadyWaitRva,reinterpret_cast<const void*>(&ASMedf6mlSessionReadyWaitGateCandidate),kSessionReadyWaitPrologue))return false;
        if(!InstallSessionReceiveIat(base,tx))return false;
    }
    // Preserve the historical BlueAmulet order (global Mods/Plugins first,
    // bundle-owned DLLs second), but do not commit EDF6ML detours until every
    // required bundle DLL has passed EML6_Load. Transaction destruction rolls
    // the staged detours back on any bundle-plugin failure.
    if(ProfileHasLegacy()&&!LoadLegacyModules()){g_runtime_install_requires_abort=true;return false;}
    if((ProfileHasLegacy()||ProfileHasMission())&&!LoadIsolatedModules()){g_runtime_install_requires_abort=true;return false;}
    // Sound sites after the plugins: a plugin that wants one checks that it still calls the game's function, and a required
    // plugin that finds ours there instead would end the start of the game.
    if(!InstallMusicBankHooks(base,tx)||!InstallVoiceBankHooks(base,tx)){g_runtime_install_requires_abort=true;return false;}
    tx.Commit();
    if(missionHooks){mppp::lobby::runtime::SetResetObserver(&SessionResetLobbyState);mppp::lobby::runtime::SetHostObserver(&SessionObserveHostOwnership);mppp::lobby::runtime::SetPackTranslator(&SessionTranslateLocalPublishedPack);mppp::lobby::runtime::SetPackCommitObserver(&ObserveCommittedMissionSlot);}
    g_runtime_install_requires_abort=false;
    Log("hook-install PASS mission=%u configless=%u session=%u session-v3=%u",missionHooks?1u:0u,(missionHooks&&g_configless_active)?1u:0u,missionHooks?1u:0u,(missionHooks&&g_session_v3_experimental)?1u:0u);return true;
}

extern "C" unsigned char __fastcall edf6mlConfiglessAfterBaseConfig(void* missionMgr,unsigned int baseOk) noexcept {
    if(!baseOk||!g_configless_active||!missionMgr)return baseOk?1:0;
    for(int slot=0;slot<100;++slot)g_mission.SetLoaded(slot,false);
    if(g_mode_composite_active){
        // The original LoadConfig has consumed the patched, single CONFIG.
        // Its native mode lookup uses MissionMgr+0x20/0x30; merely receiving
        // a LoadConfig PASS for per-bundle files is not sufficient.
        unsigned present=0;
        for(std::size_t j=0;j<g_config_prepared_count;++j){
            const int slot=g_config_prepared[j].slot;
            bool found=false;
            if(baseOk){
                const auto* mgr=static_cast<std::uint8_t*>(missionMgr);
                const auto count=*reinterpret_cast<const std::uint64_t*>(mgr+0x30);
                if(count<=256){
                    for(std::uint64_t i=0;i<count;++i){
                        const auto row=mppp::lobby::runtime::ModeIdentityForOuterIndex(missionMgr,int(i));
                        if(row.valid&&row.pack==slot){found=true;break;}
                    }
                }
            }
            g_mission.SetLoaded(slot,found);
            if(found)++present;
            Log("mode-composite-visible slot=%d %s",slot,found?"PASS":"MISSING");
        }
        Log("mode-composite native-rows %u/%llu",present,static_cast<unsigned long long>(g_config_prepared_count));
        return present==g_config_prepared_count?1:0;
    }
    using Fn=bool(__fastcall*)(void*,EdfWString*);const auto fn=reinterpret_cast<Fn>(g_edf6ml_config_loadconfig);
    bool allOk=fn!=nullptr;
    for(std::size_t i=0;i<g_config_prepared_count;++i){auto& p=g_config_prepared[i];EdfWString s{};s.pText=p.app_path.data();s.size=p.app_len;s.capacity=p.app_len;const bool ok=fn&&fn(missionMgr,&s);g_mission.SetLoaded(p.slot,ok);if(!ok)allOk=false;Log("configless-load slot=%d %s",p.slot,ok?"PASS":"FAIL");}
    if(!allOk)Log("configless-load aggregate FAIL -> fail-closed");
    return allOk?1:0;
}

extern "C" void __fastcall edf6mlOnBootPrepare() noexcept {
    bool expected=false;if(!g_runtime_init.compare_exchange_strong(expected,true,std::memory_order_acq_rel))return;
    OpenLog();Log("onboot-enter");
    Log("mod-platform version " EDF6ML_BUILD_ID);
    LogPlatformFiles();
    if(!g_game_root_ready){Log("runtime-root FAIL module-root-unavailable");g_boot.Fail();return;}
    std::array<wchar_t,kWinPathCap> observedCwd{};const bool rootOk=CurrentDirectoryMatchesGameRoot(&observedCwd);
    Log("runtime-root %s module=%ls cwd=%ls",rootOk?"PASS":"FAIL",g_game_root.data(),observedCwd[0]?observedCwd.data():L"<unavailable>");
    g_smoke_profile=ReadSmokeProfile();
    g_session_v3_experimental=ReadSessionV3Experimental();
    Log("smoke-profile %s",SmokeProfileName(g_smoke_profile));
    Log("session-v3 experimental=%u (default OFF)",g_session_v3_experimental?1u:0u);
    Log("runtime-marker EDF6ML_RUNTIME_HF539_SESSION_V3_EOS_PRIMING_V1");
    Log("runtime-marker EDF6ML_RUNTIME_HF543_CONSOLIDATED_BETA_V1");
    Log("runtime-marker EDF6ML_RUNTIME_HF544_WEAPONTEXT_LOCALE_FALLBACK_V1");
    Log("runtime-marker EDF6ML_RUNTIME_HF545_SCOPE_SAFE_LOCALE_FALLBACK_V1");
    Log("runtime-marker EDF6ML_RUNTIME_HF546_CASEFOLD_BASELINE_SNAPSHOT_V1");
    Log("runtime-marker EDF6ML_RUNTIME_HF547_ADVERSARIAL_INTEGRITY_V1");
    Log("runtime-marker EDF6ML_RUNTIME_HF548_MML_SNAPSHOT_INTEGRITY_V1");
    Log("runtime-marker EDF6ML_RUNTIME_HF549_BOP1_R3_STARTUP_AUDIT_V1");
    if(ProfileHasVfs()&&!rootOk){Log("runtime-root mismatch -> VFS/legacy/mission disabled fail-closed");g_boot.Fail();return;}
    if(!g_boot.BeginInstall()){Log("bootstrap BeginInstall FAIL");g_boot.Fail();return;}
    HMODULE edf=GetModuleHandleW(L"EDF.dll");
    if(!edf||!ValidatePeIdentity(edf)){Log("EDF PE identity FAIL");g_boot.Fail();return;}
    Log("EDF PE identity PASS base=%p timestamp=%08x sizeofimage=%08x",edf,kEdfTimestamp,kEdfSizeOfImage);
    if(ProfileHasVfs()&&!RunNativeCorePreparation()){
        Log("native-core preparation failed -> fail-closed");g_boot.Fail();return;
    }
    g_edf_base=reinterpret_cast<std::uint8_t*>(edf);
    bool indexOk=true;
    bool missionOk=true;
    bool configOk=true;
    bool sessionOk=true;
    bool managedPlansOk=true;
    if(ProfileHasVfs())indexOk=LoadResourceRouting();
    if(ProfileHasMission()){
        missionOk=LoadMissionScopeFile();
        configOk=LoadConfiglessState();
        if(missionOk&&g_mission_runtime_present)sessionOk=LoadSessionCatalog();
        else {g_session_catalog.clear();SessionResetLobbyState();}
    }else{
        g_mission_runtime_present=false;
        g_configless_active=false;
        ClearBaseOwnedEntitlementSlots();
        g_mission_provider_roots.fill({});
        g_native_wstring_assign=nullptr;
        g_mission.AssignManaged({});
        g_mission.SetConfigless(false,false);
    }
    if(ProfileHasLegacy()||ProfileHasMission())managedPlansOk=LoadManagedPlanMetadata(ProfileHasLegacy(),ProfileHasMission());
    else g_isolated_module_plan.clear();
    if(ProfileHasMission())LoadMusicBankPlan();else g_music_rows.clear();
    Log("prehook-state index=%s mission-meta=%s configless-meta=%s session-meta=%s managed-plans=%s",indexOk?"OK":"FAIL",missionOk?"OK":"FAIL",configOk?"OK":"FAIL",sessionOk?"OK":"FAIL",managedPlansOk?"OK":"FAIL");
    if(!indexOk||!missionOk||!configOk||!sessionOk||!managedPlansOk){Log("published metadata validation FAIL -> fail-closed");g_boot.Fail();return;}
    if(!InstallRuntimeHooks(edf)){
        Log("hook/plugin-install FAIL");g_boot.Fail();
        if(g_runtime_install_requires_abort){Log("runtime mutation/plugin initialization incomplete -> terminating fail-closed");if(g_log)std::fflush(g_log);ExitProcess(ERROR_DLL_INIT_FAILED);}
        return;
    }
    if(!ProfileHasLegacy())Log("legacy-runtime SKIP profile=%s",SmokeProfileName(g_smoke_profile));
    g_boot.Ready();Log("bootstrap READY profile=%s",SmokeProfileName(g_smoke_profile));
}

static bool TryInstallOnBootHook(HMODULE edf) noexcept {
    if(g_onboot_hook.load(std::memory_order_acquire))return true;
    if(!ValidatePeIdentity(edf))return false;
    auto* base=reinterpret_cast<std::uint8_t*>(edf);
    if(std::memcmp(base+kOnBootRva,kOnBootPrologue.data(),kOnBootPrologue.size())!=0)return false;
    // Publish relocated operands before exposing the detour.  The canonical
    // prologue contains a RIP-relative load whose native target is EDF+0x20B3708.
    g_edf6ml_onboot_native_slot=reinterpret_cast<std::uintptr_t>(base+kOnBootNativeSlotRva);
    g_edf6ml_onboot_return=reinterpret_cast<std::uintptr_t>(base+kOnBootRva+kOnBootPrologue.size());
    if(!WriteAbsoluteJump(base+kOnBootRva,reinterpret_cast<const void*>(&ASMedf6mlOnBootEntry),kOnBootPrologue))return false;
    g_onboot_hook.store(true,std::memory_order_release);return true;
}

static DWORD WINAPI BootstrapThread(void*){
    if(g_boot.state()==BootstrapState::NotStarted)g_boot.BeginWaiting();
    while(!g_stop.load(std::memory_order_acquire)){
        HMODULE edf=GetModuleHandleW(L"EDF.dll");if(!edf){Sleep(10);continue;}
        if(!TryInstallOnBootHook(edf)){g_boot.Fail();return 1;}
        return 0;
    }
    g_boot.Stop();return 0;
}
[[gnu::noinline]] static void StartBootstrap(HMODULE self){
    if(!CaptureGameRoot(self)){g_boot.Fail();return;}
    if(g_boot.state()==BootstrapState::NotStarted)g_boot.BeginWaiting();
    // Expected EDF6 load order: EDF.dll is already mapped when the WinMM proxy
    // attaches. Install only the tiny OnBoot detour synchronously; no file I/O
    // and no third-party LoadLibrary calls occur under loader lock.
    if(HMODULE edf=GetModuleHandleW(L"EDF.dll")){if(TryInstallOnBootHook(edf))return;if(!ValidatePeIdentity(edf)){g_boot.Fail();return;}}
    DWORD tid=0;g_thread=CreateThread(nullptr,0,BootstrapThread,nullptr,0,&tid);
}
static void StopBootstrap(){
    // Never wait, perform stdio, or unload third-party modules while inside
    // DllMain/loader lock. Every Log() call flushes immediately, so process
    // teardown may safely reclaim the FILE/OS handle without an explicit
    // fclose here.
    g_stop.store(true,std::memory_order_release);
    if(g_thread){CloseHandle(g_thread);g_thread=nullptr;}
}
}

BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID){
    if(reason==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(h);if(!edf6mlWinmmProxyInit())return FALSE;edf6ml::win32::StartBootstrap(h);}
    else if(reason==DLL_PROCESS_DETACH){edf6ml::win32::StopBootstrap();}
    return TRUE;
}
