#pragma once
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <set>
#include <vector>

namespace edf6ml::managedplan {
inline bool ValidCoreGenerationSchemaName(std::string_view s){
    constexpr std::string_view prefix="EDF6ML_NATIVE_CORE_GENERATION_V";
    if(s.size()<=prefix.size()||s.substr(0,prefix.size())!=prefix)return false;
    for(char c:s.substr(prefix.size()))if(c<'0'||c>'9')return false;
    return true;
}

struct ModuleRow { bool asi{}; std::string path; bool required{}; std::string sha256; };
struct PatchSourceRow { std::string path, display; };
inline bool fail(std::string* error,std::string message){if(error)*error=std::move(message);return false;}
inline int nibble(char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;}
inline bool decode_hex(std::string_view in,std::string& out){if(in.empty()||(in.size()&1u))return false;out.clear();out.reserve(in.size()/2);for(std::size_t i=0;i<in.size();i+=2){int a=nibble(in[i]),b=nibble(in[i+1]);if(a<0||b<0)return false;char c=char((a<<4)|b);if(c=='\0'||static_cast<unsigned char>(c)<0x20||static_cast<unsigned char>(c)==0x7f)return false;out.push_back(c);}return !out.empty();}
inline std::string windows_path_key(std::string_view in){std::string out;out.reserve(in.size());for(char c:in){if(c=='\\')c='/';if(c>='A'&&c<='Z')c=char(c+('a'-'A'));out.push_back(c);}return out;}
inline std::string module_basename_key(std::string_view path){const auto cut=path.find_last_of("/\\");return windows_path_key(cut==std::string_view::npos?path:path.substr(cut+1));}
struct ExternalModuleIdentity {std::string name;std::string sha256;};
inline bool ValidateModuleCollisionPolicy(const std::vector<ModuleRow>& rows,const std::vector<ExternalModuleIdentity>& globalModules,std::string* error=nullptr){
    std::set<std::string> bdlNames,bdlDigests,ordinaryNames;
    for(const auto&r:rows){const auto name=module_basename_key(r.path);if(name.empty())return fail(error,"module collision empty basename");if(r.required){if(!bdlNames.insert(name).second)return fail(error,"bundle module basename collision: "+name);if(r.sha256.size()!=64||!bdlDigests.insert(r.sha256).second)return fail(error,"bundle module content collision");}else ordinaryNames.insert(name);}
    for(const auto&name:bdlNames)if(ordinaryNames.count(name))return fail(error,"bundle/package module basename collision: "+name);
    for(const auto&g:globalModules){const auto name=module_basename_key(g.name);if(!name.empty()&&bdlNames.count(name))return fail(error,"bundle/global module basename collision: "+name);if(g.sha256.size()==64&&bdlDigests.count(g.sha256))return fail(error,"bundle/global module content collision: "+name);}
    return true;
}
inline bool ValidateModuleCollisionPolicy(const std::vector<ModuleRow>& rows,const std::vector<std::string>& globalDllBasenames,std::string* error=nullptr){std::vector<ExternalModuleIdentity> ids;ids.reserve(globalDllBasenames.size());for(const auto&n:globalDllBasenames)ids.push_back({n,{}});return ValidateModuleCollisionPolicy(rows,ids,error);}
inline std::vector<std::string_view> lines(std::string_view text){std::vector<std::string_view> out;std::size_t p=0;while(p<text.size()){auto e=text.find('\n',p);auto row=text.substr(p,e==std::string_view::npos?text.size()-p:e-p);if(!row.empty()&&row.back()=='\r')row.remove_suffix(1);out.push_back(row);if(e==std::string_view::npos)break;p=e+1;}return out;}
inline bool tail_empty(const std::vector<std::string_view>& ls,std::size_t from){for(;from<ls.size();++from)if(!ls[from].empty())return false;return true;}
inline bool ParseModulePlan(std::string_view text,std::vector<ModuleRow>& out,std::string* error=nullptr){
    out.clear();if(text.size()>(8u<<20))return fail(error,"module plan too large");
    auto ls=lines(text);
    if(ls.empty()||(ls[0]!="EDF6ML_MODULE_PLAN_V1"&&ls[0]!="EDF6ML_MODULE_PLAN_V2"))return fail(error,"module plan bad header");
    const bool v2=ls[0]=="EDF6ML_MODULE_PLAN_V2";
    std::set<std::string>seen;bool eof=false;std::size_t i=1;
    for(;i<ls.size();++i){auto row=ls[i];if(row=="EOF"){eof=true;++i;break;}
        if(row.size()<5)return fail(error,"module plan bad row");
        const bool asi=row.rfind("ASI ",0)==0,dll=row.rfind("DLL ",0)==0,bundle=row.rfind("BDL ",0)==0;
        if(!asi&&!dll&&!(v2&&bundle))return fail(error,"module plan bad kind");
        auto encoded=row.substr(4);std::string sha;
        if(bundle){auto tab=encoded.find('\t');if(tab==std::string_view::npos||encoded.find('\t',tab+1)!=std::string_view::npos)return fail(error,"bundle module columns invalid");
            auto h=encoded.substr(tab+1);if(h.size()!=64)return fail(error,"bundle module SHA invalid");
            for(char c:h)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return fail(error,"bundle module SHA invalid");
            sha=std::string(h);encoded=encoded.substr(0,tab);
        }
        std::string path;if(!decode_hex(encoded,path))return fail(error,"module plan bad path hex");
        if(!seen.insert(windows_path_key(path)).second)return fail(error,"module plan duplicate path");
        out.push_back({asi,std::move(path),bundle,std::move(sha)});
        if(out.size()>4096)return fail(error,"module plan too many rows");
    }
    if(!eof)return fail(error,"module plan missing EOF");
    if(!tail_empty(ls,i))return fail(error,"module plan trailing data");
    return true;
}
inline bool ParsePatchSources(std::string_view text,std::vector<PatchSourceRow>& out,std::string* error=nullptr){
    out.clear();if(text.size()>(8u<<20))return fail(error,"patch source plan too large");auto ls=lines(text);if(ls.empty()||ls[0]!="EDF6ML_PATCH_SOURCES_V1")return fail(error,"patch source plan bad header");std::set<std::string>seen;bool eof=false;std::size_t i=1;for(;i<ls.size();++i){auto row=ls[i];if(row=="EOF"){eof=true;++i;break;}if(row.empty()||row.front()=='#')continue;auto tab=row.find('\t');if(tab==std::string_view::npos||row.find('\t',tab+1)!=std::string_view::npos)return fail(error,"patch source plan bad row");std::string path,display;if(!decode_hex(row.substr(0,tab),path)||!decode_hex(row.substr(tab+1),display))return fail(error,"patch source plan bad hex");if(!seen.insert(windows_path_key(path)).second)return fail(error,"patch source plan duplicate path");out.push_back({std::move(path),std::move(display)});if(out.size()>4096)return fail(error,"patch source plan too many rows");}if(!eof)return fail(error,"patch source plan missing EOF");if(!tail_empty(ls,i))return fail(error,"patch source plan trailing data");return true;
}

struct ScopedPatchSourceRow { std::string path,display,owner,sha256;std::vector<int> slots; };
struct ActiveSlotRow { int slot=-1;std::string bundle_folder,pack_root,bundle_id,pack_id; };
struct ExecScopeBinding { std::string generation,mod_set_sha256,plan_sha256,allocator_map_sha256; };
inline bool lower_sha256(std::string_view s){if(s.size()!=64)return false;for(char c:s)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;return true;}
inline bool safe_owner(std::string_view s){if(s.empty()||s.size()>128)return false;for(char c:s)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'))return false;return true;}
inline bool ParseScopedPatchSourcesV3(std::string_view text,std::vector<ScopedPatchSourceRow>&out,std::string*error=nullptr){
    out.clear();if(text.size()>(8u<<20))return fail(error,"scoped patch plan too large");auto ls=lines(text);if(ls.empty()||ls[0]!="EDF6ML_SCOPED_PATCH_SOURCES_V3")return fail(error,"scoped patch plan bad header");
    std::set<std::string>seen;bool eof=false;std::size_t i=1;
    for(;i<ls.size();++i){auto row=ls[i];if(row=="EOF"){eof=true;++i;break;}if(row.empty()||row.front()=='#')continue;
        std::size_t t1=row.find('\t'),t2=t1==std::string_view::npos?t1:row.find('\t',t1+1),t3=t2==std::string_view::npos?t2:row.find('\t',t2+1),t4=t3==std::string_view::npos?t3:row.find('\t',t3+1);
        if(t1==std::string_view::npos||t2==std::string_view::npos||t3==std::string_view::npos||t4==std::string_view::npos||row.find('\t',t4+1)!=std::string_view::npos)return fail(error,"scoped patch bad columns");
        ScopedPatchSourceRow e;if(!decode_hex(row.substr(0,t1),e.path)||!decode_hex(row.substr(t1+1,t2-t1-1),e.display)||!decode_hex(row.substr(t2+1,t3-t2-1),e.owner))return fail(error,"scoped patch bad hex");
        if(!safe_owner(e.owner))return fail(error,"scoped patch owner invalid");
        if(!seen.insert(windows_path_key(e.path)).second)return fail(error,"scoped patch duplicate path");
        auto v=row.substr(t3+1,t4-t3-1);std::set<int>unique;if(v.empty())return fail(error,"scoped patch empty slots");
        while(!v.empty()){auto comma=v.find(',');auto x=v.substr(0,comma);if(x.empty()||x.size()>2)return fail(error,"scoped patch slot invalid");int slot=0;for(char c:x){if(c<'0'||c>'9')return fail(error,"scoped patch slot invalid");slot=slot*10+c-'0';}if(slot<3||slot>99||!unique.insert(slot).second)return fail(error,"scoped patch slot invalid or repeated");e.slots.push_back(slot);if(comma==std::string_view::npos)break;v.remove_prefix(comma+1);}
        auto sha=row.substr(t4+1);if(!lower_sha256(sha))return fail(error,"scoped patch SHA-256 invalid");e.sha256=std::string(sha);out.push_back(std::move(e));if(out.size()>4096)return fail(error,"scoped patch too many rows");
    }
    if(!eof)return fail(error,"scoped patch missing EOF");
    if(!tail_empty(ls,i))return fail(error,"scoped patch trailing data");
    return true;
}
inline bool ParseActiveSlotMap(std::string_view text,std::vector<ActiveSlotRow>&out,std::string*error=nullptr){
    out.clear();auto ls=lines(text);if(ls.empty()||ls[0]!="#slot\tbundle_folder\tpack_root\tbundle_id\tpack_id")return fail(error,"active slot map bad header");std::set<int>slots;bool saw_generation=false;
    for(std::size_t i=1;i<ls.size();++i){auto row=ls[i];if(row.empty())continue;if(row.rfind("#generation\t",0)==0){if(saw_generation||row.size()<=12)return fail(error,"active slot map bad generation");saw_generation=true;continue;}if(row.front()=='#')continue;
        std::array<std::string_view,5>f{};std::size_t start=0;for(std::size_t k=0;k<4;++k){auto t=row.find('\t',start);if(t==std::string_view::npos)return fail(error,"active slot map bad row");f[k]=row.substr(start,t-start);start=t+1;}if(row.find('\t',start)!=std::string_view::npos)return fail(error,"active slot map bad row");f[4]=row.substr(start);
        if(f[0].size()!=2||f[0][0]<'0'||f[0][0]>'9'||f[0][1]<'0'||f[0][1]>'9')return fail(error,"active slot map bad slot");
        int slot=(f[0][0]-'0')*10+(f[0][1]-'0');
        if(slot<3||slot>99||!slots.insert(slot).second)return fail(error,"active slot map duplicate/invalid slot");
        ActiveSlotRow a;a.slot=slot;a.bundle_folder=std::string(f[1]);a.pack_root=std::string(f[2]);a.bundle_id=std::string(f[3]);a.pack_id=std::string(f[4]);if(!safe_owner(a.bundle_id))return fail(error,"active slot bundle id invalid");out.push_back(std::move(a));
    }
    return saw_generation;
}
inline bool ParseExecScopeBinding(std::string_view text,ExecScopeBinding&out,std::string*error=nullptr){
    out={};auto ls=lines(text);if(ls.empty()||ls[0]!="EDF6ML_EXEC_SCOPE_BINDING_V1")return fail(error,"exec binding bad header");bool eof=false;std::set<std::string>seen;
    for(std::size_t i=1;i<ls.size();++i){auto row=ls[i];if(row.empty())continue;if(row=="EOF"){eof=true;for(++i;i<ls.size();++i)if(!ls[i].empty())return fail(error,"exec binding trailing data");break;}auto t=row.find('\t');if(t==std::string_view::npos||row.find('\t',t+1)!=std::string_view::npos)return fail(error,"exec binding bad row");auto k=row.substr(0,t),v=row.substr(t+1);if(!seen.insert(std::string(k)).second)return fail(error,"exec binding duplicate key");if(k=="#generation")out.generation=std::string(v);else if(k=="#mod_set_sha256")out.mod_set_sha256=std::string(v);else if(k=="#plan_sha256")out.plan_sha256=std::string(v);else if(k=="#allocator_map_sha256")out.allocator_map_sha256=std::string(v);else return fail(error,"exec binding unknown key");}
    if(!eof||out.generation.empty()||!lower_sha256(out.mod_set_sha256)||!lower_sha256(out.plan_sha256)||!lower_sha256(out.allocator_map_sha256))return fail(error,"exec binding incomplete");
    return true;
}
inline bool ExecScopeBindingMatches(const ExecScopeBinding&b,std::string_view generation,std::string_view modSetSha,std::string_view planSha,std::string_view allocatorMapSha){
    return b.generation==generation&&b.mod_set_sha256==modSetSha&&b.plan_sha256==planSha&&b.allocator_map_sha256==allocatorMapSha;
}
inline bool ScopedOwnerMatchesAllocator(const ScopedPatchSourceRow&r,const std::vector<ActiveSlotRow>&map,std::string*folder=nullptr){
    // Keep this comparison deliberately simple and ABI-neutral. Both parsers already
    // reject duplicate physical slots, but this helper also validates exact one-to-one
    // membership so callers cannot accidentally broaden owner scope.
    std::vector<int>canonical;std::string ownerFolder;
    for(const auto&a:map)if(a.bundle_id==r.owner){
        canonical.push_back(a.slot);
        if(ownerFolder.empty())ownerFolder=a.bundle_folder;else if(ownerFolder!=a.bundle_folder)return false;
    }
    if(canonical.empty()||canonical.size()!=r.slots.size())return false;
    for(int slot:canonical){std::size_t hits=0;for(int requested:r.slots)if(requested==slot)++hits;if(hits!=1)return false;}
    for(int requested:r.slots){std::size_t hits=0;for(int slot:canonical)if(slot==requested)++hits;if(hits!=1)return false;}
    if(folder)*folder=ownerFolder;
    return true;
}

}
