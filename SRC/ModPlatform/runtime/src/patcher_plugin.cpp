#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <array>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <map>
#include <set>
#include <limits>
#include <string>
#include <vector>
#include "edf6ml/PluginAPI_legacy.h"
#include "edf6ml/patch_executor.hpp"
#include "edf6ml/patcher_legacy_parser.hpp"
#include "edf6ml/patcher_log_compat.hpp"
#include "edf6ml/managed_plan.hpp"
#include "edf6ml/patch_commit_policy.hpp"
#include "edf6ml/patcher_runtime_status.hpp"
#include "edf6ml/mission_scoped_inline_patch.hpp"
#include "edf6ml/core_api.hpp"
#include "edf6ml/sha256_tiny.hpp"

namespace {
static std::FILE* g_log=nullptr;
static void Log(const char* fmt,...){if(!g_log)return;SYSTEMTIME t{};GetLocalTime(&t);std::fprintf(g_log,"[%04d-%02d-%02d %02d:%02d:%02d.%03d] ",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);va_list ap;va_start(ap,fmt);std::vfprintf(g_log,fmt,ap);va_end(ap);std::fputc('\n',g_log);std::fflush(g_log);}
static bool HostRoot(std::wstring& out){std::array<wchar_t,32768> p{};DWORD n=GetModuleFileNameW(nullptr,p.data(),DWORD(p.size()));if(!n||n>=p.size())return false;std::wstring s(p.data(),n);auto k=s.find_last_of(L"\\/");if(k==std::wstring::npos)return false;out=s.substr(0,k);return true;}
static std::wstring Join(const std::wstring& a,const wchar_t* b){std::wstring r=a;if(!r.empty()&&r.back()!=L'\\')r.push_back(L'\\');r+=b;return r;}
static bool ReadFileAll(const std::wstring& p,std::string& out){std::FILE*f=_wfopen(p.c_str(),L"rb");if(!f)return false;if(std::fseek(f,0,SEEK_END)){std::fclose(f);return false;}long n=std::ftell(f);if(n<0){std::fclose(f);return false;}std::rewind(f);out.resize(std::size_t(n));if(n&&std::fread(out.data(),1,std::size_t(n),f)!=std::size_t(n)){std::fclose(f);return false;}std::fclose(f);if(out.size()>=3&&(unsigned char)out[0]==0xef&&(unsigned char)out[1]==0xbb&&(unsigned char)out[2]==0xbf)out.erase(0,3);return true;}
static bool WriteRuntimeStatus(const std::wstring& root,bool ok){const auto p=Join(root,edf6ml::patchstatus::kRelativePath);const auto text=edf6ml::patchstatus::Encode(ok);std::FILE*f=_wfopen(p.c_str(),L"wb");if(!f)return false;const bool wrote=std::fwrite(text.data(),1,text.size(),f)==text.size()&&std::fflush(f)==0;std::fclose(f);return wrote;}
static std::size_t ModuleSize(HMODULE m){if(!m)return 0;auto*b=reinterpret_cast<std::uint8_t*>(m);auto*d=reinterpret_cast<IMAGE_DOS_HEADER*>(b);if(d->e_magic!=IMAGE_DOS_SIGNATURE)return 0;auto*n=reinterpret_cast<IMAGE_NT_HEADERS64*>(b+d->e_lfanew);if(n->Signature!=IMAGE_NT_SIGNATURE)return 0;return n->OptionalHeader.SizeOfImage;}
struct Ctx{std::uintptr_t module_base{};};
static void* PAlloc(void*c,std::size_t n,std::uintptr_t near_addr){auto*ctx=reinterpret_cast<Ctx*>(c);SYSTEM_INFO si{};GetSystemInfo(&si);std::uintptr_t gran=si.dwAllocationGranularity?si.dwAllocationGranularity:0x10000;std::uintptr_t target=(near_addr?near_addr:ctx->module_base)&~(gran-1);constexpr std::uintptr_t span=0x7fff0000;for(std::uintptr_t d=0;d<span;d+=gran){if(target>=d){if(void*p=VirtualAlloc(reinterpret_cast<void*>(target-d),n,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE))return p;}if(d&&target<=std::numeric_limits<std::uintptr_t>::max()-d){if(void*p=VirtualAlloc(reinterpret_cast<void*>(target+d),n,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE))return p;}}return VirtualAlloc(nullptr,n,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE);}
static void PFree(void*,void*p){if(p)(void)VirtualFree(p,0,MEM_RELEASE);}
static bool Readable(DWORD p){if((p&PAGE_GUARD)||(p&0xff)==PAGE_NOACCESS)return false;switch(p&0xff){case PAGE_READONLY:case PAGE_READWRITE:case PAGE_WRITECOPY:case PAGE_EXECUTE_READ:case PAGE_EXECUTE_READWRITE:case PAGE_EXECUTE_WRITECOPY:return true;default:return false;}}
static bool Range(std::uintptr_t a,std::size_t n){if(!a||!n||a>std::numeric_limits<std::uintptr_t>::max()-n)return false;auto end=a+n;for(auto cur=a;cur<end;){MEMORY_BASIC_INFORMATION m{};if(VirtualQuery(reinterpret_cast<void*>(cur),&m,sizeof(m))!=sizeof(m)||m.State!=MEM_COMMIT||!Readable(m.Protect))return false;auto b=reinterpret_cast<std::uintptr_t>(m.BaseAddress);if(b>std::numeric_limits<std::uintptr_t>::max()-m.RegionSize)return false;auto nx=(b+m.RegionSize<end)?b+m.RegionSize:end;if(nx<=cur)return false;cur=nx;}return true;}
static bool PRead(void*,std::uintptr_t a,void*d,std::size_t n){if(!d||!Range(a,n))return false;std::memcpy(d,reinterpret_cast<void*>(a),n);return true;}
struct Span{void*base{};std::size_t size{};DWORD old{};bool changed=false;};
static bool PWrite(void*,std::uintptr_t a,const void*d,std::size_t n){if(!d||!Range(a,n))return false;try{auto end=a+n;std::vector<Span>s;for(auto cur=a;cur<end;){MEMORY_BASIC_INFORMATION m{};if(VirtualQuery(reinterpret_cast<void*>(cur),&m,sizeof(m))!=sizeof(m)||m.State!=MEM_COMMIT||!Readable(m.Protect))return false;auto b=reinterpret_cast<std::uintptr_t>(m.BaseAddress);if(b>std::numeric_limits<std::uintptr_t>::max()-m.RegionSize)return false;auto nx=(b+m.RegionSize<end)?b+m.RegionSize:end;if(nx<=cur)return false;s.push_back({reinterpret_cast<void*>(cur),std::size_t(nx-cur),m.Protect,false});cur=nx;}auto restore=[&](){bool ok=true;for(auto it=s.rbegin();it!=s.rend();++it)if(it->changed){DWORD q=0;if(!VirtualProtect(it->base,it->size,it->old,&q))ok=false;}return ok;};for(auto&x:s){DWORD o=0;if(!VirtualProtect(x.base,x.size,PAGE_EXECUTE_READWRITE,&o)){(void)restore();return false;}x.old=o;x.changed=true;}std::memcpy(reinterpret_cast<void*>(a),d,n);bool f=FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(a),n)!=FALSE;bool r=restore();return f&&r;}catch(...){return false;}}
static edf6ml::patcher::Callbacks CallbacksFor(HMODULE m,Ctx&ctx){ctx.module_base=reinterpret_cast<std::uintptr_t>(m);return {&ctx,ctx.module_base,PAlloc,PFree,PRead,PWrite};}

static bool Utf8Wide(std::string_view u,std::wstring& out){if(u.empty()){out.clear();return true;}int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,u.data(),int(u.size()),nullptr,0);if(n<=0)return false;out.assign(std::size_t(n),L'\0');return MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,u.data(),int(u.size()),out.data(),n)==n;}
static std::string WideUtf8(const std::wstring&w){if(w.empty())return {};int n=WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),nullptr,0,nullptr,nullptr);if(n<=0)return {};std::string out(std::size_t(n),'\0');if(WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),out.data(),n,nullptr,nullptr)!=n)return {};return out;}
static std::wstring NormalizedFullPath(const std::wstring& path){DWORD n=GetFullPathNameW(path.c_str(),0,nullptr,nullptr);if(!n||n>32768)return {};std::wstring out(std::size_t(n),L'\0');DWORD got=GetFullPathNameW(path.c_str(),n,out.data(),nullptr);if(!got||got>=n)return {};out.resize(got);for(auto&c:out){if(c==L'/')c=L'\\';else c=std::towlower(c);}return out;}
static bool SafeFolderSegment(std::string_view s){if(s.empty()||s=="."||s=="..")return false;for(char c:s){auto u=static_cast<unsigned char>(c);if(u<0x20||u==0x7f||c=='/'||c=='\\'||c==':')return false;}return true;}
static bool IsUnderBundleFolder(const std::wstring&root,const std::wstring&path,std::string_view folder){if(!SafeFolderSegment(folder))return false;std::wstring wf;if(!Utf8Wide(folder,wf))return false;auto base=NormalizedFullPath(Join(Join(root,L"Mods\\MissionBundles"),wf.c_str()));auto actual=NormalizedFullPath(path);if(base.empty()||actual.empty())return false;base+=L'\\';return actual.size()>=base.size()&&actual.compare(0,base.size(),base)==0;}
static std::string HexDigest(const std::array<std::uint8_t,32>&d){static constexpr char a[]="0123456789abcdef";std::string o;o.reserve(64);for(auto v:d){o.push_back(a[v>>4]);o.push_back(a[v&15]);}return o;}
static std::string ShaText(std::string_view s){return HexDigest(mppp::sha256tiny::bytes(s.data(),s.size()));}
static bool FileSha(const std::wstring&p,std::string&out){std::array<std::uint8_t,32>d{};if(!mppp::sha256tiny::file(p.c_str(),d))return false;out=HexDigest(d);return true;}
static void TrimCrLf(std::string&s){while(!s.empty()&&(s.back()=='\r'||s.back()=='\n'))s.pop_back();}
static bool HasExactJsonStringFieldOnce(std::string_view json,std::string_view key,std::string_view value){
    const std::string needle="\""+std::string(key)+"\":\""+std::string(value)+"\"";
    const auto first=json.find(needle);return first!=std::string_view::npos&&json.find(needle,first+1)==std::string_view::npos;
}

// A file with an error stays in the list, so the log keeps the file order; it has no plan and is never applied.
struct PreparedGlobal { std::wstring path; std::string name; edf6ml::patcher::FilePlan plan; edf6ml::patcher::legacy::ParseResult parsed; std::string error; };
struct PreparedScopedOwner { std::string owner;std::vector<int> slots;edf6ml::patcher::FilePlan merged;std::size_t files{}; };
struct ModuleInterval {std::uint64_t first{},last{};std::string name;};
static bool ModuleIntervals(const edf6ml::patcher::FilePlan&fp,std::vector<ModuleInterval>&out,std::string&error){
    for(const auto&w:fp.writes)if(w.address.kind==edf6ml::patcher::BaseKind::Module){std::uint64_t off=w.address.base;if(w.address.delta>=0){auto d=std::uint64_t(w.address.delta);if(off>UINT64_MAX-d){error="module interval overflow";return false;}off+=d;}else{auto d=std::uint64_t(-(w.address.delta+1))+1;if(off<d){error="module interval underflow";return false;}off-=d;}auto width=edf6ml::patcher::Width(w.kind,w);if(!width||off>UINT64_MAX-width){error="module interval width";return false;}out.push_back({off,off+width,fp.name});}return true;
}
static bool IntervalsOverlap(const std::vector<ModuleInterval>&a,const std::vector<ModuleInterval>&b,std::string&why){for(const auto&x:a)for(const auto&y:b)if(x.first<y.last&&y.first<x.last){why=x.name+" <-> "+y.name;return true;}return false;}

// Advance a private module image through legacy global patch order without
// touching live EDF.dll. Allocation destinations are assigned deterministic
// synthetic near addresses; only resulting MODULE bytes are materialized.
// On failure the image is unchanged, so the next file is still checked against real bytes.
static bool SimulateModuleWrites(const edf6ml::patcher::FilePlan&fp,std::vector<std::uint8_t>&image,std::string&error){
    constexpr std::uintptr_t logicalBase=0x180000000ull;std::vector<void*>allocs;allocs.reserve(fp.allocations.size());
    for(std::size_t i=0;i<fp.allocations.size();++i)allocs.push_back(reinterpret_cast<void*>(logicalBase+0x10000000ull+i*0x10000ull));
    edf6ml::patcher::Callbacks cb{};cb.module_base=logicalBase;std::vector<std::pair<std::size_t,std::vector<std::uint8_t>>>staged;
    for(const auto&w:fp.writes){if(w.address.kind!=edf6ml::patcher::BaseKind::Module)continue;std::uintptr_t addr=0;if(!edf6ml::patcher::Resolve(w.address,cb,allocs,addr)||addr<logicalBase){error="simulate address";return false;}std::vector<std::uint8_t>b;if(!edf6ml::patcher::Encode(w,cb,allocs,addr,b,error))return false;auto off=std::uint64_t(addr-logicalBase);if(off>image.size()||b.size()>image.size()-std::size_t(off)){error="simulate module range";return false;}staged.emplace_back(std::size_t(off),std::move(b));}
    for(const auto&s:staged)std::memcpy(image.data()+s.first,s.second.data(),s.second.size());
    return true;
}
static bool ParseLegacyPlan(const std::wstring&path,const std::wstring&display,const std::vector<std::uint8_t>&image,edf6ml::patcher::FilePlan&fp,edf6ml::patcher::legacy::ParseResult*details=nullptr,std::string*reason=nullptr){std::string code;const std::string name=WideUtf8(display);if(!ReadFileAll(path,code)){if(reason)*reason="cannot read the file";else Log("patch preflight read FAIL file=%s",name.c_str());return false;}auto pr=edf6ml::patcher::legacy::Parse(code,name,image.data(),image.size(),fp);if(details)*details=pr;if(!pr.ok){if(reason)*reason="line "+std::to_string(pr.line)+": "+pr.error;else Log("patch preflight parse FAIL file=%s line=%llu error=%s",name.c_str(),(unsigned long long)pr.line,pr.error.c_str());return false;}return true;}
static bool PrepareGlobal(PreparedGlobal&g,std::vector<std::uint8_t>&image){
    g.error.clear();std::wstring wide;(void)Utf8Wide(g.name,wide);
    if(ParseLegacyPlan(g.path,wide,image,g.plan,&g.parsed,&g.error)&&SimulateModuleWrites(g.plan,image,g.error))return true;
    if(g.error.empty())g.error="simulation";
    g.plan=edf6ml::patcher::FilePlan{};return false;
}
// Files outside Mods\Patches are logged with their path from the game folder, so nobody takes them for a flat file.
static std::wstring PathFromRoot(const std::wstring&root,const std::wstring&path){auto base=NormalizedFullPath(root),full=NormalizedFullPath(path);if(base.empty()||full.empty())return path;base+=L'\\';if(full.compare(0,base.size(),base)!=0)return path;std::array<wchar_t,32768>p{};DWORD n=GetFullPathNameW(path.c_str(),DWORD(p.size()),p.data(),nullptr);if(!n||n>=p.size()||n<=base.size())return path;return std::wstring(p.data()+base.size(),n-base.size());}
static void EnumerateFlat(const std::wstring&root,std::vector<std::pair<std::wstring,std::wstring>>&out){std::wstring dir=Join(root,L"Mods\\Patches"),pat=Join(dir,L"*.txt");WIN32_FIND_DATAW fd{};HANDLE h=FindFirstFileW(pat.c_str(),&fd);if(h==INVALID_HANDLE_VALUE)return;do{if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;out.emplace_back(Join(dir,fd.cFileName),fd.cFileName);}while(FindNextFileW(h,&fd));FindClose(h);}
static bool PrepareGlobals(const std::wstring&root,HMODULE mod,std::size_t size,std::vector<std::uint8_t>&scratch,std::vector<PreparedGlobal>&out,bool includeManaged=true){
    out.clear();scratch.assign(reinterpret_cast<const std::uint8_t*>(mod),reinterpret_cast<const std::uint8_t*>(mod)+size);std::vector<std::pair<std::wstring,std::wstring>>files;EnumerateFlat(root,files);
    std::string error;if(includeManaged){std::string text;if(!ReadFileAll(Join(root,L"Mods\\.edf6ml\\shadow\\PATCH_SOURCES_V1.tsv"),text)){Log("global managed patch plan missing");return false;}std::vector<edf6ml::managedplan::PatchSourceRow>rows;if(!edf6ml::managedplan::ParsePatchSources(text,rows,&error)){Log("global managed patch plan invalid: %s",error.c_str());return false;}
    for(const auto&r:rows){std::wstring p,d;if(!Utf8Wide(r.path,p)||!Utf8Wide(r.display,d)){Log("global managed patch UTF-8 FAIL");return false;}auto shown=PathFromRoot(root,p);files.emplace_back(std::move(p),std::move(shown));}}
    // One bad file is skipped, as in BlueAmulet's Patcher; the others do not depend on it.
    std::size_t bad=0;for(const auto&f:files){PreparedGlobal g;g.path=f.first;g.name=WideUtf8(f.second);if(!PrepareGlobal(g,scratch))++bad;out.push_back(std::move(g));}
    Log("global preflight PASS files=%llu skipped=%llu",(unsigned long long)(out.size()-bad),(unsigned long long)bad);return true;
}
static bool ValidateScopeMetadata(const std::wstring&root,std::string&planText,std::vector<edf6ml::managedplan::ScopedPatchSourceRow>&rows,std::vector<edf6ml::managedplan::ActiveSlotRow>&slotMap){
    std::string schema;if(!ReadFileAll(Join(root,L"Mods\\.edf6ml\\shadow\\CORE_GENERATION_SCHEMA"),schema)){Log("scope schema missing");return false;}TrimCrLf(schema);if(!edf6ml::managedplan::ValidCoreGenerationSchemaName(schema)){Log("scope schema malformed");return false;}
    std::string bindingText,allocationMap,generation,modSetFingerprint,modSet,error;if(!ReadFileAll(Join(root,L"Mods\\.edf6ml\\shadow\\PATCH_SCOPED_SOURCES_V3.tsv"),planText)||!ReadFileAll(Join(root,L"Mods\\.edf6ml\\shadow\\MISSION_ACTIVE_SLOT_MAP.tsv"),allocationMap)){Log("scope plan/allocation metadata missing");return false;}
    if(!edf6ml::managedplan::ParseScopedPatchSourcesV3(planText,rows,&error)){Log("scope plan invalid: %s",error.c_str());return false;}if(!edf6ml::managedplan::ParseActiveSlotMap(allocationMap,slotMap,&error)){Log("scope allocator map invalid: %s",error.c_str());return false;}
    if(!ReadFileAll(Join(root,L"Mods\\.edf6ml\\shadow\\EXEC_SCOPE_BINDING_V1.tsv"),bindingText)||!ReadFileAll(Join(root,L"Mods\\.edf6ml\\shadow\\GENERATION_COMPLETE_V1"),generation)||!ReadFileAll(Join(root,L"Mods\\.edf6ml\\shadow\\MOD_SET_FINGERPRINT.txt"),modSetFingerprint)||!ReadFileAll(Join(root,L"Mods\\.edf6ml\\shadow\\MOD_SET.json"),modSet)){Log("scope binding metadata missing");return false;}
    TrimCrLf(generation);TrimCrLf(modSetFingerprint);edf6ml::managedplan::ExecScopeBinding binding;if(!edf6ml::managedplan::ParseExecScopeBinding(bindingText,binding,&error)){Log("scope binding invalid: %s",error.c_str());return false;}
    const auto planSha=ShaText(planText),allocatorSha=ShaText(allocationMap);if(!edf6ml::managedplan::ExecScopeBindingMatches(binding,generation,modSetFingerprint,planSha,allocatorSha)){Log("scope binding drift generation/mod-set/plan/allocator");return false;}
    const auto schemaSha=ShaText(schema);if(!HasExactJsonStringFieldOnce(modSet,"scoped_exec_plan_sha256",planSha)||!HasExactJsonStringFieldOnce(modSet,"mod_set_sha256",modSetFingerprint)||!HasExactJsonStringFieldOnce(modSet,"session_schema_sha256",schemaSha)){Log("scope MOD_SET binding mismatch plan/mod-set/schema");return false;}
    return true;
}
static bool PrepareScoped(const std::wstring&root,const std::vector<std::uint8_t>&scratch,const edf6ml::patcher::Callbacks&cb,std::uintptr_t scopeCell,std::vector<PreparedScopedOwner>&owners){
    owners.clear();std::string planText;std::vector<edf6ml::managedplan::ScopedPatchSourceRow>rows;std::vector<edf6ml::managedplan::ActiveSlotRow>slotMap;if(!ValidateScopeMetadata(root,planText,rows,slotMap))return false;
    std::map<std::string,std::vector<edf6ml::patcher::FilePlan>>byOwner;std::map<std::string,std::vector<int>>ownerSlots;std::map<std::string,std::size_t>counts;std::map<std::string,std::vector<std::uint8_t>>ownerScratch;
    // A bundle's patches belong together: one bad file drops all patches of that bundle and none of the others.
    std::set<std::string>rejected;auto reject=[&](const std::string&owner){rejected.insert(owner);byOwner.erase(owner);ownerScratch.erase(owner);Log("scoped owner SKIPPED owner=%s",owner.c_str());};
    constexpr std::string_view knownMce="8fec8cadf33f8d243af0af0a2f68091a1a935654fd5e25496ee0002d3dcafe9d";
    for(const auto&r:rows){std::string folder;if(!edf6ml::managedplan::ScopedOwnerMatchesAllocator(r,slotMap,&folder)){Log("scoped owner/slot allocator mismatch owner=%s",r.owner.c_str());return false;}std::wstring wp,wn;if(!Utf8Wide(r.path,wp)||!Utf8Wide(r.display,wn)||!IsUnderBundleFolder(root,wp,folder)){Log("scoped source owner path mismatch owner=%s",r.owner.c_str());return false;}std::string actualSha;if(!FileSha(wp,actualSha)||actualSha!=r.sha256){Log("scoped source SHA drift file=%s",r.display.c_str());return false;}
        if(rejected.count(r.owner))continue;
        auto[itScratch,inserted]=ownerScratch.try_emplace(r.owner);if(inserted)itScratch->second=scratch;
        edf6ml::patcher::FilePlan legacy,guarded;edf6ml::patcher::legacy::ParseResult parsed;if(!ParseLegacyPlan(wp,wn,itScratch->second,legacy,&parsed)){reject(r.owner);continue;}std::string error;bool ok=false;
        if(r.sha256==knownMce){auto a=parsed.labels.find("UnlockWeapon"),b=parsed.labels.find("IsUnlockWeapon");if(a==parsed.labels.end()||b==parsed.labels.end()){Log("MCE ABI labels missing");reject(r.owner);continue;}ok=edf6ml::patcher::scoped::GuardRegistrationFile(legacy,cb,scopeCell,r.slots,{{a->second,false},{b->second,true}},guarded,error);}else ok=edf6ml::patcher::scoped::GuardFile(legacy,cb,scopeCell,r.slots,guarded,error);
        if(!ok){Log("scoped guard preflight FAIL file=%s error=%s",r.display.c_str(),error.c_str());reject(r.owner);continue;}if(!SimulateModuleWrites(legacy,itScratch->second,error)){Log("scoped legacy-order simulation FAIL file=%s error=%s",r.display.c_str(),error.c_str());reject(r.owner);continue;}if(ownerSlots.count(r.owner)&&ownerSlots[r.owner]!=r.slots){Log("scoped owner inconsistent slots");return false;}ownerSlots[r.owner]=r.slots;byOwner[r.owner].push_back(std::move(guarded));++counts[r.owner];
    }
    for(auto&kv:byOwner){PreparedScopedOwner o;o.owner=kv.first;o.slots=ownerSlots[kv.first];o.files=counts[kv.first];std::string error;if(!edf6ml::patcher::MergeFilesAtomic(kv.second,o.merged,error)){Log("scoped owner merge FAIL owner=%s error=%s",o.owner.c_str(),error.c_str());rejected.insert(o.owner);continue;}owners.push_back(std::move(o));}
    std::size_t ready=0;for(const auto&o:owners)ready+=o.files;Log("scoped preflight PASS owners=%llu files=%llu skipped_owners=%llu",(unsigned long long)owners.size(),(unsigned long long)ready,(unsigned long long)rejected.size());return true;
}
static bool CollisionPreflight(const std::vector<PreparedGlobal>&globals,const std::vector<PreparedScopedOwner>&owners){std::vector<ModuleInterval>g,s;std::string error;for(const auto&x:globals)if(!ModuleIntervals(x.plan,g,error))return false;for(const auto&o:owners)if(!ModuleIntervals(o.merged,s,error))return false;std::string why;if(IntervalsOverlap(g,s,why)){Log("global/scoped code collision preflight FAIL: %s",why.c_str());return false;}for(std::size_t i=0;i<owners.size();++i){std::vector<ModuleInterval>a;if(!ModuleIntervals(owners[i].merged,a,error))return false;for(std::size_t j=i+1;j<owners.size();++j){std::vector<ModuleInterval>b;if(!ModuleIntervals(owners[j].merged,b,error))return false;if(IntervalsOverlap(a,b,why)){Log("scoped/scoped owner collision preflight FAIL: %s",why.c_str());return false;}}}return true;}
static std::string ModuleName(HMODULE m){std::array<wchar_t,32768>p{};DWORD n=GetModuleFileNameW(m,p.data(),DWORD(p.size()));if(!n||n>=p.size())return "module";std::wstring s(p.data(),n);return WideUtf8(s.substr(s.find_last_of(L"\\/")+1));}
static std::size_t SkippedGlobals(const std::vector<PreparedGlobal>&globals){std::size_t n=0;for(const auto&g:globals)if(!g.error.empty())++n;return n;}
// The lines from "Loading patch" to the empty line are read by other mods, see patcher_log_compat.hpp.
// False only when a failed write could not be undone, so the game code is in an unknown state.
static bool ApplyPreparedGlobals(std::vector<PreparedGlobal>&globals,const edf6ml::patcher::Callbacks&cb){
    auto*module=reinterpret_cast<HMODULE>(cb.module_base);const auto size=ModuleSize(module);const auto moduleName=ModuleName(module);
    bool stale=false,intact=true;std::size_t pass=0;Log("Loading patches");
    for(auto&g:globals){
        // The later files were checked on an image that had the failed file's writes; check them again on the real one.
        if(stale&&g.error.empty()){const auto*live=reinterpret_cast<const std::uint8_t*>(cb.module_base);std::vector<std::uint8_t>image(live,live+size);(void)PrepareGlobal(g,image);}
        edf6ml::patcher::FileResult r;if(g.error.empty()){r=edf6ml::patcher::ExecuteFile(g.plan,cb);if(!r.ok){g.error=r.error;stale=true;}}
        Log("Loading patch: %s",g.name.c_str());
        for(const auto&l:edf6ml::patcher::logcompat::SymbolLines(g.parsed,r.allocations))Log("%s",l.c_str());
        if(r.ok){++pass;for(const auto&l:edf6ml::patcher::logcompat::WriteLines(g.plan,cb,r.allocations,moduleName,size))Log("%s",l.c_str());}
        else{Log("Patch error: %s",g.error.c_str());Log("Ignoring patch");}
        if(g_log){std::fputc('\n',g_log);std::fflush(g_log);}
        if(r.error=="write-failed-rollback-incomplete"){intact=false;break;}
    }
    Log("global patch summary pass=%llu total=%llu",(unsigned long long)pass,(unsigned long long)globals.size());return intact;
}
static bool ApplyPreparedScoped(const std::vector<PreparedScopedOwner>&owners,const edf6ml::patcher::Callbacks&cb){for(const auto&o:owners){auto r=edf6ml::patcher::ExecuteFile(o.merged,cb);Log("scoped owner %s owner=%s files=%llu alloc=%llu writes=%llu%s%s",r.ok?"PASS":"FAIL",o.owner.c_str(),(unsigned long long)o.files,(unsigned long long)r.allocation_count,(unsigned long long)r.write_region_count,r.error.empty()?"":" error=",r.error.empty()?"":r.error.c_str());if(!r.ok)return false;}return true;}
static volatile std::int32_t* GetScopeCell(){HMODULE core=GetModuleHandleW(L"EDF6MLCore.dll");if(!core)return nullptr;FARPROC proc=GetProcAddress(core,"EDF6MLCore_GetExecScopeCell");if(!proc)return nullptr;edf6ml::coreapi::GetExecScopeCellFn fn=nullptr;static_assert(sizeof(fn)==sizeof(proc));std::memcpy(&fn,&proc,sizeof(fn));return fn?fn():nullptr;}
static void CloseLog(){if(g_log){std::fclose(g_log);g_log=nullptr;}}
static bool Run(bool edf6){std::wstring root;if(!HostRoot(root))return false;auto lp=Join(root,L"Patcher.log");g_log=_wfopen(lp.c_str(),L"wb");Log("EDF6 Mod Platform Patcher EXEC_SCOPE_ARCH_R1 HF5.38 marker=EDF6ML_PATCHER_RUNTIME_HF538_GLOBAL_SCOPE_CELL_INDEPENDENCE_V1");Log("runtime-marker EDF6ML_PATCHER_RUNTIME_HF549_BOP1_R3_STATUS_HANDSHAKE_V1");auto finish=[&](bool ok){CloseLog();if(edf6&&!WriteRuntimeStatus(root,ok))return false;return ok;};HMODULE mod=edf6?GetModuleHandleW(L"EDF.dll"):GetModuleHandleW(nullptr);if(!mod){Log("target module missing");return finish(false);}auto sz=ModuleSize(mod);if(!sz){Log("module size invalid");return finish(false);}Ctx ctx{};auto cb=CallbacksFor(mod,ctx);
    if(!edf6){std::vector<std::uint8_t>scratch;std::vector<PreparedGlobal>globals;if(!PrepareGlobals(root,mod,sz,scratch,globals,false))return finish(false);return finish(ApplyPreparedGlobals(globals,cb));}
    std::vector<std::uint8_t>scratch;std::vector<PreparedGlobal>globals;std::vector<PreparedScopedOwner>owners;auto*cell=GetScopeCell();if(!cell)Log("exec scope cell unavailable -> managed/scoped paths disabled; flat global patches remain independent");
    const bool globalsPrepared=PrepareGlobals(root,mod,sz,scratch,globals,cell!=nullptr);
    if(!globalsPrepared){Log("global preflight FAIL -> zero mutation");return finish(false);}
    bool scopedPrepared=false;if(cell)scopedPrepared=PrepareScoped(root,scratch,cb,reinterpret_cast<std::uintptr_t>(cell),owners);
    bool scopedCollisionFree=false;if(scopedPrepared)scopedCollisionFree=CollisionPreflight(globals,owners);
    auto decision=edf6ml::patchpolicy::decide(globalsPrepared,scopedPrepared,scopedCollisionFree);
    if(!decision.commit_scoped)Log("scoped path unavailable/rejected -> global patches remain independent");
    const auto skippedBefore=SkippedGlobals(globals);Log("global patch commit begin");
    if(!ApplyPreparedGlobals(globals,cb)){Log("global commit FAIL -> scoped commit skipped");return finish(false);}
    const auto skipped=SkippedGlobals(globals);
    // Bundle patches were checked together with a global file that then failed: check them again on the real image.
    if(decision.commit_scoped&&skipped!=skippedBefore){const auto*live=reinterpret_cast<const std::uint8_t*>(mod);scratch.assign(live,live+sz);decision.commit_scoped=PrepareScoped(root,scratch,cb,reinterpret_cast<std::uintptr_t>(cell),owners)&&CollisionPreflight(globals,owners);}
    if(decision.commit_scoped){if(!ApplyPreparedScoped(owners,cb)){Log("scoped owner transaction FAIL; owner rollback proven by executor");return finish(false);}}
    else Log("scoped commit skipped; global commit preserved");
    Log("patch commit PASS global=%llu skipped=%llu scoped_owners=%llu",(unsigned long long)(globals.size()-skipped),(unsigned long long)skipped,(unsigned long long)(decision.commit_scoped?owners.size():0));
    return finish(true);
}
}
extern "C" {
BOOL __declspec(dllexport) EML4_Load(PluginInfo*){(void)Run(false);return FALSE;}
BOOL __declspec(dllexport) EML5_Load(PluginInfo*){(void)Run(false);return FALSE;}
BOOL __declspec(dllexport) EML6_Load(PluginInfo*){(void)Run(true);return FALSE;}
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH)DisableThreadLibraryCalls(h);return TRUE;}
