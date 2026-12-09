#pragma once
// HF13: importer-compatible, strictly scoped source provenance bridge.
// This does not convert/move files, grant a network MATCH or install hooks.
// A converter may emit source_bridges/<pack_id>.json OUTSIDE selected pack,
// override and embedded provider roots, after an isolated-source inventory.
#include "edf6ml/native_mission_bundle.hpp"
#include <optional>
#include <set>
#include <map>

namespace edf6ml::core::sourcebridge {
namespace mb=edf6ml::core::missionbundle;
namespace fs=std::filesystem;
using mb::Value; using mb::Object; using mb::Array;
inline constexpr std::string_view kFormat="edf6ml-source-bridge-v1";
struct FileClaim {std::string path;std::string sha256;};
struct Certificate {
    std::string bundle_key, source_key, source_digest, runtime_digest, inventory_digest;
    std::vector<FileClaim> files;
    int original_slot=-1;
};
struct Evidence { bool valid=false; bool loose_verified=false; std::string reason; Certificate certificate; int local_loose_slot=-1; };
inline bool valid_digest(const std::string& h){return mb::shaok(h)&&h.find_first_not_of('0')!=std::string::npos;}
inline std::string slot_marker(int slot){return "MISSION/MissionPack"+mb::two(slot)+"/";}
inline std::string metadata_marker(int slot){return "MISSION/MISSIONLIST_MISSIONPACK"+mb::two(slot)+".";}
inline std::string normalized_file_path(const std::string& path,int slot){
    if(slot<3||slot>99)throw std::runtime_error("invalid source slot");
    if(path.rfind("MISSION/MissionPack$SLOT/",0)==0)
        return mb::safe_rel(slot_marker(slot)+path.substr(25));
    if(path.rfind("MISSION/MISSIONLIST_MISSIONPACK$SLOT.",0)==0)
        return mb::safe_rel(metadata_marker(slot)+path.substr(37));
    // Only explicitly enumerated source-owned files are allowed. The importer
    // must provide an isolated installer source, NEVER the player's live Mods.
    auto safe=mb::safe_rel(path);const auto lower=mb::fold(safe);
    if(lower.rfind("mission/",0)==0||lower.rfind(".edf6ml/",0)==0||
       lower.rfind("missionbundles/",0)==0||lower.rfind("packages/",0)==0||
       lower.rfind("mods/",0)==0)
        throw std::runtime_error("unowned/reserved source path: "+safe);
    return safe;
}
inline std::vector<std::string> current_loose_paths(const mb::LegacyLoosePack& p,const fs::path& mods){
    if(p.slot<3||p.slot>99||!fs::is_directory(p.dir)||mb::linkish(p.dir)||!mb::within(p.dir,mods))
        throw std::runtime_error("invalid loose source root");
    std::vector<std::string> found=p.metadata_rel;
    for(auto it=fs::recursive_directory_iterator(p.dir);it!=fs::recursive_directory_iterator();++it){
        if(mb::linkish(it->path())||!mb::within(it->path(),mods))throw std::runtime_error("loose source symlink/escape");
        if(it->is_regular_file())found.push_back(mb::path_utf8(fs::relative(it->path(),mods)));
    }
    for(auto& s:found)s=mb::fold(s);
    std::sort(found.begin(),found.end());
    if(std::adjacent_find(found.begin(),found.end())!=found.end())throw std::runtime_error("duplicate loose path");
    return found;
}
inline std::vector<FileClaim> inventory_for_source(const mb::LegacyLoosePack& p,const fs::path& mods,
                                                    const std::vector<std::string>& owned_globals={}){
    (void)current_loose_paths(p,mods); // validates source-root safety
    std::vector<std::string> items=p.metadata_rel;
    for(auto it=fs::recursive_directory_iterator(p.dir);it!=fs::recursive_directory_iterator();++it){
        if(mb::linkish(it->path())||!mb::within(it->path(),mods))throw std::runtime_error("unsafe source tree");
        if(it->is_regular_file())items.push_back(mb::path_utf8(fs::relative(it->path(),mods)));
    }
    for(const auto& x:owned_globals){
        const auto path=normalized_file_path(x,p.slot);
        if(mb::fold(path).rfind("mission/",0)==0)
            throw std::runtime_error("global inventory cannot restate a loose mission file");
        items.push_back(path);
    }
    std::sort(items.begin(),items.end(),[](const auto&a,const auto&b){return mb::fold(a)<mb::fold(b);});
    for(size_t i=1;i<items.size();++i)if(mb::fold(items[i-1])==mb::fold(items[i]))
        throw std::runtime_error("duplicate inventory path");
    std::vector<FileClaim> claims;claims.reserve(items.size());
    for(const auto& rel:items){
        fs::path path=mods/mb::path_from_utf8(rel);
        if(!fs::is_regular_file(path)||mb::linkish(path)||!mb::within(path,mods))
            throw std::runtime_error("source file not owned/present: "+rel);
        auto logical=rel;
        if(mb::fold(rel).rfind(mb::fold(slot_marker(p.slot)),0)==0)
            logical="MISSION/MissionPack$SLOT/"+rel.substr(slot_marker(p.slot).size());
        else if(mb::fold(rel).rfind(mb::fold(metadata_marker(p.slot)),0)==0)
            logical="MISSION/MISSIONLIST_MISSIONPACK$SLOT."+rel.substr(metadata_marker(p.slot).size());
        claims.push_back({logical,mb::sha_bytes(mb::read_bytes(path))});
    }
    return claims;
}
inline std::string inventory_digest(const std::vector<FileClaim>& claims){
    Array rows;for(const auto& c:claims){Object x;x["path"]=mb::fold(c.path);x["sha256"]=mb::fold(c.sha256);rows.emplace_back(std::move(x));}
    return mb::sha(json::canonical(Value(std::move(rows))));
}
// Verify the isolated converter input did not contain a global resource that
// was silently left out of the claimed closure. This is intentionally strict:
// a whole mixed user Mods directory is NOT a valid importer source.
inline void validate_isolated_global_coverage(const fs::path& source_mods,
                                               const std::vector<std::string>& owned_globals,
                                               const std::vector<std::string>& excluded_files={}){
    std::set<std::string> excluded;
    for(const auto& f:excluded_files){
        auto normalized=normalized_file_path(f,3);
        if(!excluded.insert(mb::fold(normalized)).second)throw std::runtime_error("duplicate source exclusion");
    }
    std::set<std::string> listed;
    for(const auto& rel:owned_globals){
        const auto normalized=normalized_file_path(rel,3);
        if(mb::fold(normalized).rfind("mission/",0)==0)
            throw std::runtime_error("mission file cannot be claimed as a global resource");
        if(!listed.insert(mb::fold(normalized)).second)throw std::runtime_error("duplicate global ownership claim");
    }
    for(const auto& ent:fs::directory_iterator(source_mods)){
        const auto top=mb::fold(mb::path_utf8(ent.path().filename()));
        // Sibling MissionPacks belong to the same source bundle, but not to
        // this pack's identity. Internal generated metadata is never source.
        if(top=="mission"||top==".edf6ml"||top=="missionbundles"||top=="packages")continue;
        if(mb::linkish(ent.path())||!mb::within(ent.path(),source_mods))
            throw std::runtime_error("unsafe isolated source entry");
        auto check=[&](const fs::path& p){
            if(mb::linkish(p)||!mb::within(p,source_mods))throw std::runtime_error("unsafe source global asset");
            if(fs::is_regular_file(p)){
                const auto rel=mb::fold(mb::path_utf8(fs::relative(p,source_mods)));
                if(!listed.erase(rel)&&!excluded.erase(rel))throw std::runtime_error("unclaimed source global asset: "+rel);
            }
        };
        if(ent.is_regular_file())check(ent.path());
        else if(ent.is_directory())for(auto it=fs::recursive_directory_iterator(ent.path());it!=fs::recursive_directory_iterator();++it)check(it->path());
    }
    if(!listed.empty()||!excluded.empty())throw std::runtime_error("global claim/exclusion not found in isolated source");
}
inline Certificate make_certificate(const mb::Bundle& b,const mb::Pack& p,const fs::path& mods,
                                    const mb::LegacyLoosePack& source,const fs::path& source_mods,
                                    const std::vector<std::string>& owned_globals={},
                                    const std::vector<std::string>& excluded_files={}){
    if(!b.runtime_plugins.empty())
        throw std::runtime_error("source bridge does not attest bundle-owned runtime plugins");
    validate_isolated_global_coverage(source_mods,owned_globals,excluded_files);
    if((!b.override_rel.empty()||!b.embedded_packages.empty()||!b.dependencies.empty())&&owned_globals.empty())
        throw std::runtime_error("converted bundle has shared/dependency content but source ownership was not declared");
    Certificate c;c.bundle_key=mb::authored_session_logical_key(b,p);
    c.runtime_digest=mb::pack_session_fingerprint_record(b,p,mods).at("active_content_sha256").str();
    c.source_digest=mb::legacy_loose_session_fingerprint_record(source,source_mods).at("active_content_sha256").str();
    c.source_key="legacy.loose/"+c.source_digest;c.original_slot=source.slot;
    c.files=inventory_for_source(source,source_mods,owned_globals);c.inventory_digest=inventory_digest(c.files);
    if(c.files.empty()||!valid_digest(c.runtime_digest)||!valid_digest(c.source_digest))throw std::runtime_error("source certificate incomplete");
    return c;
}
inline Value serialize(const Certificate& c){
    Object o;o["format"]=std::string(kFormat);o["bundle_logical_key"]=c.bundle_key;
    o["runtime_content_sha256"]=c.runtime_digest;o["source_content_sha256"]=c.source_digest;
    o["source_inventory_sha256"]=c.inventory_digest;o["original_source_slot"]=double(c.original_slot);
    o["source_scope"]="isolated-source-mod-owned-files";
    Array files;for(const auto& f:c.files){Object e;e["path"]=f.path;e["sha256"]=f.sha256;files.emplace_back(std::move(e));}
    o["files"]=std::move(files);return Value(std::move(o));
}
inline Certificate parse(const Value& v,const mb::Bundle& b,const mb::Pack& p,const fs::path& mods){
    if(!v.is_object()||v.string_or("format")!=kFormat||v.string_or("source_scope")!="isolated-source-mod-owned-files")
        throw std::runtime_error("unsupported source bridge format/scope");
    Certificate c;c.bundle_key=v.string_or("bundle_logical_key");
    c.runtime_digest=mb::fold(v.string_or("runtime_content_sha256"));
    c.source_digest=mb::fold(v.string_or("source_content_sha256"));
    c.source_key="legacy.loose/"+c.source_digest;
    c.inventory_digest=mb::fold(v.string_or("source_inventory_sha256"));
    if(!v.get("original_source_slot"))throw std::runtime_error("source slot absent");
    c.original_slot=mb::manifest_slot(*v.get("original_source_slot"),"original_source_slot");
    if(c.bundle_key!=mb::authored_session_logical_key(b,p)||!valid_digest(c.runtime_digest)||
       !valid_digest(c.source_digest)||!valid_digest(c.inventory_digest))throw std::runtime_error("bridge identity/hash invalid");
    const auto current=mb::pack_session_fingerprint_record(b,p,mods).at("active_content_sha256").str();
    if(current!=c.runtime_digest)throw std::runtime_error("bundle modified since importer bridge was generated");
    const auto* rows=v.get("files");if(!rows||!rows->is_array()||rows->array().empty()||rows->array().size()>10000)
        throw std::runtime_error("source bridge file inventory missing/oversize");
    std::set<std::string> seen;
    for(const auto& x:rows->array()){
        if(!x.is_object())throw std::runtime_error("source bridge row invalid");
        FileClaim f{x.string_or("path"),mb::fold(x.string_or("sha256"))};
        auto normalized=normalized_file_path(f.path,c.original_slot);
        if(!valid_digest(f.sha256)||!seen.insert(mb::fold(normalized)).second)throw std::runtime_error("duplicate/bad source file");
        c.files.push_back(std::move(f));
    }
    if(inventory_digest(c.files)!=c.inventory_digest)throw std::runtime_error("source bridge inventory digest mismatch");
    return c;
}
inline bool verify_loose(const Certificate& c,const mb::LegacyLoosePack& loose,const fs::path& mods){
    if(mb::legacy_loose_session_fingerprint_record(loose,mods).at("active_content_sha256").str()!=c.source_digest)
        return false;
    auto native=current_loose_paths(loose,mods);
    std::vector<std::string> owned;owned.reserve(c.files.size());
    for(const auto& f:c.files){
        const auto rel=normalized_file_path(f.path,loose.slot);
        const auto path=mods/mb::path_from_utf8(rel);
        if(!fs::is_regular_file(path)||mb::linkish(path)||!mb::within(path,mods)||
           mb::sha_bytes(mb::read_bytes(path))!=f.sha256)return false;
        if(mb::fold(rel).rfind("mission/missionpack",0)==0||mb::fold(rel).rfind("mission/missionlist_missionpack",0)==0)
            owned.push_back(mb::fold(rel));
    }
    std::sort(owned.begin(),owned.end());
    return native==owned; // refuse cherry-picked mission files or foreign additions
}
inline std::optional<Certificate> from_bundle(const mb::Bundle& b,const mb::Pack& p,const fs::path& mods){
    auto rel="source_bridges/"+p.id+".json";
    auto file=b.dir/mb::path_from_utf8(rel);
    if(!fs::exists(file))return std::nullopt;
    if(!b.runtime_plugins.empty())
        throw std::runtime_error("source bridge does not attest bundle-owned runtime plugins");
    if(!fs::is_regular_file(file)||mb::linkish(file)||!mb::within(file,b.dir)||fs::file_size(file)>1024*1024)
        throw std::runtime_error("unsafe/oversized source bridge file");
    return parse(mb::read_json(file),b,p,mods);
}
inline std::string report(const fs::path& mods,const mb::Result& m){
    std::string out="EDF6ML_SOURCE_BRIDGE_V1\n#bundle_key\tsource_key\truntime_sha256\tloose_slot\tstate\n";
    // IMPORTANT: Result::allocations contains transient Bundle/Pack pointers
    // from missionbundle::prepare. Those pointers are NOT valid after prepare
    // returns. Reconstruct the current objects and only use durable JSON IDs.
    auto bundles=mb::discover(mods);
    struct Item {const mb::Bundle* b=nullptr;const mb::Pack* p=nullptr;int slot=-1;std::optional<Certificate> cert;};
    std::vector<Item> items;
    std::map<std::string,int> claim_count;
    for(const auto& identity:m.allocation_identities){
        const auto key=identity.string_or("logical_key");
        if(key.rfind("legacy.loose/",0)==0)continue;
        Item item;
        const auto slot=identity.num_or("physical_slot",-1);
        if(slot>=3&&slot<=99&&double(int(slot))==slot)item.slot=int(slot);
        for(const auto& b:bundles)for(const auto& p:b.packs){
            if(key==b.id+"/"+p.id){item.b=&b;item.p=&p;}
        }
        if(item.b&&item.p){
            try{
                item.cert=from_bundle(*item.b,*item.p,mods);
                if(item.cert)++claim_count[item.cert->source_key];
            }catch(...){item.cert.reset();}
        }
        items.push_back(std::move(item));
    }
    for(const auto& item:items){
        if(!item.b||!item.p){out+="-\t-\t-\t-1\tREFUSED_BAD_ALLOCATION\n";continue;}
        const auto name=mb::authored_session_logical_key(*item.b,*item.p);
        const auto file=item.b->dir/"source_bridges"/(item.p->id+".json");
        if(!fs::exists(file))continue;
        if(item.slot<3){out+=name+"\t-\t-\t-1\tREFUSED_BAD_SLOT\n";continue;}
        if(!item.cert){out+=name+"\t-\t-\t-1\tREFUSED\n";continue;}
        const auto& cert=*item.cert;
        if(claim_count[cert.source_key]!=1){
            out+=cert.bundle_key+"\t"+cert.source_key+"\t"+cert.runtime_digest+"\t-1\tAMBIGUOUS_SOURCE\n";
            continue;
        }
        try{
            bool match=false;int local_slot=-1;
            for(const auto& loose:m.legacy_loose)if(verify_loose(cert,loose,mods)){
                if(match)throw std::runtime_error("ambiguous loose source ownership");
                match=true;local_slot=loose.slot;
            }
            out+=cert.bundle_key+"\t"+cert.source_key+"\t"+cert.runtime_digest+"\t"+
                std::to_string(local_slot)+"\t"+(match?"LOCAL_MATCH":"CERTIFICATE_ONLY")+"\n";
        }catch(...){out+=name+"\t-\t-\t-1\tREFUSED\n";}
    }
    out+="EOF\n";return out;
}
}
