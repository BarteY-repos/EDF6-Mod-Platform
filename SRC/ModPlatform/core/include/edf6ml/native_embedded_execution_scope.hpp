#pragma once
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>
#include "edf6ml/native_package.hpp"

// Embedded MissionBundle executable entries are never promoted into the
// ordinary global code plans. Recognized legacy assembly detours are published
// separately and guarded by current owner MissionPack at every invocation.
// Independent global plugins retain their old behavior. Arbitrary DLL/ASI
// ownership is still fail-closed until an explicit scoped module ABI exists.
namespace edf6ml::core::embeddedscope {
inline bool is_global_code_kind(std::string_view k) {
    return k=="legacy_patch" || k=="legacy_plugin" || k=="legacy_asi";
}
inline bool must_block_global_execution(const package::Package&p,const package::Entry&e) {
    return !p.mission_bundle_id.empty() && is_global_code_kind(e.kind);
}
inline std::string hex(std::string_view s) {
    static constexpr char d[]="0123456789abcdef";
    std::string o; o.reserve(s.size()*2);
    for(unsigned char c:s) {o.push_back(d[c>>4]);o.push_back(d[c&15]);}
    return o;
}
inline std::string report(const package::Catalog&cat) {
    struct Row {std::string bundle,id,logical,kind;};
    std::vector<Row>rows;
    for(const auto&p:cat.active) if(!p.mission_bundle_id.empty())
        for(const auto&e:p.entries) if(is_global_code_kind(e.kind))
            rows.push_back({p.mission_bundle_id,p.id,e.virtual_path,e.kind});
    std::sort(rows.begin(),rows.end(),[](const Row&a,const Row&b){
        if(a.bundle!=b.bundle)return a.bundle<b.bundle;
        if(a.id!=b.id)return a.id<b.id;
        if(a.logical!=b.logical)return a.logical<b.logical;
        return a.kind<b.kind;
    });
    std::string out="EDF6ML_EMBEDDED_EXECUTION_SCOPE_V1\n#bundle\tpackage\tlogical_hex\tkind\tdecision\treason\n";
    for(const auto&r:rows){
        const bool scopedPatch=r.kind=="legacy_patch";
        out+=r.bundle+"\t"+r.id+"\t"+hex(r.logical)+"\t"+r.kind+"\t"+(scopedPatch?"SCOPED":"BLOCKED")+"\t"+(scopedPatch?"guarded-inline-detour-required-at-runtime":"no-mission-safe-plugin-loader")+"\n";
    }
    return out+"EOF\n";
}
}
