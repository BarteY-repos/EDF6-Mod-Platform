#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include "edf6ml/core_api.hpp"
#include "edf6ml/native_atomic_file.hpp"
#include "edf6ml/native_orchestrator.hpp"
#include "edf6ml/native_publish.hpp"
#include "edf6ml/native_ui_win32.hpp"
#include "edf6ml/sha256_tiny.hpp"
// BUILD.ps1 generates edf6ml_build_id.h (version, commit); other builds stay "unversioned".
#if __has_include("edf6ml_build_id.h")
#include "edf6ml_build_id.h"
#endif
#ifndef EDF6ML_BUILD_ID
#define EDF6ML_BUILD_ID "unversioned"
#endif

namespace {
using namespace edf6ml;
SRWLOCK g_progress_lock=SRWLOCK_INIT;
coreapi::Progress g_progress{};
alignas(4) volatile LONG g_exec_scope_slot=-1;

void SetProgress(coreapi::Stage stage,std::uint32_t current,std::uint32_t total,std::wstring_view message) noexcept {
    AcquireSRWLockExclusive(&g_progress_lock);
    g_progress.abi=coreapi::kAbi;g_progress.size=sizeof(g_progress);g_progress.stage=stage;g_progress.current=current;g_progress.total=total;
    const auto n=std::min<std::size_t>(message.size(),std::size(g_progress.message)-1);std::wmemcpy(g_progress.message,message.data(),n);g_progress.message[n]=0;
    ReleaseSRWLockExclusive(&g_progress_lock);
}
void ReadProgress(edf6ml::coreapi::Progress*out) noexcept {if(!out)return;AcquireSRWLockShared(&g_progress_lock);std::memcpy(out,&g_progress,sizeof(g_progress));ReleaseSRWLockShared(&g_progress_lock);}
std::wstring FullRoot(const wchar_t* root){if(!root||!*root)throw std::runtime_error("game root missing");std::array<wchar_t,32768> b{};DWORD n=GetFullPathNameW(root,DWORD(b.size()),b.data(),nullptr);if(!n||n>=b.size())throw std::runtime_error("GetFullPathNameW failed");std::wstring s(b.data(),n);while(s.size()>3&&(s.back()==L'\\'||s.back()==L'/'))s.pop_back();return s;}
std::wstring MutexName(std::wstring root){for(auto&c:root)if(c>=L'A'&&c<=L'Z')c=wchar_t(c+32);auto h=mppp::sha256tiny::bytes(root.data(),root.size()*sizeof(wchar_t));static constexpr wchar_t d[]=L"0123456789abcdef";std::wstring n=L"Local\\EDF6MLCore_";for(std::size_t i=0;i<16;++i){n.push_back(d[h[i]>>4]);n.push_back(d[h[i]&15]);}return n;}
void LastError(const std::filesystem::path&root,std::string_view text) noexcept {try{edf6ml::core::atomicfile::write(root/"Mods"/".edf6ml"/"state"/"CORE_LAST_ERROR.txt",text);}catch(...){}}
void ClearLastError(const std::filesystem::path&root) noexcept {std::error_code ec;std::filesystem::remove(root/"Mods"/".edf6ml"/"state"/"CORE_LAST_ERROR.txt",ec);}
struct Handle {HANDLE h{};Handle()=default;explicit Handle(HANDLE x):h(x){};Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;Handle(Handle&&o)noexcept:h(o.h){o.h=nullptr;}Handle& operator=(Handle&&o)noexcept{if(this!=&o){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=o.h;o.h=nullptr;}return *this;}~Handle(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);}};
struct MutexRelease {HANDLE h{};bool held{};~MutexRelease(){if(h&&held)ReleaseMutex(h);}};
struct InstallLockBusy:std::runtime_error{using std::runtime_error::runtime_error;};
Handle AcquireInstallFileLock(const std::filesystem::path&mods,DWORD timeoutMs){const auto state=mods/".edf6ml"/"state";std::filesystem::create_directories(state);const auto p=state/"CORE_PREPARE.lock";const ULONGLONG end=GetTickCount64()+timeoutMs;for(;;){const auto pw=p.wstring();HANDLE h=CreateFileW(pw.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);if(h!=INVALID_HANDLE_VALUE)return Handle{h};const DWORD e=GetLastError();if(e!=ERROR_SHARING_VIOLATION&&e!=ERROR_LOCK_VIOLATION)throw std::runtime_error("cannot acquire install preparation lock: "+std::to_string(e));if(GetTickCount64()>=end)throw InstallLockBusy("another preparation still owns the install lock");Sleep(100);}}
}

EDF6ML_CORE_EXPORT std::uint32_t EDF6MLCore_GetProgress(edf6ml::coreapi::Progress* out) noexcept {
    if(!out||out->abi!=edf6ml::coreapi::kAbi||out->size<sizeof(edf6ml::coreapi::Progress)) return edf6ml::coreapi::Failed;
    ReadProgress(out);
    return edf6ml::coreapi::Ok;
}


EDF6ML_CORE_EXPORT volatile std::int32_t* EDF6MLCore_GetExecScopeCell() noexcept {
    return reinterpret_cast<volatile std::int32_t*>(&g_exec_scope_slot);
}

EDF6ML_CORE_EXPORT std::uint32_t EDF6MLCore_PrepareW(const wchar_t* gameRoot,std::uint32_t flags) noexcept {
    SetProgress(edf6ml::coreapi::Stage::FastCheck,0,1,L"Starting native preparation");
    try{
        const auto root=FullRoot(gameRoot);const std::filesystem::path rootPath(root),mods=rootPath/"Mods";const auto mn=MutexName(root);Handle mutex{CreateMutexW(nullptr,FALSE,mn.c_str())};if(!mutex.h){SetProgress(edf6ml::coreapi::Stage::Failed,0,0,L"Cannot create preparation mutex");return edf6ml::coreapi::Failed;}
        const DWORD w=WaitForSingleObject(mutex.h,120000);if(w!=WAIT_OBJECT_0&&w!=WAIT_ABANDONED){SetProgress(edf6ml::coreapi::Stage::Failed,0,0,L"Another preparation is still active");if((flags&edf6ml::coreapi::InteractiveConflicts)!=0)edf6ml::core::ui::error_box(L"Another EDF6 Mod Platform preparation is still active. EDF6 will not start until that writer finishes.");return w==WAIT_TIMEOUT?edf6ml::coreapi::Busy:edf6ml::coreapi::Failed;}MutexRelease release{mutex.h,true};Handle installLock;try{installLock=AcquireInstallFileLock(mods,120000);}catch(const InstallLockBusy&e){SetProgress(edf6ml::coreapi::Stage::Failed,0,0,L"Another installation writer is still active");LastError(rootPath,std::string(e.what())+"\n");if((flags&edf6ml::coreapi::InteractiveConflicts)!=0)edf6ml::core::ui::error_box_utf8(std::string("Another EDF6 Mod Platform preparation still owns this game installation.\n\n")+e.what());return edf6ml::coreapi::Busy;}catch(const std::exception&e){SetProgress(edf6ml::coreapi::Stage::Failed,0,0,L"Cannot acquire installation lock");LastError(rootPath,std::string(e.what())+"\n");if((flags&edf6ml::coreapi::InteractiveConflicts)!=0)edf6ml::core::ui::error_box_utf8(std::string("EDF6 Mod Platform cannot create its per-install preparation lock.\n\n")+e.what());return edf6ml::coreapi::Failed;}
        auto cb=[](edf6ml::coreapi::Stage st,std::uint32_t cur,std::uint32_t total,std::wstring_view msg){SetProgress(st,cur,total,msg);};
        for(unsigned attempt=0;attempt<32;++attempt){
            edf6ml::core::ui::DelayedProgress progressUi((flags&edf6ml::coreapi::AllowProgressUi)!=0,ReadProgress);
            try{(void)edf6ml::core::orchestrator::prepare(rootPath,cb);progressUi.stop();ClearLastError(rootPath);return edf6ml::coreapi::Ok;}
            catch(const std::exception&e){
                progressUi.stop();const std::string m=e.what();
                if(m.rfind("unresolved semantic conflicts:",0)==0){
                    SetProgress(edf6ml::coreapi::Stage::Conflict,0,0,L"Waiting for a mod conflict decision");
                    if((flags&edf6ml::coreapi::InteractiveConflicts)==0){LastError(rootPath,m+"\n");return edf6ml::coreapi::ConflictUnresolved;}
                    const auto outcome=edf6ml::core::ui::resolve_conflicts(mods);if(outcome==edf6ml::core::conflict_flow::Outcome::Cancelled){LastError(rootPath,"semantic conflict resolution cancelled by user\n");return edf6ml::coreapi::Cancelled;}
                    SetProgress(edf6ml::coreapi::Stage::FastCheck,0,1,L"Rebuilding after conflict decision");continue;
                }
                if(const auto*changed=dynamic_cast<const edf6ml::core::missionbundle::PluginHashMismatch*>(&e);changed&&(flags&edf6ml::coreapi::InteractiveConflicts)!=0){
                    SetProgress(edf6ml::coreapi::Stage::Conflict,0,0,L"Waiting for a decision about a changed plugin");
                    if(!edf6ml::core::ui::accept_changed_plugin(*changed)){LastError(rootPath,m+" (declined by user)\n");return edf6ml::coreapi::Cancelled;}
                    edf6ml::core::missionbundle::accept_plugin_hash(*changed);
                    SetProgress(edf6ml::coreapi::Stage::FastCheck,0,1,L"Preparing with the new plugin");continue;
                }
                LastError(rootPath,m+"\n");SetProgress(edf6ml::coreapi::Stage::Failed,0,0,L"Native preparation failed");if((flags&edf6ml::coreapi::InteractiveConflicts)!=0)edf6ml::core::ui::error_box_utf8(std::string("Automatic mod preparation failed. EDF6 will close.\n\n")+m);return edf6ml::coreapi::Failed;
            }
        }
        const std::string m="automatic conflict-resolution retry limit exceeded";LastError(rootPath,m+"\n");SetProgress(edf6ml::coreapi::Stage::Failed,0,0,L"Conflict retry limit exceeded");if((flags&edf6ml::coreapi::InteractiveConflicts)!=0)edf6ml::core::ui::error_box_utf8(m);return edf6ml::coreapi::Failed;
    }catch(const std::exception&e){std::string m=e.what();SetProgress(edf6ml::coreapi::Stage::Failed,0,0,L"Native preparation failed");try{if(gameRoot&&*gameRoot)LastError(std::filesystem::path(gameRoot),m+"\n");}catch(...){}if((flags&edf6ml::coreapi::InteractiveConflicts)!=0)edf6ml::core::ui::error_box_utf8(std::string("EDF6 Mod Platform could not prepare the game.\n\n")+m);return edf6ml::coreapi::Failed;}catch(...){SetProgress(edf6ml::coreapi::Stage::Failed,0,0,L"Native preparation failed");if((flags&edf6ml::coreapi::InteractiveConflicts)!=0)edf6ml::core::ui::error_box(L"EDF6 Mod Platform failed with an unknown native error.");return edf6ml::coreapi::Failed;}
}

BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(h);InterlockedExchange(&g_exec_scope_slot,-1);SetProgress(edf6ml::coreapi::Stage::Idle,0,0,L"EDF6MLCore " EDF6ML_BUILD_ID);}return TRUE;}
