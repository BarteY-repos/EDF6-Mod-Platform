#pragma once
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include "edf6ml/core_api.hpp"
#include "edf6ml/native_mission_bundle.hpp"
#include "edf6ml/native_embedded_execution_scope.hpp"
#include "edf6ml/native_hakken.hpp"
#include "edf6ml/native_mml.hpp"
#include "edf6ml/native_package.hpp"
#include "edf6ml/native_provider_plan.hpp"
#include "edf6ml/native_publish.hpp"
#include "edf6ml/native_shared_assets.hpp"
#include "edf6ml/native_session_identity.hpp"
#include "edf6ml/native_source_bridge.hpp"
#include "edf6ml/native_snapshot.hpp"
#include "edf6ml/native_vanilla.hpp"

namespace edf6ml::core::orchestrator {
namespace fs=std::filesystem;
inline constexpr std::string_view kGenerationSchema="EDF6ML_NATIVE_CORE_GENERATION_V41";
using ProgressFn=std::function<void(coreapi::Stage,std::uint32_t,std::uint32_t,std::wstring_view)>;

inline std::string read_text(const fs::path&p){std::ifstream f(p,std::ios::binary);if(!f)return {};return std::string((std::istreambuf_iterator<char>(f)),{});}
inline std::string utf8(const fs::path&p){auto s=p.generic_u8string();return {reinterpret_cast<const char*>(s.data()),s.size()};}
inline std::string hex(std::string_view s){return snapshot::hex(s);}
inline bool starts_with_line(std::string_view s,std::string_view line){return s.size()>=line.size()&&s.substr(0,line.size())==line&&(s.size()==line.size()||s[line.size()]=='\r'||s[line.size()]=='\n');}
inline std::string session_content_tsv(const missionbundle::Result&m){
    struct Row{std::string key,hash;int slot=-1;};std::vector<Row>rows;rows.reserve(m.session_content.size());
    for(const auto&v:m.session_content){if(!v.is_object())throw std::runtime_error("session content row not object");Row r{v.string_or("logical_key"),v.string_or("active_content_sha256"),json::exact_int(v.num_or("physical_slot",-1),"session_content.physical_slot")};session::validate_logical_key(r.key);session::validate_slot(r.slot);(void)session::parse_sha256(r.hash);rows.push_back(std::move(r));}
    std::sort(rows.begin(),rows.end(),[](const Row&a,const Row&b){return a.key<b.key;});for(std::size_t i=1;i<rows.size();++i)if(rows[i-1].key==rows[i].key)throw std::runtime_error("duplicate session logical identity: "+rows[i].key);std::set<int> sessionSlots;for(const auto&r:rows)if(!sessionSlots.insert(r.slot).second)throw std::runtime_error("duplicate session physical slot: "+std::to_string(r.slot));
    const auto schema=package::sha_bytes(std::string(kGenerationSchema));std::string out="EDF6ML_SESSION_CONTENT_V1\n#schema_sha256\t"+schema+"\n#logical_key\tactive_content_sha256\tphysical_slot\n";for(const auto&r:rows)out+=r.key+"\t"+r.hash+"\t"+std::to_string(r.slot)+"\n";out+="EOF\n";return out;
}
inline void progress(const ProgressFn&cb,coreapi::Stage st,std::uint32_t cur,std::uint32_t total,std::wstring_view msg){if(cb)cb(st,cur,total,msg);}
inline fs::path loose_baseline_path(const fs::path&mods,std::string_view logical){
    const auto rel=package::safe_rel(std::string(logical));
    const auto p=mods/package::path_from_utf8(rel);
    if(!fs::is_regular_file(p))return {};
    if(package::is_link_or_reparse(p)||!package::within_root(mods,p))throw std::runtime_error("legacy loose baseline path unsafe: "+rel);
    return p;
}
inline std::vector<std::uint8_t> read_file_bytes(const fs::path&p){
    std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("cannot read legacy loose baseline: "+utf8(p));
    return {std::istreambuf_iterator<char>(f),{}};
}
inline std::string remember_baseline_path(std::map<std::string,std::string>&paths,std::string logical){
    logical=package::safe_rel(std::move(logical));const auto key=package::fold(logical);
    return paths.emplace(key,std::move(logical)).first->second;
}

inline bool published_state_fresh(const fs::path&mods,std::string*why=nullptr){
    const auto shadow=mods/".edf6ml"/"shadow",state=mods/".edf6ml"/"state";
    const auto registryNext=read_text(shadow/"MISSION_SLOT_REGISTRY_NEXT.json");
    if(registryNext.empty()||read_text(missionbundle::registry_path(mods))!=registryNext||read_text(missionbundle::registry_backup_path(mods))!=registryNext){if(why)*why="mission-registry-state-drift";return false;}
    const auto weaponNext=read_text(shadow/"WEAPON_INDEX_REGISTRY_NEXT.json");
    if(!weaponNext.empty()){if(read_text(weaponindex::registry_path(mods))!=weaponNext||read_text(weaponindex::registry_backup_path(mods))!=weaponNext){if(why)*why="weapon-index-registry-state-drift";return false;}}
    const auto packageNext=read_text(shadow/"PACKAGE_SET_STATE_NEXT.json");
    if(packageNext.empty()||read_text(state/"PACKAGE_SET.json")!=packageNext){if(why)*why="package-set-state-drift";return false;}
    const auto modNext=read_text(shadow/"MOD_SET_STATE_NEXT.json");
    if(modNext.empty()||read_text(state/"MOD_SET.json")!=modNext){if(why)*why="mod-set-state-drift";return false;}
    return true;
}
struct EmbeddedScopePlan{plan::ScopedResourceSet scoped;std::string report,fingerprint;std::size_t scoped_count{},global_count{};};
using CollisionReason=std::function<std::string(std::string_view)>;
inline EmbeddedScopePlan build_embedded_scope_plan(const package::Catalog&catalog,const CollisionReason&baseline_collision={}){
    std::map<std::string,std::size_t> claims;for(const auto&p:catalog.active)for(const auto&e:p.entries)if(e.kind=="resource")++claims[package::fold(e.virtual_path)];
    struct Row{std::string package_id,bundle_id,logical,decision,reason;};std::vector<Row>rows;
    EmbeddedScopePlan out;
    for(const auto&p:catalog.active){if(p.mission_bundle_id.empty())continue;for(const auto&e:p.entries){if(e.kind!="resource")continue;const auto key=package::fold(e.virtual_path);std::string reason;if(claims[key]>1)reason="provider-collision";else if(baseline_collision)reason=baseline_collision(e.virtual_path);const bool scoped=!reason.empty();if(scoped){out.scoped.insert(plan::resource_claim_key(p,e));++out.scoped_count;}else ++out.global_count;rows.push_back({p.id,p.mission_bundle_id,e.virtual_path,scoped?"BUNDLE":"GLOBAL",scoped?reason:"unique"});}}
    std::sort(rows.begin(),rows.end(),[](const Row&a,const Row&b){if(package::fold(a.package_id)!=package::fold(b.package_id))return package::fold(a.package_id)<package::fold(b.package_id);return package::fold(a.logical)<package::fold(b.logical);});
    out.report="EDF6ML_EMBEDDED_RESOURCE_SCOPE_V1\n#package\tbundle\tlogical_hex\tdecision\treason\n";for(const auto&r:rows)out.report+=r.package_id+"\t"+r.bundle_id+"\t"+hex(r.logical)+"\t"+r.decision+"\t"+r.reason+"\n";out.report+="EOF\n";out.fingerprint=package::sha_bytes(out.report);return out;
}
inline void scope_embedded_package_resources(const package::Catalog&catalog,const plan::ScopedResourceSet&scoped,missionbundle::Result&mission,publish::Transaction&tx){
    std::map<std::string,std::set<int>> slotsByBundle;
    for(const auto&v:mission.allocation_identities){if(!v.is_object())throw std::runtime_error("MissionBundle allocation identity is not object");auto key=v.string_or("logical_key");auto slash=key.find('/');if(slash==std::string::npos)continue;const int slot=json::exact_int(v.num_or("physical_slot",-1),"MissionBundle allocation physical_slot");if(slot<3||slot>99)continue;slotsByBundle[package::fold(key.substr(0,slash))].insert(slot);}
    std::map<std::string,missionbundle::FileRoute> routes,embedded;for(const auto&r:mission.file_routes)missionbundle::put_route(routes,r.slot,r.scope,r.tail,r.target);
    for(const auto&p:catalog.active){if(p.mission_bundle_id.empty())continue;auto it=slotsByBundle.find(package::fold(p.mission_bundle_id));if(it==slotsByBundle.end())throw std::runtime_error("embedded package owner has no active MissionBundle allocation: "+p.id);for(const auto&e:p.entries){if(!plan::mission_scoped_embedded_resource(p,e,&scoped))continue;for(int slot:it->second)missionbundle::put_route(embedded,slot,'B',e.virtual_path,e.bound_path);}}
    // Asset deduplication turns an override file of the Bundle into a 'B' route as well. The package route replaces it, as
    // it precedes the override folder while the file is still there. Two packages with the same file remain a collision.
    for(auto&[key,r]:embedded)routes.insert_or_assign(key,std::move(r));
    mission.file_routes.clear();for(const auto&[_,r]:routes)mission.file_routes.push_back(r);publish::write_file(tx.path("MISSION_FILE_ROUTE_V1.tsv"),missionbundle::file_route_text(mission.file_routes));
}
inline json::Value build_mod_set(const package::Catalog&catalog,const missionbundle::Result&mission,std::string_view scopeFingerprint={},std::string_view execPlanSha={}){json::Object payload;payload["package_set_sha256"]=catalog.set_fingerprint;payload["bundle_set_sha256"]=mission.bundle_set_sha256;if(!scopeFingerprint.empty())payload["embedded_scope_sha256"]=std::string(scopeFingerprint);if(!execPlanSha.empty())payload["scoped_exec_plan_sha256"]=std::string(execPlanSha);const auto digest=package::sha_bytes(json::canonical(json::Value(payload)));json::Object root;root["format"]="edf6ml-mod-set-v1";root["mod_set_sha256"]=digest;root["package_set_sha256"]=catalog.set_fingerprint;root["bundle_set_sha256"]=mission.bundle_set_sha256;if(!scopeFingerprint.empty())root["embedded_scope_sha256"]=std::string(scopeFingerprint);if(!execPlanSha.empty())root["scoped_exec_plan_sha256"]=std::string(execPlanSha);root["session_content_format"]="edf6ml-session-content-v1";root["session_schema_sha256"]=package::sha_bytes(std::string(kGenerationSchema));json::Array packages;for(std::size_t i=0;i<catalog.active.size();++i){const auto&p=catalog.active[i];json::Object row;row["id"]=p.id;row["version"]=p.version;row["fingerprint"]=p.fingerprint;row["resolved_order"]=double(i);packages.emplace_back(std::move(row));}root["packages"]=std::move(packages);root["bundles"]=mission.bundle_fingerprints;root["allocations"]=mission.allocation_identities;root["session_content"]=mission.session_content;return json::Value(std::move(root));}
inline std::string trim_line(std::string s){while(!s.empty()&&(s.back()=='\r'||s.back()=='\n'))s.pop_back();return s;}
inline bool generated_exec_scope_fresh(const fs::path&shadow,std::string*why=nullptr){try{
    const auto binding=read_text(shadow/"EXEC_SCOPE_BINDING_V1.tsv");
    const auto plan=read_text(shadow/"PATCH_SCOPED_SOURCES_V3.tsv");
    const auto allocator=read_text(shadow/"MISSION_ACTIVE_SLOT_MAP.tsv");
    const auto modSetText=read_text(shadow/"MOD_SET.json");
    const auto generation=trim_line(read_text(shadow/"GENERATION_COMPLETE_V1"));
    const auto modSetFingerprint=trim_line(read_text(shadow/"MOD_SET_FINGERPRINT.txt"));
    if(binding.empty()||plan.empty()||allocator.empty()||modSetText.empty()||generation.empty()||modSetFingerprint.empty()){if(why)*why="exec-scope-generated-metadata-missing";return false;}
    if(!starts_with_line(binding,"EDF6ML_EXEC_SCOPE_BINDING_V1")){if(why)*why="exec-scope-binding-header";return false;}
    std::map<std::string,std::string> meta;bool eof=false;std::size_t pos=0;
    while(pos<=binding.size()){auto e=binding.find('\n',pos);auto line=binding.substr(pos,e==std::string::npos?binding.size()-pos:e-pos);if(!line.empty()&&line.back()=='\r')line.pop_back();pos=e==std::string::npos?binding.size()+1:e+1;if(line=="EOF"){eof=true;break;}if(line.empty()||line=="EDF6ML_EXEC_SCOPE_BINDING_V1")continue;if(line.front()!='#'){if(why)*why="exec-scope-binding-row";return false;}auto tab=line.find('\t');if(tab==std::string::npos||tab<=1||tab+1>=line.size()){if(why)*why="exec-scope-binding-row";return false;}auto key=line.substr(1,tab-1),value=line.substr(tab+1);if(!meta.emplace(std::move(key),std::move(value)).second){if(why)*why="exec-scope-binding-duplicate";return false;}}
    if(!eof||meta.size()!=4){if(why)*why="exec-scope-binding-fields";return false;}
    const auto need=[&](const char*k)->std::string{auto it=meta.find(k);return it==meta.end()?std::string{}:it->second;};
    const auto planSha=package::sha_bytes(plan),allocatorSha=package::sha_bytes(allocator);
    if(need("generation")!=generation){if(why)*why="exec-scope-generation-drift";return false;}
    if(need("mod_set_sha256")!=modSetFingerprint){if(why)*why="exec-scope-mod-set-binding-drift";return false;}
    if(need("plan_sha256")!=planSha){if(why)*why="exec-scope-plan-drift";return false;}
    if(need("allocator_map_sha256")!=allocatorSha){if(why)*why="exec-scope-allocator-drift";return false;}
    const auto modSet=json::parse(modSetText);
    if(!modSet.is_object()||modSet.string_or("format")!="edf6ml-mod-set-v1"){if(why)*why="exec-scope-mod-set-format";return false;}
    if(modSet.string_or("mod_set_sha256")!=modSetFingerprint){if(why)*why="exec-scope-mod-set-fingerprint-drift";return false;}
    if(modSet.string_or("scoped_exec_plan_sha256")!=planSha){if(why)*why="exec-scope-mod-set-plan-drift";return false;}
    if(why)*why="fresh";
    return true;
}catch(const std::exception&e){if(why)*why=std::string("exec-scope-generated-metadata:")+e.what();return false;}}
inline constexpr std::string_view kPreparedStateBinding="PREPARED_STATE_BINDING_V1.tsv";
inline constexpr std::string_view kMissionRegistryNext="MISSION_SLOT_REGISTRY_NEXT.json";
inline constexpr std::string_view kWeaponRegistryNext="WEAPON_INDEX_REGISTRY_NEXT.json";
inline constexpr std::string_view kPackageSetNext="PACKAGE_SET_STATE_NEXT.json";
inline constexpr std::string_view kModSetNext="MOD_SET_STATE_NEXT.json";

inline std::string prepared_state_binding(const fs::path&shadow,std::string_view generation){
    if(generation.empty())return {};
    std::string binding="EDF6ML_PREPARED_STATE_BINDING_V1\n"+std::string(generation)+"\n";
    for(const auto name:{kMissionRegistryNext,kWeaponRegistryNext,kPackageSetNext,kModSetNext,
                         std::string_view("SESSION_CONTENT_V1.tsv"),std::string_view("SOURCE_BRIDGE_V1.tsv")}){
        const auto path=shadow/name;
        if(name==kWeaponRegistryNext&&!fs::exists(path)){
            binding+=std::string(name)+"\tNONE\n";
            continue;
        }
        if(!fs::is_regular_file(path))return {};
        const auto bytes=read_text(path);
        if(bytes.empty())return {};
        binding+=std::string(name)+"\t"+package::sha_bytes(bytes)+"\n";
    }
    return binding+"EOF\n";
}

inline void recover_prepared_publish(const fs::path&mods){
    const auto owner=mods/".edf6ml",shadow=owner/"shadow",state=owner/"state";
    const auto journal=publish::Transaction::read_journal(state/"PUBLISH_JOURNAL_V1");
    if(journal.starts_with(publish::Transaction::kStateJournal)){
        const auto recorded=std::string_view(journal).substr(publish::Transaction::kStateJournal.size());
        const auto proposed=recorded.substr(0,32);
        const auto lowerHex=[](std::string_view text){
            return std::all_of(text.begin(),text.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});
        };
        if(recorded.size()!=98||recorded[32]!='\n'||recorded.back()!='\n'||
           !lowerHex(proposed)||!lowerHex(recorded.substr(33,64)))
            throw std::runtime_error("publish recovery invalid state journal");

        if(!fs::exists(owner/".shadow.stage")&&fs::exists(shadow)){
            const auto generation=trim_line(read_text(shadow/"GENERATION_COMPLETE_V1"));
            // V37 could leave the old live tree and its durable state in place
            // after removing the abandoned stage but before removing its journal.
            if(generation.size()==32&&lowerHex(generation)&&generation!=proposed&&
               !fs::exists(owner/".shadow.backup")&&generated_exec_scope_fresh(shadow)&&published_state_fresh(mods)){
                publish::Transaction::recover_only(mods);
                return;
            }
            const auto binding=prepared_state_binding(shadow,generation);
            if(binding.empty()||read_text(shadow/kPreparedStateBinding)!=binding||
               generation!=proposed||package::sha_bytes(binding)!=recorded.substr(33,64))
                throw std::runtime_error("published generation pending-state verification failed");
            // Do not allocate against a partially written registry.
            missionbundle::commit_registry(mods,read_text(shadow/kMissionRegistryNext));
            if(fs::is_regular_file(shadow/kWeaponRegistryNext))
                weaponindex::commit_registry(mods,read_text(shadow/kWeaponRegistryNext));
            package::write_atomic(state/"PACKAGE_SET.json",read_text(shadow/kPackageSetNext));
            package::write_atomic(state/"MOD_SET.json",read_text(shadow/kModSetNext));
        }
    }else if(!journal.empty()&&!journal.starts_with(publish::Transaction::kLegacyJournal)){
        throw std::runtime_error("publish recovery unrecognized journal");
    }
    // A surviving stage means the rename never won. Recover the old shadow.
    publish::Transaction::recover_only(mods);
}

inline bool fast_fresh(const fs::path&game,const fs::path&mods,std::string*why=nullptr,usn::Index* index=nullptr){
    const auto shadow=mods/".edf6ml"/"shadow";
    if(!starts_with_line(read_text(shadow/"CORE_GENERATION_SCHEMA"),kGenerationSchema)){if(why)*why="core-generation-schema";return false;}
    if(trim_line(read_text(shadow/"VANILLA_ARCHIVE_IDENTITY.txt"))!=vanilla::archive_identity(game)){if(why)*why="vanilla-archive-identity";return false;}
    const auto binding=prepared_state_binding(shadow,trim_line(read_text(shadow/"GENERATION_COMPLETE_V1")));
    if(binding.empty()||read_text(shadow/kPreparedStateBinding)!=binding){if(why)*why="prepared-state-binding-drift";return false;}
    if(!fs::is_regular_file(shadow/"VOICE_CAPTIONS_V1.tsv")){if(why)*why="voice-captions-plan";return false;}   // prepared by an older version
    if(!published_state_fresh(mods,why))return false;
    if(!generated_exec_scope_fresh(shadow,why))return false;
    return snapshot::check_file(mods,shadow/"SOURCE_SNAPSHOT.tsv",why,index);
}
inline bool fast_fresh(const fs::path&mods,std::string*why=nullptr){return fast_fresh(mods.parent_path(),mods,why);}
inline void record_fast_check(const fs::path&mods,bool hit,std::string_view why) noexcept {
    try{package::write_atomic(mods/".edf6ml"/"state"/"FAST_PATH_LAST_CHECK.txt",std::string(hit?"HIT\t":"MISS\t")+std::string(why)+"\n");}catch(...){}
}

inline bool looks_like_patcher(const package::Entry&e){auto name=package::fold(package::utf8(e.bound_path.filename()));if(name=="patcher.dll")return true;if(!package::suffix_ci(name,".dll"))return false;std::ifstream f(e.bound_path,std::ios::binary);if(!f)return false;std::string b((std::istreambuf_iterator<char>(f)),{});return b.find("EDF Patcher")!=std::string::npos||b.find("Patcher v1.")!=std::string::npos;}
struct PlanText{std::string text;std::size_t count{};};
inline std::map<std::string,std::size_t> resolved_package_ranks(const package::Catalog&cat){
    std::map<std::string,const package::Package*> by;
    for(const auto&p:cat.active){
        if(!by.emplace(p.id,&p).second) throw std::runtime_error("duplicate active package id: "+p.id);
    }
    std::map<std::string,int> indeg;
    std::map<std::string,std::vector<std::string>> after;
    for(const auto&[id,p]:by){(void)p;indeg[id]=0;}
    for(const auto&[id,p]:by){
        for(const auto&d:p->dependencies){
            if(!by.count(d.id)) throw std::runtime_error(id+": missing active dependency "+d.id);
            after[d.id].push_back(id);
            ++indeg[id];
        }
    }
    auto less=[&](const std::string&a,const std::string&b){
        const auto&A=*by.at(a),&B=*by.at(b);
        if(A.order!=B.order) return A.order<B.order;
        if(a!=b) return a<b;
        return utf8(A.source.filename())<utf8(B.source.filename());
    };
    std::vector<std::string> ready;
    for(const auto&[id,n]:indeg) if(n==0) ready.push_back(id);
    std::sort(ready.begin(),ready.end(),less);
    std::map<std::string,std::size_t> rank;
    std::size_t next=0;
    while(!ready.empty()){
        auto id=ready.front();
        ready.erase(ready.begin());
        rank[id]=next++;
        for(const auto&n:after[id]){
            if(--indeg[n]==0){
                ready.push_back(n);
                std::sort(ready.begin(),ready.end(),less);
            }
        }
    }
    if(rank.size()!=by.size()) throw std::runtime_error("active package dependency cycle");
    return rank;
}
struct ModuleRow{const package::Package*p{};const package::Entry*e{};std::size_t rank{};int pass{};bool asi{};};
inline PlanText module_plan(const package::Catalog&cat,const missionbundle::Result*mission=nullptr){auto ranks=resolved_package_ranks(cat);std::vector<ModuleRow>rows;for(const auto&p:cat.active){auto rank=ranks.at(p.id);for(const auto&e:p.entries){if(e.kind=="legacy_plugin"){if(!embeddedscope::must_block_global_execution(p,e)&&!looks_like_patcher(e))rows.push_back({&p,&e,rank,0,false});}else if(e.kind=="legacy_asi"&&!embeddedscope::must_block_global_execution(p,e))rows.push_back({&p,&e,rank,e.source_location=="root_asi"?2:1,true});}}std::sort(rows.begin(),rows.end(),[](const ModuleRow&a,const ModuleRow&b){if(a.pass!=b.pass)return a.pass<b.pass;if(a.rank!=b.rank)return a.rank<b.rank;auto ar=package::fold(a.e->virtual_path),br=package::fold(b.e->virtual_path);if(ar!=br)return ar<br;return package::fold(utf8(fs::absolute(a.e->bound_path)))<package::fold(utf8(fs::absolute(b.e->bound_path)));});std::string o="EDF6ML_MODULE_PLAN_V1\n";for(const auto&r:rows)o+=(r.asi?"ASI ":"DLL ")+hex(utf8(fs::absolute(r.e->bound_path)))+"\n";if(mission&&!mission->runtime_plugins.empty()){
    o="EDF6ML_MODULE_PLAN_V2\n"+o.substr(std::string("EDF6ML_MODULE_PLAN_V1\n").size());
    std::set<std::string> seen;
    for(const auto&r:rows)seen.insert(package::fold(utf8(fs::absolute(r.e->bound_path))));
    std::vector<missionbundle::RuntimePlugin> plugins=mission->runtime_plugins;
    std::sort(plugins.begin(),plugins.end(),[](const auto&a,const auto&b){
        if(a.bundle_id!=b.bundle_id)return a.bundle_id<b.bundle_id;
        return package::fold(a.path)<package::fold(b.path);
    });
    for(const auto&plugin:plugins){
        const auto abs=utf8(fs::absolute(plugin.absolute));
        if(!seen.insert(package::fold(abs)).second)throw std::runtime_error("duplicate bundle plugin DLL source: "+abs);
        o+="BDL "+hex(abs)+"\t"+plugin.sha256+"\n";
    }
    return {o+"EOF\n",rows.size()+plugins.size()};
}
    o+="EOF\n";return {std::move(o),rows.size()};}
// Read by the runtime at start-up: the Bundles' own music banks, in a fixed order (Bundle id, then path), so the
// first bank that knows a cue name is always the same one. owner and logical path are hex UTF-8; logical is under Mods.
inline PlanText music_bank_plan(const missionbundle::Result&mission){
    auto banks=mission.music_banks;
    std::sort(banks.begin(),banks.end(),[](const auto&a,const auto&b){
        if(package::fold(a.bundle_id)!=package::fold(b.bundle_id))return package::fold(a.bundle_id)<package::fold(b.bundle_id);
        return package::fold(a.path)<package::fold(b.path);
    });
    if(banks.size()>64)throw std::runtime_error("more than 64 MissionBundle music banks");
    std::string o="EDF6ML_MUSIC_BANKS_V1\n#owner_hex\tlogical_hex\tsha256\n";std::set<std::string>seen;
    for(const auto&b:banks){
        if(!seen.insert(package::fold(b.logical)).second)throw std::runtime_error("duplicate MissionBundle music bank: "+b.logical);
        o+=hex(package::fold(b.bundle_id))+"\t"+hex(b.logical)+"\t"+b.sha256+"\n";
    }
    return {o+"EOF\n",banks.size()};
}
// The captions of the Bundles' spoken lines, in the order of their banks: the bank that plays a line comes first here too.
inline PlanText voice_caption_plan(const missionbundle::Result&mission){
    auto banks=mission.music_banks;
    std::sort(banks.begin(),banks.end(),[](const auto&a,const auto&b){
        if(package::fold(a.bundle_id)!=package::fold(b.bundle_id))return package::fold(a.bundle_id)<package::fold(b.bundle_id);
        return package::fold(a.path)<package::fold(b.path);
    });
    std::string o="EDF6ML_VOICE_CAPTIONS_V1\n#line\tlanguage\ttext_hex\n";std::size_t n=0;std::set<std::string>seen;
    for(const auto&b:banks)for(const auto&[line,texts]:b.captions){
        if(!seen.insert(line).second)continue;
        for(const auto&[loc,text]:texts){o+=line+"\t"+loc+"\t"+hex(text)+"\n";++n;}
    }
    return {o+"EOF\n",n};
}
struct PatchRow{const package::Package*p{};const package::Entry*e{};std::size_t rank{};};
inline PlanText patch_sources(const package::Catalog&cat){auto ranks=resolved_package_ranks(cat);std::vector<PatchRow>rows;for(const auto&p:cat.active){auto rank=ranks.at(p.id);for(const auto&e:p.entries)if(e.kind=="legacy_patch"&&!embeddedscope::must_block_global_execution(p,e))rows.push_back({&p,&e,rank});}std::sort(rows.begin(),rows.end(),[](const PatchRow&a,const PatchRow&b){if(a.rank!=b.rank)return a.rank<b.rank;auto ar=package::fold(a.e->virtual_path),br=package::fold(b.e->virtual_path);if(ar!=br)return ar<br;return package::fold(utf8(fs::absolute(a.e->bound_path)))<package::fold(utf8(fs::absolute(b.e->bound_path)));});std::string o="EDF6ML_PATCH_SOURCES_V1\n#path_hex\tdisplay_hex\n";for(const auto&r:rows)o+=hex(utf8(fs::absolute(r.e->bound_path)))+"\t"+hex(r.e->virtual_path)+"\n";o+="EOF\n";return {std::move(o),rows.size()};}
inline PlanText scoped_patch_sources_v3(const package::Catalog&cat,const missionbundle::Result&mission){
    std::map<std::string,std::set<int>> slotsByBundle;
    for(const auto&v:mission.allocation_identities){
        if(!v.is_object())throw std::runtime_error("scope allocation identity malformed");
        const auto key=v.string_or("logical_key");auto slash=key.find('/');if(slash==std::string::npos)continue;
        const int slot=json::exact_int(v.num_or("physical_slot",-1),"scoped executable slot");
        if(slot<3||slot>99)throw std::runtime_error("invalid scoped executable MissionPack slot");
        slotsByBundle[package::fold(key.substr(0,slash))].insert(slot);
    }
    auto ranks=resolved_package_ranks(cat);std::vector<PatchRow>rows;
    for(const auto&p:cat.active){if(p.mission_bundle_id.empty())continue;auto rank=ranks.at(p.id);
        for(const auto&e:p.entries)if(e.kind=="legacy_patch")rows.push_back({&p,&e,rank});}
    std::sort(rows.begin(),rows.end(),[](const PatchRow&a,const PatchRow&b){
        if(a.rank!=b.rank) return a.rank<b.rank;
        const auto ar=package::fold(a.e->virtual_path),br=package::fold(b.e->virtual_path);
        if(ar!=br) return ar<br;
        return package::fold(utf8(fs::absolute(a.e->bound_path)))<package::fold(utf8(fs::absolute(b.e->bound_path)));
    });
    std::string out="EDF6ML_SCOPED_PATCH_SOURCES_V3\n#path_hex\tdisplay_hex\towner_hex\tphysical_slots_csv\tsha256\n";
    for(const auto&r:rows){auto it=slotsByBundle.find(package::fold(r.p->mission_bundle_id));
        if(it==slotsByBundle.end()||it->second.empty())throw std::runtime_error("embedded patch owner missing canonical allocation: "+r.p->mission_bundle_id);
        std::string slots;for(int slot:it->second){if(!slots.empty())slots+=',';slots+=std::to_string(slot);}
        out+=hex(utf8(fs::absolute(r.e->bound_path)))+"\t"+hex(r.e->virtual_path)+"\t"+hex(package::fold(r.p->mission_bundle_id))+"\t"+slots+"\t"+r.e->sha256+"\n";
    }
    out+="EOF\n";return {std::move(out),rows.size()};
}
inline std::string resource_map(const std::vector<plan::Route>&routes,const std::vector<plan::Generated>&generated,const fs::path&mods){std::vector<std::pair<std::string,std::string>> rows;rows.reserve(routes.size()+generated.size());for(const auto&r:routes)rows.emplace_back(r.logical,utf8(fs::absolute(r.source)));for(const auto&g:generated)rows.emplace_back(g.logical,utf8(fs::absolute(mods/".edf6ml"/"shadow"/fs::path(g.logical))));std::sort(rows.begin(),rows.end(),[](const auto&a,const auto&b){return package::fold(a.first)<package::fold(b.first);});for(std::size_t i=1;i<rows.size();++i)if(package::fold(rows[i-1].first)==package::fold(rows[i].first))throw std::runtime_error("duplicate final resource route: "+rows[i].first);std::string o="EDF6ML_RESOURCE_MAP_V1\n";for(const auto&[logical,target]:rows)o+=hex(logical)+"\t"+hex(target)+"\n";o+="EOF\n";return o;}

// Read back by the runtime for the log; also shows which list key each custom image was given.
inline std::string mission_thumbnail_report(const std::vector<missionbundle::ThumbnailClaim>&claims){std::string o="EDF6ML_MISSION_THUMBNAILS_V1\n#owner\tlist_key\tentry\tsha256\n";for(const auto&c:claims)o+=c.owner+"\t"+c.key+"\t"+c.entry+"\t"+c.sha256+"\n";return o+"EOF\n";}

// Only reuse the base-game/loose layer. Package-provided and merged RABs
// always pass through the provider plan, including changes to their precedence.
struct ThumbnailCache {
    publish::Transaction& tx;
    std::function<std::string(std::string_view)> baselineToken;
    std::map<std::string,std::string> pending;
    std::size_t hits{};

    bool restore(const std::string&logical,const std::string&claimsDigest){
        const auto key=package::sha_bytes("EDF6ML_THUMBNAIL_CACHE_V1\n"+logical+"\n"+
                                          baselineToken(logical)+"\n"+claimsDigest);
        const auto marker=logical+".cache-v1";
        const auto live=tx.live/logical,meta=tx.live/marker,dest=tx.path(logical);
        pending[logical]=key;
        if(!fs::is_regular_file(meta)||!fs::is_regular_file(live)||
           missionbundle::linkish(tx.live)||missionbundle::linkish(live.parent_path())||
           missionbundle::linkish(meta)||missionbundle::linkish(live)||fs::file_size(meta)!=130)return false;
        const auto record=read_text(meta);
        if(!record.starts_with(key+"\n"))return false;
        fs::create_directories(dest.parent_path());
        publish::stage_immutable(live,dest);
        if(record!=key+"\n"+snapshot::file_sha(dest)+"\n"){
            fs::remove(dest);
            return false;
        }
        publish::write_file(tx.path(marker),record);
        pending.erase(logical);
        ++hits;
        return true;
    }
    void record_generated(const std::string&logical){
        if(auto it=pending.find(logical);it!=pending.end())
            publish::write_file(tx.path(logical+".cache-v1"),it->second+"\n"+snapshot::file_sha(tx.path(logical))+"\n");
    }
};
// Adds MissionBundle thumbnail entries on top of whatever the provider plan chose for the base
// mission-list IMAGE.RAB files (vanilla, a loose replacement, or a merged RAB), so other mods'
// changes to those archives are kept. The result is always published as a generated resource.
template<class Reader>inline void apply_picture_claims(plan::Result&planned,const std::vector<std::string>&archives,const std::string&provider,const std::vector<missionbundle::ThumbnailClaim>&claims,const Reader&baselineReader,ThumbnailCache*cache){
    const auto claimsDigest=cache?package::sha_bytes(mission_thumbnail_report(claims)):std::string{};
    for(const auto&logical:archives){
        const auto key=package::fold(logical);
        std::vector<std::uint8_t> base;std::vector<std::string> providers;bool found=false;
        for(auto it=planned.generated.begin();it!=planned.generated.end();++it)if(package::fold(it->logical)==key){base=it->bytes;providers=it->providers;planned.generated.erase(it);found=true;break;}
        if(!found)for(auto it=planned.routes.begin();it!=planned.routes.end();++it)if(package::fold(it->logical)==key){base=read_file_bytes(it->source);providers.push_back(it->provider);planned.routes.erase(it);found=true;break;}
        if(!found&&cache&&cache->restore(logical,claimsDigest)){
            // The final map points at the published path, never at the temporary stage.
            planned.routes.push_back({logical,cache->tx.live/logical,provider,{}});
            continue;
        }
        if(!found)base=baselineReader(logical);
        providers.push_back(provider);
        planned.generated.push_back({logical,missionbundle::add_thumbnail_entries(base,claims,logical),std::move(providers),0,false});
    }
    std::sort(planned.generated.begin(),planned.generated.end(),[](const auto&a,const auto&b){return package::fold(a.logical)<package::fold(b.logical);});
}
template<class Reader>inline void apply_mission_thumbnails(plan::Result&planned,const std::vector<missionbundle::ThumbnailClaim>&claims,const Reader&baselineReader,ThumbnailCache*cache=nullptr){
    apply_picture_claims(planned,{"MISSION/MISSIONLIST.OFFLINE.IMAGE.RAB","MISSION/MISSIONLIST.ONLINE.IMAGE.RAB"},"edf6ml.mission-thumbnails",claims,baselineReader,cache);
}
struct Output{usn::Stats source_hashes{};bool fast_path=false;std::string generation;std::size_t routes=0,generated=0,modules=0,patches=0,mml=0,hakken_weapons=0,mission_packs=0,metadata_hits=0,metadata_misses=0,thumbnail_hits=0,semantic_cache_hits=0,semantic_cache_misses=0;};

inline Output prepare(const fs::path&gameRoot,const ProgressFn&cb={}){
    auto game=fs::absolute(gameRoot),mods=game/"Mods";if(!fs::is_directory(game))throw std::runtime_error("game root is not a directory");fs::create_directories(mods/".edf6ml"/"state");hakken::validate_runtime_ownership(mods);
    progress(cb,coreapi::Stage::FastCheck,0,1,L"Checking mod source freshness");recover_prepared_publish(mods);sharedasset::validate_refs_quick(mods);
    usn::Index changes(mods);
    std::string why;const bool fastFresh=fast_fresh(game,mods,&why,&changes);record_fast_check(mods,fastFresh,why);if(fastFresh){changes.finish();progress(cb,coreapi::Stage::Done,1,1,L"Mods unchanged");Output o;o.source_hashes=changes.stats();o.fast_path=true;o.generation=read_text(mods/".edf6ml"/"shadow"/"GENERATION_COMPLETE_V1");while(!o.generation.empty()&&(o.generation.back()=='\r'||o.generation.back()=='\n'))o.generation.pop_back();return o;}
    const bool deferSharedMigration=fs::is_regular_file(mods/".edf6ml"/"state"/"QUALIFICATION_NO_SHARED_ASSET_MIGRATION");
    progress(cb,coreapi::Stage::Scan,0,4,L"Scanning packages and MissionBundles");
    auto sourceStart=snapshot::collect(mods,&changes);
    auto bundles=missionbundle::discover(mods);
    if(!deferSharedMigration){
        progress(cb,coreapi::Stage::Scan,1,4,L"Reconciling shared MissionBundle assets");
        const snapshot::FileIndex initial(mods,sourceStart);
        const auto stats=sharedasset::reconcile(mods,bundles,&initial,&changes);
        // Only a migration changes the physical layout. Never lend pre-migration
        // hashes to packages or mission identities after moving any input.
        if(stats.promoted_files||stats.restored_files||stats.manifest_changed){
            sourceStart=snapshot::collect(mods,&changes);
            bundles=missionbundle::discover(mods);
        }
    }
    for(const auto&rel:sharedasset::live_object_paths(mods))snapshot::append_path(sourceStart,mods,rel,&changes);
    const snapshot::FileIndex hashes(mods,sourceStart);
    auto catalog=package::discover(mods,&hashes);
    progress(cb,coreapi::Stage::Scan,2,4,L"Preparing MissionBundles");
    publish::Transaction tx(mods);
    auto mission=missionbundle::prepare(mods,tx,&hashes,std::move(bundles));
    std::optional<vanilla::PresenceIndex> vanillaPresence;auto scopePlan=build_embedded_scope_plan(catalog,[&](std::string_view logical){if(!loose_baseline_path(mods,logical).empty())return std::string("loose-baseline");if(!vanillaPresence)vanillaPresence.emplace(game);return vanillaPresence->contains(logical)?std::string("vanilla-baseline"):std::string{};});scope_embedded_package_resources(catalog,scopePlan.scoped,mission,tx);publish::write_file(tx.path("EMBEDDED_RESOURCE_SCOPE_V1.tsv"),scopePlan.report);auto scopedPatchPlan=scoped_patch_sources_v3(catalog,mission);const auto scopedPatchPlanSha=package::sha_bytes(scopedPatchPlan.text);auto packageState=package::set_state_object(catalog);auto modSet=build_mod_set(catalog,mission,scopePlan.fingerprint,scopedPatchPlanSha);const auto modSetJson=json::canonical(modSet)+"\n";const auto packageStateJson=json::canonical(packageState)+"\n";const auto modSetSha=modSet.string_or("mod_set_sha256");for(const auto&rel:mission.dependency_paths)snapshot::append_path(sourceStart,mods,rel,&changes);sourceStart=snapshot::normalize(std::move(sourceStart));
    if(mission.metadata_hits||mission.metadata_misses)
        progress(cb,coreapi::Stage::Scan,3,4,L"Mission list cache: "+std::to_wstring(mission.metadata_hits)+
                 L" reused, "+std::to_wstring(mission.metadata_misses)+L" rebuilt");
    progress(cb,coreapi::Stage::Plan,2,4,L"Planning resource providers");
    // Baseline logical paths are Windows/case-insensitive identities. Keep exactly one
    // representative spelling per folded key so mixed-case provider declarations do
    // not create duplicate SOURCE_SNAPSHOT rows for the same logical resource.
    std::map<std::string,std::string> baselineConsulted;
    std::map<std::string,std::string> baselineObserved;
    auto rememberBaseline=[&](std::string logical,std::string token){
        logical=package::safe_rel(std::move(logical));const auto key=package::fold(logical);
        const auto canonical=remember_baseline_path(baselineConsulted,logical);
        auto[it,ok]=baselineObserved.emplace(key,token);if(!ok&&it->second!=token)throw std::runtime_error("legacy/vanilla baseline changed during prepare: "+canonical);
        return it->second;
    };
    auto baselineToken=[&](std::string_view logical){
        const auto rel=package::safe_rel(std::string(logical));const auto loose=loose_baseline_path(mods,rel);
        if(!loose.empty())return rememberBaseline(rel,"LOOSE:"+package::sha_file(loose));
        return rememberBaseline(rel,"VANILLA:"+vanilla::key_for(game,rel));
    };
    auto baselineReader=[&](std::string_view logical){
        const auto rel=package::safe_rel(std::string(logical));const auto loose=loose_baseline_path(mods,rel);
        if(!loose.empty()){
            auto b=read_file_bytes(loose);
            rememberBaseline(rel,"LOOSE:"+package::hex(mppp::sha256tiny::bytes(b.data(),b.size())));
            return b;
        }
        auto b=vanilla::read_cached(game,mods,rel);
        rememberBaseline(rel,"VANILLA:"+vanilla::key_for(game,rel));
        return b;
    };
    auto canonicalVanillaReader=[&](std::string_view logical){const auto rel=package::safe_rel(std::string(logical));return vanilla::read_cached(game,mods,rel);};
    auto composedCatalog=catalog;std::string composedFingerprint=catalog.set_fingerprint;
    auto hakkenBase=hakken::build_base_patches(mods,baselineReader,hakken::discover_modes(mods));if(hakkenBase.active){composedCatalog.active.push_back(hakkenBase.synthetic);composedCatalog.packages.push_back(hakkenBase.synthetic);composedFingerprint=package::sha_bytes(composedFingerprint+"\nHAKKEN_BASE="+hakkenBase.synthetic.fingerprint);}
    if(!mission.semantic_overlays.empty()){
        package::Package dp;dp.id="edf6ml.mission-display";dp.name="EDF6ML MissionBundle Display Overlay";dp.version=mission.generation;dp.source_kind="synthetic-mission-display";dp.schema=std::string(package::kV3);dp.order=900;dp.enabled=true;dp.strict_conflicts=false;
        std::string fp="EDF6ML_MISSION_DISPLAY_OVERLAY_V1\n"+mission.generation+"\n";
        for(const auto&o:mission.semantic_overlays){dp.entries.push_back({o.target,"semantic_sgo_patch",o.path,o.sha256,"semantic"});fp+=package::fold(o.target)+"\t"+o.sha256+"\n";}
        dp.fingerprint=package::sha_bytes(fp);composedCatalog.active.push_back(dp);composedCatalog.packages.push_back(dp);composedFingerprint=package::sha_bytes(composedFingerprint+"\nMISSION_DISPLAY="+dp.fingerprint);
    }
    auto mmlBuild=mml::build(catalog,mods,baselineReader);if(mmlBuild.active){composedCatalog.active.push_back(mmlBuild.synthetic);composedCatalog.packages.push_back(mmlBuild.synthetic);composedFingerprint=package::sha_bytes(composedFingerprint+"\nMML="+mmlBuild.synthetic.fingerprint);}
    auto hakkenWeapons=hakken::build_weapons(mods,baselineReader);if(hakkenWeapons.active){composedCatalog.active.push_back(hakkenWeapons.synthetic);composedCatalog.packages.push_back(hakkenWeapons.synthetic);composedFingerprint=package::sha_bytes(composedFingerprint+"\nHAKKEN_EWC="+hakkenWeapons.synthetic.fingerprint);}
    composedCatalog.set_fingerprint=composedFingerprint;
    plan::Hooks planHooks;planHooks.vanilla=baselineReader;planHooks.vanilla_token=baselineToken;planHooks.canonical_vanilla=canonicalVanillaReader;planHooks.progress=cb;planHooks.mission_scoped=&scopePlan.scoped;planHooks.weapon_guard_requested=!loose_baseline_path(mods,weaponindex::kTableLogical).empty();for(auto locale:weaponindex::kLocales)if(!loose_baseline_path(mods,weaponindex::text_logical(locale)).empty())planHooks.weapon_guard_requested=true;auto planned=plan::build(composedCatalog,mods,planHooks);
    ThumbnailCache thumbnailCache{tx,baselineToken,{}};
    if(!mission.thumbnails.empty())apply_mission_thumbnails(planned,mission.thumbnails,baselineReader,&thumbnailCache);
    for(const auto&[key,rel]:baselineConsulted){
        (void)key;snapshot::append_path(sourceStart,mods,rel,&changes);
    }
    sourceStart=snapshot::normalize(std::move(sourceStart));
    progress(cb,coreapi::Stage::Encode,3,4,L"Writing generated resources");for(const auto&g:planned.generated){
        // A provider cannot overwrite an existing stage file through an immutable link.
        const auto dest=tx.path(g.logical);
        if(fs::exists(dest))throw std::runtime_error("generated resource collides with staged file: "+g.logical);
        publish::write_file(dest,g.bytes);
        thumbnailCache.record_generated(g.logical);
    }
    auto modulePlan=module_plan(composedCatalog,&mission);auto patchPlan=patch_sources(composedCatalog);publish::write_file(tx.path("EMBEDDED_EXECUTION_SCOPE_V1.tsv"),embeddedscope::report(composedCatalog));publish::write_file(tx.path("RESOURCE_MAP.tsv"),resource_map(planned.routes,planned.generated,mods));publish::write_file(tx.path("MODULE_PLAN.txt"),modulePlan.text);publish::write_file(tx.path("MUSIC_BANKS_V1.tsv"),music_bank_plan(mission).text);publish::write_file(tx.path("VOICE_CAPTIONS_V1.tsv"),voice_caption_plan(mission).text);publish::write_file(tx.path("PATCH_SOURCES_V1.tsv"),patchPlan.text);publish::write_file(tx.path("PATCH_SCOPED_SOURCES_V3.tsv"),scopedPatchPlan.text);publish::write_file(tx.path("MISSION_THUMBNAILS_V1.tsv"),mission_thumbnail_report(mission.thumbnails));publish::write_file(tx.path("SESSION_CONTENT_V1.tsv"),session_content_tsv(mission));publish::write_file(tx.path("SOURCE_BRIDGE_V1.tsv"),sourcebridge::report(mods,mission));publish::write_file(tx.path("MISSION_SLOT_REGISTRY_NEXT.json"),mission.registry_json);if(!planned.weapon_registry_json.empty())publish::write_file(tx.path("WEAPON_INDEX_REGISTRY_NEXT.json"),planned.weapon_registry_json);publish::write_file(tx.path("PACKAGE_SET_STATE_NEXT.json"),packageStateJson);publish::write_file(tx.path("MOD_SET_STATE_NEXT.json"),modSetJson);publish::write_file(tx.path("MOD_SET.json"),modSetJson);publish::write_file(tx.path("MOD_SET_FINGERPRINT.txt"),modSetSha+"\n");publish::write_file(tx.path("CORE_GENERATION_SCHEMA"),std::string(kGenerationSchema)+"\n");const auto vanillaArchiveIdentity=vanilla::archive_identity(game);publish::write_file(tx.path("VANILLA_ARCHIVE_IDENTITY.txt"),vanillaArchiveIdentity+"\n");
    changes.begin_final_scan();
    auto sourceEnd=snapshot::collect(mods,&changes);
    for(const auto&rel:sharedasset::live_object_paths(mods))snapshot::append_path(sourceEnd,mods,rel,&changes);
    for(const auto&rel:mission.dependency_paths){
        snapshot::append_path(sourceEnd,mods,rel,&changes);
    }
    for(const auto&[key,rel]:baselineConsulted){
        (void)key;snapshot::append_path(sourceEnd,mods,rel,&changes);
    }
    sourceEnd=snapshot::normalize(std::move(sourceEnd));
    for(const auto&[key,observed]:baselineObserved){
        auto pathIt=baselineConsulted.find(key);if(pathIt==baselineConsulted.end())throw std::runtime_error("baseline observation lost");
        const auto&logical=pathIt->second;
        const auto loose=loose_baseline_path(mods,logical);
        const auto current=!loose.empty()?"LOOSE:"+package::sha_file(loose):"VANILLA:"+vanilla::key_for(game,logical);
        if(current!=observed)throw std::runtime_error("legacy/vanilla baseline changed while preparing: "+logical);
    }
    auto snapStart=snapshot::encode(sourceStart),snapEnd=snapshot::encode(sourceEnd);if(snapStart!=snapEnd)throw std::runtime_error("mod sources changed while preparing; retry launch");publish::write_file(tx.path("SOURCE_SNAPSHOT.tsv"),snapEnd);
    const auto weaponRegistrySha=planned.weapon_registry_json.empty()?std::string("NONE"):package::sha_bytes(planned.weapon_registry_json);std::string genInput=std::string(kGenerationSchema)+"\n"+modSetSha+"\n"+scopedPatchPlanSha+"\n"+composedCatalog.set_fingerprint+"\n"+mission.generation+"\n"+scopePlan.fingerprint+"\n"+weaponRegistrySha+"\n"+vanillaArchiveIdentity+"\n"+snapEnd;auto generation=package::sha_bytes(genInput).substr(0,32);const auto allocatorMapSha=package::sha_bytes(mission.active_map);std::string execBinding="EDF6ML_EXEC_SCOPE_BINDING_V1\n#generation\t"+generation+"\n#mod_set_sha256\t"+modSetSha+"\n#plan_sha256\t"+scopedPatchPlanSha+"\n#allocator_map_sha256\t"+allocatorMapSha+"\nEOF\n";publish::write_file(tx.path("EXEC_SCOPE_BINDING_V1.tsv"),execBinding);
    const auto stateBinding=prepared_state_binding(tx.stage,generation);
    if(stateBinding.empty())throw std::runtime_error("staged generation pending-state metadata missing");
    publish::write_file(tx.path(kPreparedStateBinding),stateBinding);
    progress(cb,coreapi::Stage::Publish,0,1,L"Publishing prepared generation");
    tx.commit(generation,package::sha_bytes(stateBinding));
    recover_prepared_publish(mods);
    changes.finish();
    progress(cb,coreapi::Stage::Done,1,1,L"Preparation complete");Output o;o.source_hashes=changes.stats();o.generation=generation;o.routes=planned.routes.size()-thumbnailCache.hits;o.generated=planned.generated.size()+thumbnailCache.hits;o.thumbnail_hits=thumbnailCache.hits;o.modules=modulePlan.count;o.patches=patchPlan.count;o.mml=mmlBuild.source_count;o.hakken_weapons=hakkenWeapons.gun_count;o.mission_packs=mission.allocations.size()+mission.legacy_loose.size()+mission.hakken_loose;o.metadata_hits=mission.metadata_hits;o.metadata_misses=mission.metadata_misses;o.semantic_cache_hits=planned.semantic_cache_hits;o.semantic_cache_misses=planned.semantic_cache_misses;return o;
}
}
