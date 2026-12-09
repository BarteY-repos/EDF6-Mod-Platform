#pragma once
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include "edf6ml/core_api.hpp"
#include "edf6ml/native_atomic_file.hpp"
#include "edf6ml/native_codec.hpp"
#include "edf6ml/native_conflict.hpp"
#include "edf6ml/native_package.hpp"
#include "edf6ml/native_rab.hpp"
#include "edf6ml/native_semantic_merge.hpp"
#include "edf6ml/native_semantic_patch.hpp"
#include "edf6ml/native_weapon_index.hpp"

namespace edf6ml::core::plan {
namespace fs=std::filesystem;
inline constexpr std::string_view kComposeCacheSchema="EDF6ML_COMPOSED_RESOURCE_CACHE_V9";
using VanillaReader=std::function<std::vector<std::uint8_t>(std::string_view)>;
using VanillaToken=std::function<std::string(std::string_view)>;
using ProgressFn=std::function<void(coreapi::Stage,std::uint32_t,std::uint32_t,std::wstring_view)>;

using ScopedResourceSet=std::set<std::string>;
struct Hooks {
    VanillaReader vanilla;
    VanillaToken vanilla_token;
    VanillaReader canonical_vanilla;
    ProgressFn progress;
    const ScopedResourceSet* mission_scoped=nullptr;
    bool weapon_guard_requested=false;
};
struct Route{std::string logical;fs::path source;std::string provider;std::string source_sha256;};
struct Generated{std::string logical;std::vector<std::uint8_t> bytes;std::vector<std::string>providers;std::size_t conflicts{};bool cache_hit{};};
struct Result{std::vector<Route>routes;std::vector<Generated>generated;std::vector<package::Entry>modules,patches,mml;std::string package_fingerprint,weapon_registry_json;std::size_t semantic_cache_hits{};std::size_t semantic_cache_misses{};};

inline std::vector<std::uint8_t> read_bytes(const fs::path&p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("cannot read provider: "+p.string());return {std::istreambuf_iterator<char>(f),{}};}
inline std::string read_text(const fs::path&p){std::ifstream f(p,std::ios::binary);if(!f)return {};return std::string((std::istreambuf_iterator<char>(f)),{});}
inline std::string bytes_sha(const std::vector<std::uint8_t>&b){return package::hex(mppp::sha256tiny::bytes(b.data(),b.size()));}
inline std::vector<std::uint8_t> read_entry_bytes(const package::Entry&e){auto b=read_bytes(e.bound_path);const auto got=bytes_sha(b);if(got!=e.sha256)throw std::runtime_error("provider changed after discovery: "+e.virtual_path+" expected="+e.sha256+" got="+got);return b;}
inline json::Value read_entry_json(const package::Entry&e){auto b=read_entry_bytes(e);std::string s(b.begin(),b.end());if(s.size()>=3&&(unsigned char)s[0]==0xef&&(unsigned char)s[1]==0xbb&&(unsigned char)s[2]==0xbf)s.erase(0,3);return json::parse(s);}
inline bool semantic_name(std::string_view p){return package::suffix_ci(p,".sgo")||package::suffix_ci(p,".dsgo")||package::suffix_ci(p,"_sgo");}
inline bool rab_name(std::string_view p){return package::suffix_ci(p,".rab")||package::suffix_ci(p,".mrab");}
inline void progress(const Hooks&h,coreapi::Stage st,std::uint32_t cur,std::uint32_t total,std::wstring_view msg){if(h.progress)h.progress(st,cur,total,msg);}
inline void write_atomic(const fs::path&p,const std::vector<std::uint8_t>&b){atomicfile::write(p,b);}
inline void write_atomic_text(const fs::path&p,std::string_view s){std::vector<std::uint8_t>b(s.begin(),s.end());write_atomic(p,b);}

namespace detail {
struct Claim{const package::Package*p;const package::Entry*e;};
inline std::string compose_key(std::string_view logical,const std::vector<Claim>&claims,const fs::path&mods,const Hooks&hooks){
    if(!hooks.vanilla_token)return {};
    std::string s(kComposeCacheSchema);s+='\n';s+=package::fold(std::string(logical));s+='\n';s+="BASELINE\t"+hooks.vanilla_token(logical)+"\n";
    const auto resolutions=read_text(conflict::state_path(mods));s+="RESOLUTIONS\t"+package::sha_bytes(resolutions)+"\n";
    for(const auto&c:claims){s+=std::to_string(c.p->order);s+='\t';s+=c.p->id;s+='\t';s+=c.e->kind;s+='\t';s+=package::fold(c.e->virtual_path);s+='\t';s+=c.e->sha256;s+='\n';}
    return package::sha_bytes(s);
}
inline fs::path cache_base(const fs::path&mods,std::string_view key){return mods/".edf6ml"/"cache"/"composed-v2"/std::string(key);}
inline std::optional<Generated> load_cache(const fs::path&mods,std::string_view key,std::string_view logical,const std::vector<std::string>&providers){
    if(key.empty()) return std::nullopt;
    const auto base=cache_base(mods,key);
    auto meta=base;meta+=L".json";
    auto binp=base;binp+=L".bin";
    if(!fs::is_regular_file(meta)||!fs::is_regular_file(binp)) return std::nullopt;
    try{
        auto m=json::parse(read_text(meta));if(!m.is_object()||m.string_or("format")!=kComposeCacheSchema||m.string_or("key")!=key||package::fold(m.string_or("logical"))!=package::fold(std::string(logical)))return std::nullopt;
        auto b=read_bytes(binp);if(bytes_sha(b)!=m.string_or("output_sha256"))return std::nullopt;std::size_t conflicts=0;if(auto*q=m.get("conflicts")){if(!q->is_num())return std::nullopt;auto n=q->num();if(!std::isfinite(n)||std::trunc(n)!=n||n<0||n>double(std::numeric_limits<std::uint32_t>::max()))return std::nullopt;conflicts=static_cast<std::size_t>(n);}return Generated{std::string(logical),std::move(b),providers,conflicts,true};
    }catch(...){return std::nullopt;}
}
inline void save_cache(const fs::path&mods,std::string_view key,const Generated&g){
    if(key.empty()) return;
    const auto base=cache_base(mods,key);
    auto bin=base;bin+=L".bin";
    auto meta=base;meta+=L".json";
    write_atomic(bin,g.bytes);
    json::Object m;m["format"]=std::string(kComposeCacheSchema);m["key"]=std::string(key);m["logical"]=g.logical;m["output_sha256"]=bytes_sha(g.bytes);m["conflicts"]=double(g.conflicts);json::Array p;for(const auto&x:g.providers)p.emplace_back(x);m["providers"]=std::move(p);write_atomic_text(meta,json::canonical(json::Value(std::move(m)))+"\n");
}
}

inline std::string resource_claim_key(const package::Package&p,const package::Entry&e){return package::fold(p.id)+"\t"+package::fold(e.virtual_path);}
inline bool mission_scoped_embedded_resource(const package::Package&p,const package::Entry&e,const ScopedResourceSet*scoped){
    return scoped&&e.kind=="resource"&&!p.mission_bundle_id.empty()&&scoped->count(resource_claim_key(p,e));
}
inline std::string scoped_resource_fingerprint(const ScopedResourceSet*scoped){
    if(!scoped)return "NONE";
    std::string s="EDF6ML_SCOPED_RESOURCE_SET_V1\n";
    for(const auto&claim:*scoped){s+=claim;s+='\n';}
    return package::sha_bytes(s);
}


inline bool weapon_text_logical(std::string_view logical){
    auto f=package::fold(std::string(logical));
    return f.rfind("weapon/weapontext.",0)==0;
}
inline const package::Entry* provider_entry_for(const package::Package& p,std::string_view logical){
    const auto key=package::fold(std::string(logical));const package::Entry*hit=nullptr;
    for(const auto&e:p.entries)if((e.kind=="resource"||e.kind=="semantic_sgo_patch")&&package::fold(e.virtual_path)==key){
        if(hit)throw std::runtime_error("provider has multiple semantic claims for one logical resource: "+p.id+" / "+std::string(logical));
        hit=&e;
    }
    return hit;
}
inline json::Value provider_semantic_variant(const package::Package&p,const package::Entry&e,const codec::Semantic&base,std::string_view logical){
    if(e.kind=="semantic_sgo_patch")return semantic_patch::apply(base.value,read_entry_json(e),logical);
    auto d=codec::decode(read_entry_bytes(e));if(d.kind!=base.kind)throw std::runtime_error("semantic provider codec mismatch: "+std::string(logical)+" / "+p.id);return std::move(d.value);
}
inline json::Value weapon_text_wrapper(std::string id,const json::Value&row){json::Object o;o["weapon_id"]=std::move(id);o["row"]=row;return json::Value(std::move(o));}
inline std::string weapon_text_cache_key(std::string baseKey,const package::Catalog&cat,const Hooks&hooks){
    if(baseKey.empty()||!hooks.vanilla_token)return {};
    std::string s=std::move(baseKey);
    s+="\nCATALOG\t"+cat.set_fingerprint;
    s+="\nTABLE\t"+hooks.vanilla_token(weaponindex::kTableLogical);
    for(auto loc:weaponindex::kLocales){
        auto logical=weaponindex::text_logical(loc);
        s+="\n"+logical+"\t"+hooks.vanilla_token(logical);
    }
    s+="\nSCOPE\t"+scoped_resource_fingerprint(hooks.mission_scoped);
    return package::sha_bytes(s);
}
inline std::optional<json::Value> fallback_weapon_text_row(const package::Catalog&cat,const Hooks&hooks,const codec::Semantic&baseTable,const codec::Semantic&finalTable,std::string_view weaponId,std::string_view targetLogical){
    const auto finalIds=weaponindex::table_ids(finalTable.value,"effective WEAPONTABLE fallback map");const auto&finalRows=weaponindex::root_array(finalTable.value,"table","effective WEAPONTABLE fallback map");auto fit=std::find(finalIds.begin(),finalIds.end(),weaponId);if(fit==finalIds.end())return std::nullopt;const auto fidx=std::size_t(fit-finalIds.begin());const auto finalRow=json::canonical(finalRows[fidx]);
    std::vector<std::string> fallbacks;fallbacks.emplace_back(targetLogical);auto add=[&](std::string logical){if(std::find(fallbacks.begin(),fallbacks.end(),logical)==fallbacks.end())fallbacks.push_back(std::move(logical));};add(weaponindex::text_logical("EN"));for(auto loc:weaponindex::kLocales)add(weaponindex::text_logical(loc));
    std::optional<json::Value> chosen;std::string chosenCanonical;
    for(const auto&p:cat.active){const auto*te=provider_entry_for(p,weaponindex::kTableLogical);if(!te||mission_scoped_embedded_resource(p,*te,hooks.mission_scoped))continue;auto tv=provider_semantic_variant(p,*te,baseTable,weaponindex::kTableLogical);const auto ids=weaponindex::table_ids(tv,p.id+" WEAPONTABLE fallback identity map");auto it=std::find(ids.begin(),ids.end(),weaponId);if(it==ids.end())continue;const auto idx=std::size_t(it-ids.begin());const auto&tableRows=weaponindex::root_array(tv,"table",p.id+" WEAPONTABLE fallback identity map");if(json::canonical(tableRows[idx])!=finalRow)continue;
        for(const auto&fallbackLogical:fallbacks){const auto*xe=provider_entry_for(p,fallbackLogical);if(!xe||mission_scoped_embedded_resource(p,*xe,hooks.mission_scoped))continue;auto baseText=codec::decode(hooks.vanilla(fallbackLogical));auto xv=provider_semantic_variant(p,*xe,baseText,fallbackLogical);const auto&textRows=weaponindex::root_array(xv,"text_table",p.id+" "+fallbackLogical+" fallback");if(textRows.size()!=ids.size())throw std::runtime_error("cannot safely compose "+std::string(targetLogical)+" for provider "+p.id+": fallback WEAPONTEXT/WEAPONTABLE counts are not index-aligned");const auto canon=json::canonical(textRows[idx]);if(!chosen){chosen=textRows[idx];chosenCanonical=canon;}else if(chosenCanonical!=canon)throw std::runtime_error("cannot safely compose "+std::string(targetLogical)+": ambiguous fallback text for effective weapon identity "+std::string(weaponId));break;}
    }
    return chosen;
}
inline json::Value merge_weapon_text_by_table_identity(const codec::Semantic&baseText,const std::vector<detail::Claim>&claims,
                                                       const package::Catalog&cat,const Hooks&hooks,std::string_view logical,semantic_merge::Context&ctx,semantic_merge::Resolver resolver,
                                                       const codec::Semantic&finalTable){
    const auto finalTableIds=weaponindex::table_ids(finalTable.value,"pre-stabilized effective WEAPONTABLE");
    auto baseTable=codec::decode(hooks.vanilla(weaponindex::kTableLogical));
    const auto baseIds=weaponindex::table_ids(baseTable.value,"effective baseline WEAPONTABLE for "+std::string(logical));
    const auto&baseRows=weaponindex::root_array(baseText.value,"text_table","effective baseline "+std::string(logical));
    if(baseRows.size()!=baseIds.size())throw std::runtime_error("cannot safely compose "+std::string(logical)+": effective baseline WEAPONTEXT/WEAPONTABLE counts are not index-aligned");
    json::Array wrappedBase;wrappedBase.reserve(baseRows.size());for(std::size_t i=0;i<baseRows.size();++i)wrappedBase.push_back(weapon_text_wrapper(baseIds[i],baseRows[i]));
    std::vector<json::Array> wrappedVars;wrappedVars.reserve(claims.size());
    for(const auto&c:claims){
        auto textVariant=provider_semantic_variant(*c.p,*c.e,baseText,logical);const auto&rows=weaponindex::root_array(textVariant,"text_table",c.p->id+" "+std::string(logical));
        std::vector<std::string> ids=baseIds;
        if(const auto*te=provider_entry_for(*c.p,weaponindex::kTableLogical)){
            auto tableVariant=provider_semantic_variant(*c.p,*te,baseTable,weaponindex::kTableLogical);ids=weaponindex::table_ids(tableVariant,c.p->id+" WEAPONTABLE identity map");
        }
        if(rows.size()!=ids.size())throw std::runtime_error("cannot safely compose "+std::string(logical)+" for provider "+c.p->id+": provider WEAPONTEXT/WEAPONTABLE counts are not index-aligned");
        json::Array w;w.reserve(rows.size());for(std::size_t i=0;i<rows.size();++i)w.push_back(weapon_text_wrapper(ids[i],rows[i]));wrappedVars.push_back(std::move(w));
    }
    ctx.providers.clear();for(const auto&c:claims)ctx.providers.push_back(c.p->id);ctx.schema_id="weapon-text-by-weapontable:"+std::string(logical);ctx.resolver=std::move(resolver);
    std::vector<semantic_merge::Candidate> cv;cv.reserve(wrappedVars.size());for(const auto&w:wrappedVars)cv.push_back(semantic_merge::present(json::Value(w)));
    auto merged=semantic_merge::merge_list(wrappedBase,cv,"/weapon_text_by_table_identity",ctx);if(!merged.is_array())throw std::runtime_error("internal weapon text keyed merge did not return list");
    std::map<std::string,json::Value> rowsById;for(const auto&w:merged.array()){
        if(!w.is_object())throw std::runtime_error("internal weapon text wrapper is not object");
        auto id=w.string_or("weapon_id");auto*r=w.get("row");
        if(id.empty()||!r||!rowsById.emplace(id,*r).second)throw std::runtime_error("internal weapon text wrapper identity failure");
    }
    json::Array ordered;ordered.reserve(finalTableIds.size());for(const auto&id:finalTableIds){auto it=rowsById.find(id);if(it!=rowsById.end()){ordered.push_back(it->second);continue;}auto fallback=fallback_weapon_text_row(cat,hooks,baseTable,finalTable,id,logical);if(!fallback)throw std::runtime_error("cannot safely compose "+std::string(logical)+": no text row or provider-local fallback for effective weapon identity "+id);ordered.push_back(std::move(*fallback));}
    json::Value out=baseText.value;auto&dst=const_cast<json::Array&>(weaponindex::root_array(out,"text_table","merged "+std::string(logical)));dst=std::move(ordered);return out;
}

inline Result build(const package::Catalog&cat,const fs::path&mods,const Hooks&hooks){
    if(!hooks.vanilla)throw std::runtime_error("provider planner requires vanilla reader");
    std::map<std::string,std::vector<detail::Claim>>groups;Result out;bool weaponTouched=false;out.package_fingerprint=cat.set_fingerprint;
    for(const auto&p:cat.active)for(const auto&e:p.entries){if(mission_scoped_embedded_resource(p,e,hooks.mission_scoped))continue;if(e.kind=="resource"||e.kind=="semantic_sgo_patch"){auto folded=package::fold(e.virtual_path);if(folded==package::fold(std::string(weaponindex::kTableLogical))||folded.rfind("weapon/weapontext.",0)==0)weaponTouched=true;groups[folded].push_back({&p,&e});}else if(e.kind=="legacy_plugin"||e.kind=="legacy_asi")out.modules.push_back(e);else if(e.kind=="legacy_patch")out.patches.push_back(e);else if(e.kind=="legacy_mml_config")out.mml.push_back(e);}
    std::uint32_t semanticIndex=0;std::uint32_t semanticTotal=0;for(const auto&[_,claims]:groups){bool needs=false;std::size_t full=0,sem=0;for(const auto&c:claims){if(c.e->kind=="semantic_sgo_patch")++sem;else ++full;}if(sem||full>1)needs=semantic_name(claims.front().e->virtual_path)||(!sem&&full>1&&rab_name(claims.front().e->virtual_path));if(needs)++semanticTotal;}
    for(auto&[key,claims]:groups){(void)key;std::vector<detail::Claim>full,sem;for(auto c:claims)(c.e->kind=="semantic_sgo_patch"?sem:full).push_back(c);auto logical=claims.front().e->virtual_path;
        if(sem.empty()&&full.size()==1&&!weapon_text_logical(logical)){out.routes.push_back({logical,full[0].e->bound_path,full[0].p->id,full[0].e->sha256});continue;}
        if(sem.empty()&&!full.empty()&&!weapon_text_logical(logical)){bool same=true;for(std::size_t i=1;i<full.size();++i)if(full[i].e->sha256!=full[0].e->sha256)same=false;if(same){auto c=full.back();out.routes.push_back({logical,c.e->bound_path,c.p->id,c.e->sha256});continue;}if(rab_name(logical)){
            ++semanticIndex;std::vector<std::string>providers;providers.reserve(full.size());for(const auto&c:full)providers.push_back(c.p->id);const auto cacheKey=detail::compose_key(logical,claims,mods,hooks);if(auto cached=detail::load_cache(mods,cacheKey,logical,providers)){++out.semantic_cache_hits;out.generated.push_back(std::move(*cached));continue;}++out.semantic_cache_misses;
            progress(hooks,coreapi::Stage::VanillaReference,semanticIndex,semanticTotal,L"Reading effective baseline RAB resource");const auto baseBytes=hooks.vanilla(logical);std::vector<std::pair<std::string,std::vector<std::uint8_t>>>rb;rb.reserve(full.size());for(const auto&c:full)rb.emplace_back(c.p->id,read_entry_bytes(*c.e));progress(hooks,coreapi::Stage::Merge,semanticIndex,semanticTotal,L"Merging RAB entries");auto merged=rab::merge(baseBytes,rb);const bool strict=std::any_of(full.begin(),full.end(),[](auto c){return c.p->strict_conflicts;});if(merged.conflicts||merged.issues){if(strict)throw std::runtime_error("strict RAB conflict/issue: "+logical);auto c=full.back();out.routes.push_back({logical,c.e->bound_path,c.p->id,c.e->sha256});continue;}Generated g{logical,std::move(merged.bytes),providers,0,false};detail::save_cache(mods,cacheKey,g);out.generated.push_back(std::move(g));continue;
        }if(!semantic_name(logical)){bool strict=std::any_of(full.begin(),full.end(),[](auto c){return c.p->strict_conflicts;});if(strict)throw std::runtime_error("strict opaque resource conflict: "+logical);auto c=full.back();out.routes.push_back({logical,c.e->bound_path,c.p->id,c.e->sha256});continue;}}
        if(!semantic_name(logical))throw std::runtime_error("semantic patch targets non semantic resource: "+logical);
        ++semanticIndex;std::vector<std::string>providers;providers.reserve(claims.size());for(const auto&c:claims)providers.push_back(c.p->id);
        auto cacheKey=detail::compose_key(logical,claims,mods,hooks);if(weapon_text_logical(logical))cacheKey=weapon_text_cache_key(std::move(cacheKey),cat,hooks);if(auto cached=detail::load_cache(mods,cacheKey,logical,providers)){++out.semantic_cache_hits;out.generated.push_back(std::move(*cached));continue;}++out.semantic_cache_misses;
        progress(hooks,coreapi::Stage::VanillaReference,semanticIndex,semanticTotal,L"Reading effective baseline semantic resource");auto baseBytes=hooks.vanilla(logical);
        progress(hooks,coreapi::Stage::Decode,semanticIndex,semanticTotal,L"Decoding semantic providers");auto base=codec::decode(baseBytes);std::vector<json::Value>variants;std::map<std::string,std::string>tokens;std::vector<std::string>order;variants.reserve(claims.size());order.reserve(claims.size());
        for(const auto&c:claims){if(c.e->kind=="semantic_sgo_patch"){auto patch=read_entry_json(*c.e);auto v=semantic_patch::apply(base.value,patch,logical);variants.push_back(std::move(v));}else{auto b=read_entry_bytes(*c.e);auto v=codec::decode(b);if(v.kind!=base.kind)throw std::runtime_error("semantic provider codec mismatch: "+logical+" / "+c.p->id);variants.push_back(std::move(v.value));}tokens[c.p->id]=c.e->sha256;order.push_back(c.p->id);}
        progress(hooks,coreapi::Stage::Merge,semanticIndex,semanticTotal,L"Merging semantic provider changes");conflict::Store store(conflict::state_path(mods),logical,tokens,order);semantic_merge::Context ctx;json::Value merged;
        if(weapon_text_logical(logical)){
            auto tableBytes=[&](){const auto key=package::fold(std::string(weaponindex::kTableLogical));for(const auto&g:out.generated)if(package::fold(g.logical)==key)return g.bytes;for(const auto&r:out.routes)if(package::fold(r.logical)==key){auto b=read_bytes(r.source);if(bytes_sha(b)!=r.source_sha256)throw std::runtime_error("provider changed after discovery: "+r.logical);return b;}return hooks.vanilla(weaponindex::kTableLogical);}();
            auto tableDoc=codec::decode(tableBytes);
            merged=merge_weapon_text_by_table_identity(base,claims,cat,hooks,logical,ctx,[&](const semantic_merge::Conflict&c){return store.resolve(c);},tableDoc);
        }else merged=semantic_merge::merge(base.value,variants,providers,logical,&ctx,[&](const semantic_merge::Conflict&c){return store.resolve(c);});
        const bool strict=std::any_of(claims.begin(),claims.end(),[](const auto&c){return c.p->strict_conflicts;});if(strict&&!ctx.conflicts.empty()){conflict::clear_pending(mods);throw std::runtime_error("strict semantic conflict: "+logical);}
        if(!store.pending().empty()){conflict::write_pending(mods,store.pending_document());throw std::runtime_error("unresolved semantic conflicts: "+logical);}conflict::clear_pending(mods);
        progress(hooks,coreapi::Stage::Encode,semanticIndex,semanticTotal,L"Encoding composed semantic resource");Generated g{logical,codec::encode(base.kind,merged),providers,ctx.conflicts.size(),false};detail::save_cache(mods,cacheKey,g);out.generated.push_back(std::move(g));
    }
    auto effective_bytes=[&](std::string_view logical){const auto key=package::fold(std::string(logical));for(const auto&g:out.generated)if(package::fold(g.logical)==key)return g.bytes;for(const auto&r:out.routes)if(package::fold(r.logical)==key){auto b=read_bytes(r.source);if(bytes_sha(b)!=r.source_sha256)throw std::runtime_error("provider changed after discovery: "+r.logical);return b;}return hooks.vanilla(logical);};
    const bool weaponGuard=weaponTouched||hooks.weapon_guard_requested||weaponindex::established_evidence(mods);
    if(weaponGuard){
        auto canonicalReader=hooks.canonical_vanilla?hooks.canonical_vanilla:hooks.vanilla;
        auto canonicalTable=codec::decode(canonicalReader(weaponindex::kTableLogical));
        auto candidateTable=codec::decode(effective_bytes(weaponindex::kTableLogical));
        const auto baselineIds=weaponindex::table_ids(canonicalTable.value,"canonical WEAPONTABLE");
        const auto candidateIds=weaponindex::table_ids(candidateTable.value,"effective WEAPONTABLE");
        const auto baselineSha=semantic_patch::sha_json(canonicalTable.value);
        auto existing=weaponindex::load_existing_registry(mods);
        weaponindex::Object reg=existing?*existing:weaponindex::empty_registry(baselineIds.size(),baselineSha);
        if(!existing&&fs::is_regular_file(weaponindex::shadow_table_path(mods))){auto previous=codec::decode(read_bytes(weaponindex::shadow_table_path(mods)));auto previousIds=weaponindex::table_ids(previous.value,"published WEAPONTABLE");weaponindex::seed_from_ids(reg,baselineIds,previousIds,"MIGRATED_PUBLISHED_GENERATION");}
        auto layout=weaponindex::stabilize_candidate(reg,baselineIds,candidateIds,baselineSha);
        auto replace_effective=[&](const std::string&logical,std::vector<std::uint8_t>bytes){const auto key=package::fold(logical);for(auto&g:out.generated)if(package::fold(g.logical)==key){g.bytes=std::move(bytes);g.cache_hit=false;if(std::find(g.providers.begin(),g.providers.end(),"edf6ml.weapon-index-stabilizer")==g.providers.end())g.providers.push_back("edf6ml.weapon-index-stabilizer");return;}for(auto it=out.routes.begin();it!=out.routes.end();++it)if(package::fold(it->logical)==key){auto provider=it->provider;out.routes.erase(it);out.generated.push_back({logical,std::move(bytes),{provider,"edf6ml.weapon-index-stabilizer"},0,false});return;}out.generated.push_back({logical,std::move(bytes),{"edf6ml.weapon-index-stabilizer"},0,false});};
        if(layout.changed){weaponindex::reorder_root(candidateTable.value,"table",layout,"effective WEAPONTABLE");replace_effective(std::string(weaponindex::kTableLogical),codec::encode(candidateTable.kind,candidateTable.value));}
        const auto baselineCount=baselineIds.size(),candidateCount=candidateIds.size();
        for(auto locale:weaponindex::kLocales){const auto logical=weaponindex::text_logical(locale);auto baseText=codec::decode(canonicalReader(logical));auto finalText=codec::decode(effective_bytes(logical));const auto baseCount=weaponindex::text_count(baseText.value,"canonical "+logical);const auto finalCount=weaponindex::text_count(finalText.value,"effective "+logical);weaponindex::validate_text_reorder_alignment(layout.changed,baselineCount,baseCount,candidateCount,finalCount,logical);if(layout.changed){weaponindex::reorder_root(finalText.value,"text_table",layout,"effective "+logical);replace_effective(logical,codec::encode(finalText.kind,finalText.value));}}
        out.weapon_registry_json=weaponindex::canonical_registry(std::move(reg));
    }
    auto ord=[](const Route&a,const Route&b){return package::fold(a.logical)<package::fold(b.logical);};std::sort(out.routes.begin(),out.routes.end(),ord);std::sort(out.generated.begin(),out.generated.end(),[](auto&a,auto&b){return package::fold(a.logical)<package::fold(b.logical);});return out;
}
inline Result build(const package::Catalog&cat,const fs::path&mods,VanillaReader vanilla){Hooks h;h.vanilla=std::move(vanilla);return build(cat,mods,h);}
}
