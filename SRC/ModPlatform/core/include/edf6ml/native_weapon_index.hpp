#pragma once
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include "edf6ml/native_atomic_file.hpp"
#include "edf6ml/native_json.hpp"
#include "edf6ml/native_semantic_patch.hpp"

namespace edf6ml::core::weaponindex {
namespace fs=std::filesystem;using json::Value;using json::Object;using json::Array;
inline constexpr std::string_view kFormat="edf6ml-weapon-index-registry-v1";
inline constexpr std::string_view kTableLogical="Weapon/WEAPONTABLE.SGO";
inline constexpr std::string_view kLocales[] = {"CN","EN","JA","KR","SC"};

inline fs::path registry_path(const fs::path&mods){return mods/".edf6ml"/"state"/"WEAPON_INDEX_REGISTRY.json";}
inline fs::path registry_backup_path(const fs::path&mods){return mods/".edf6ml"/"state"/"WEAPON_INDEX_REGISTRY.backup.json";}
inline fs::path registry_shadow_path(const fs::path&mods){return mods/".edf6ml"/"shadow"/"WEAPON_INDEX_REGISTRY_NEXT.json";}
inline fs::path shadow_table_path(const fs::path&mods){return mods/".edf6ml"/"shadow"/fs::path("Weapon/WEAPONTABLE.SGO");}
inline std::string read_text(const fs::path&p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("cannot read weapon index registry: "+p.string());return std::string((std::istreambuf_iterator<char>(f)),{});}
inline void write_registry_file(const fs::path&p,std::string_view s){atomicfile::write(p,s);if(read_text(p)!=s)throw std::runtime_error("weapon index registry post-write verification failed");}
inline std::string text_logical(std::string_view locale){return "Weapon/WEAPONTEXT."+std::string(locale)+".SGO";}

inline const Array& root_array(const Value&doc,std::string_view name,std::string_view where){
    auto*v=doc.get("variables");if(!v||!v->is_array())throw std::runtime_error(std::string(where)+": missing variables[]");
    const Value*hit=nullptr;for(const auto&x:v->array())if(x.is_object()&&x.string_or("name")==name){if(hit)throw std::runtime_error(std::string(where)+": duplicate root "+std::string(name));hit=&x;}
    if(!hit)throw std::runtime_error(std::string(where)+": root missing "+std::string(name));
    auto*q=hit->get("value");
    if(!q||!q->is_array())throw std::runtime_error(std::string(where)+": root is not array "+std::string(name));
    return q->array();
}
inline std::string row_id(const Value&row,std::string_view where){
    auto id=semantic_patch::candidate(row,"value.0.value");if(!id||!id->is_str()||id->str().empty())throw std::runtime_error(std::string(where)+": weapon table row lacks string value.0.value identity");return id->str();
}
inline std::vector<std::string> table_ids(const Value&doc,std::string_view where){
    const auto&rows=root_array(doc,"table",where);std::vector<std::string>out;out.reserve(rows.size());std::set<std::string>seen;
    for(const auto&r:rows){auto id=row_id(r,where);if(!seen.insert(id).second)throw std::runtime_error(std::string(where)+": duplicate weapon identity: "+id);out.push_back(std::move(id));}return out;
}
inline std::size_t text_count(const Value&doc,std::string_view where){return root_array(doc,"text_table",where).size();}
inline void validate_text_reorder_alignment(bool reorderRequired,std::size_t baselineTableCount,std::size_t baselineTextCount,std::size_t candidateTableCount,std::size_t candidateTextCount,std::string_view logical){
    if(!reorderRequired)return;
    if(baselineTextCount!=baselineTableCount)throw std::runtime_error("cannot safely reorder "+std::string(logical)+": canonical WEAPONTEXT layout is not proven index-aligned with WEAPONTABLE");
    if(candidateTextCount!=candidateTableCount)throw std::runtime_error("weapon text/table ordinal mismatch for "+std::string(logical)+": physical WEAPONTABLE reorder is required but effective counts are table="+std::to_string(candidateTableCount)+" text="+std::to_string(candidateTextCount));
}

inline Object empty_registry(std::size_t baselineCount,std::string baselineSha){Object o;o["format"]=std::string(kFormat);o["version"]=1.0;o["baseline_count"]=double(baselineCount);o["baseline_semantic_sha256"]=std::move(baselineSha);o["policy"]="PINNED_INDEX_FAIL_CLOSED_NO_TOMBSTONE";o["assignments"]=Object{};return o;}
inline Object validate_registry(Object o){
    if(o.find("format")==o.end()||!o["format"].is_str()||o["format"].str()!=kFormat)throw std::runtime_error("unsupported weapon index registry format");
    if(auto it=o.find("version");it==o.end()||!it->second.is_num()||json::exact_int(it->second.num(),"weapon registry version")!=1)throw std::runtime_error("unsupported weapon index registry version");
    auto bc=o.find("baseline_count");if(bc==o.end()||!bc->second.is_num()||json::exact_int(bc->second.num(),"weapon registry baseline_count")<0)throw std::runtime_error("weapon index registry baseline_count invalid");
    auto bs=o.find("baseline_semantic_sha256");if(bs==o.end()||!bs->second.is_str()||bs->second.str().size()!=64)throw std::runtime_error("weapon index registry baseline hash invalid");
    auto it=o.find("assignments");if(it==o.end()){o["assignments"]=Object{};it=o.find("assignments");}if(!it->second.is_object())throw std::runtime_error("weapon index registry assignments not object");
    std::set<int>idx;for(const auto&[id,v]:it->second.object()){if(id.empty()||!v.is_object())throw std::runtime_error("weapon index registry row invalid");auto*iv=v.get("index");if(!iv||!iv->is_num())throw std::runtime_error("weapon index registry index missing: "+id);int i=json::exact_int(iv->num(),"weapon registry index");if(i<0||!idx.insert(i).second)throw std::runtime_error("weapon index registry index collision: "+std::to_string(i));if(v.string_or("weapon_id",id)!=id)throw std::runtime_error("weapon index registry embedded identity mismatch: "+id);}
    return o;
}
inline Object parse_registry(std::string s,const fs::path&where){try{if(s.size()>=3&&(unsigned char)s[0]==0xef&&(unsigned char)s[1]==0xbb&&(unsigned char)s[2]==0xbf)s.erase(0,3);auto v=json::parse(s);if(!v.is_object())throw std::runtime_error("root not object");return validate_registry(v.object());}catch(const std::exception&e){throw std::runtime_error("invalid weapon index registry "+where.string()+": "+e.what());}}
inline std::optional<Object> load_existing_registry(const fs::path&mods){
    const auto p=registry_path(mods),b=registry_backup_path(mods),s=registry_shadow_path(mods);
    if(fs::exists(p)){if(!fs::is_regular_file(p))throw std::runtime_error("weapon index registry primary is not a file");return parse_registry(read_text(p),p);}
    if(fs::exists(b)){if(!fs::is_regular_file(b))throw std::runtime_error("weapon index registry backup is not a file");auto raw=read_text(b);auto o=parse_registry(raw,b);write_registry_file(p,raw);return o;}
    if(fs::exists(s)){if(!fs::is_regular_file(s))throw std::runtime_error("weapon index registry shadow copy is not a file");auto raw=read_text(s);auto o=parse_registry(raw,s);write_registry_file(p,raw);write_registry_file(b,raw);return o;}
    return std::nullopt;
}
inline void commit_registry(const fs::path&mods,std::string_view data){(void)parse_registry(std::string(data),registry_path(mods));write_registry_file(registry_path(mods),data);write_registry_file(registry_backup_path(mods),data);if(read_text(registry_path(mods))!=read_text(registry_backup_path(mods)))throw std::runtime_error("weapon index registry mirror mismatch");}
inline bool established_evidence(const fs::path&mods){return fs::is_regular_file(registry_path(mods))||fs::is_regular_file(registry_backup_path(mods))||fs::is_regular_file(registry_shadow_path(mods))||fs::is_regular_file(shadow_table_path(mods));}

inline void add_assignment(Object&reg,const std::string&id,std::size_t index,std::string_view evidence){auto&as=reg["assignments"].object();Object r;r["weapon_id"]=id;r["index"]=double(index);r["status"]="PINNED";r["evidence"]=std::string(evidence);as[id]=std::move(r);}
inline void seed_from_ids(Object&reg,const std::vector<std::string>&baseline,const std::vector<std::string>&effective,std::string_view evidence){
    std::map<std::string,std::size_t>base;for(std::size_t i=0;i<baseline.size();++i)base[baseline[i]]=i;
    for(std::size_t i=0;i<effective.size();++i){auto it=base.find(effective[i]);if(it!=base.end()){if(it->second!=i)throw std::runtime_error("weapon table reorders vanilla identity "+effective[i]+" from "+std::to_string(it->second)+" to "+std::to_string(i));continue;}add_assignment(reg,effective[i],i,evidence);}
}
struct Layout{std::vector<std::size_t> target_to_source;bool changed{};};
inline Layout stabilize_candidate(Object&reg,const std::vector<std::string>&baseline,const std::vector<std::string>&candidate,std::string_view baselineSemanticSha){
    const auto bc=std::size_t(json::exact_int(reg["baseline_count"].num(),"weapon registry baseline_count"));if(bc!=baseline.size())throw std::runtime_error("weapon index registry baseline row count changed; refusing unsafe remap");
    if(reg["baseline_semantic_sha256"].str()!=baselineSemanticSha)throw std::runtime_error("weapon index registry canonical baseline changed; refusing unsafe remap");
    std::map<std::string,std::size_t>base,cur;for(std::size_t i=0;i<baseline.size();++i)base[baseline[i]]=i;for(std::size_t i=0;i<candidate.size();++i){if(!cur.emplace(candidate[i],i).second)throw std::runtime_error("candidate weapon table duplicate identity: "+candidate[i]);}
    for(const auto&[id,i]:base)if(!cur.count(id))throw std::runtime_error("candidate weapon table removes vanilla identity: "+id);
    auto&as=reg["assignments"].object();std::size_t next=baseline.size();
    for(const auto&[id,v]:as){const auto expected=std::size_t(json::exact_int(v.get("index")->num(),"weapon registry index"));next=std::max(next,expected+1);if(!cur.count(id))throw std::runtime_error("weapon index safety: previously pinned weapon is missing: "+id+". Removal/disable needs a runtime-proven tombstone/stand-in policy; restore the mod. Automatic compaction, save rewriting and registry reset are intentionally refused.");}
    for(const auto&id:candidate)if(!base.count(id)&&!as.count(id))add_assignment(reg,id,next++,"CURRENT_CANDIDATE");
    if(next!=candidate.size())throw std::runtime_error("weapon index registry contains a non-contiguous retired/gap state; automatic tombstone semantics are not runtime-proven");
    Layout layout;layout.target_to_source.assign(candidate.size(),std::numeric_limits<std::size_t>::max());
    auto place=[&](const std::string&id,std::size_t target){if(target>=layout.target_to_source.size())throw std::runtime_error("weapon index registry target OOB: "+id);auto source=cur.at(id);if(layout.target_to_source[target]!=std::numeric_limits<std::size_t>::max())throw std::runtime_error("weapon index registry target collision: "+std::to_string(target));layout.target_to_source[target]=source;if(target!=source)layout.changed=true;};
    for(const auto&[id,i]:base)place(id,i);
    for(const auto&[id,v]:as)place(id,std::size_t(json::exact_int(v.get("index")->num(),"weapon registry index")));
    for(auto x:layout.target_to_source)if(x==std::numeric_limits<std::size_t>::max())throw std::runtime_error("weapon index registry target gap; automatic tombstone semantics are not runtime-proven");
    return layout;
}
inline void reorder_root(Value&doc,std::string_view rootName,const Layout&layout,std::string_view where){
    auto&rows=const_cast<Array&>(root_array(doc,rootName,where));if(rows.size()!=layout.target_to_source.size())throw std::runtime_error(std::string(where)+": row count cannot follow weapon index layout");if(!layout.changed)return;Array old=rows,out;out.reserve(rows.size());for(auto source:layout.target_to_source){if(source>=old.size())throw std::runtime_error(std::string(where)+": weapon layout source OOB");out.push_back(old[source]);}rows=std::move(out);
}
inline void validate_candidate(Object&reg,const std::vector<std::string>&baseline,const std::vector<std::string>&candidate,std::string_view baselineSemanticSha){(void)stabilize_candidate(reg,baseline,candidate,baselineSemanticSha);}
inline std::string canonical_registry(Object reg){return json::canonical(Value(validate_registry(std::move(reg))))+"\n";}
}
