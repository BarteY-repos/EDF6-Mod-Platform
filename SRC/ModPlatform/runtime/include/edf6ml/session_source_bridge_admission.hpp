#pragma once
// HF16 offline-only Source Bridge admission model. It consumes the trusted local
// SOURCE_BRIDGE_V1.tsv emitted by Core and models the missing network step:
// a host with an authored MissionBundle may advertise one verified legacy.loose
// alias; a new client may resolve that alias against its own SESSION_CONTENT_V1
// catalog and keep its own physical slot. This file defines NO transport and is
// not included by active E6MS v1.
#include "session_identity_policy.hpp"
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::sessionrt::sourcebridge {

enum class State : unsigned char { CertificateOnly, LocalMatch };
struct Alias {
    std::string bundle_key;
    std::string source_key;
    std::string runtime_sha256;
    int local_loose_slot=-1; // host-local evidence only; never remote identity
    State state=State::CertificateOnly;
};
struct Resolution {
    Status status=Status::InvalidMessage;
    int local_slot=-1;
    const Entry* entry=nullptr;
};

inline bool ParseSignedInt(std::string_view s,int& out) noexcept {
    if(s.empty()||s.size()>3)return false;
    bool neg=false;std::size_t i=0;
    if(s[0]=='-'){neg=true;i=1;if(i==s.size())return false;}
    int v=0;for(;i<s.size();++i){if(s[i]<'0'||s[i]>'9')return false;v=v*10+(s[i]-'0');}
    out=neg?-v:v;return true;
}
inline bool ValidSourceKey(std::string_view key) noexcept {
    if(key.rfind(identity::kLegacyLoosePrefix,0)!=0)return false;
    const auto digest=key.substr(identity::kLegacyLoosePrefix.size());
    return RealDigest(digest);
}

// Negative/refused rows are intentionally not converted into aliases. A host
// can advertise only rows whose certificate survived Core validation.
inline bool ParseReport(std::string_view text,std::vector<Alias>& out) {
    out.clear();bool header=false,eof=false;std::size_t pos=0;
    while(pos<=text.size()){
        auto e=text.find('\n',pos);if(e==std::string_view::npos)e=text.size();
        auto line=text.substr(pos,e-pos);if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
        pos=e<text.size()?e+1:text.size()+1;
        if(!header){if(line!="EDF6ML_SOURCE_BRIDGE_V1")return false;header=true;continue;}
        if(eof){if(!line.empty())return false;continue;}
        if(line.empty()||line[0]=='#')continue;
        if(line=="EOF"){eof=true;continue;}
        std::string_view col[5];std::size_t from=0;
        for(int i=0;i<5;++i){
            auto tab=line.find('\t',from);
            if(i==4){if(tab!=std::string_view::npos)return false;col[i]=line.substr(from);}
            else {if(tab==std::string_view::npos)return false;col[i]=line.substr(from,tab-from);from=tab+1;}
        }
        State state;
        if(col[4]=="CERTIFICATE_ONLY")state=State::CertificateOnly;
        else if(col[4]=="LOCAL_MATCH")state=State::LocalMatch;
        else continue;
        int slot=-1;if(!ParseSignedInt(col[3],slot))return false;
        if(!ValidKey(col[0])||!ValidSourceKey(col[1])||!RealDigest(col[2]))return false;
        if(state==State::CertificateOnly){if(slot!=-1)return false;}
        else if(!ValidSlot(slot))return false;
        Alias a{std::string(col[0]),std::string(col[1]),std::string(col[2]),slot,state};
        for(const auto& prior:out)
            if(prior.bundle_key==a.bundle_key||prior.source_key==a.source_key)return false;
        out.push_back(std::move(a));
    }
    return header&&eof;
}

inline const Alias* FindAdvertisable(const std::vector<Alias>& aliases,
                                     std::string_view bundleKey,
                                     std::string_view runtimeSha) noexcept {
    if(!ValidKey(bundleKey)||!RealDigest(runtimeSha))return nullptr;
    const Alias* found=nullptr;
    for(const auto& a:aliases){
        if(a.bundle_key!=bundleKey)continue;
        if(found||!SameDigest(a.runtime_sha256,runtimeSha))return nullptr;
        found=&a;
    }
    return found;
}

// The alias itself is content-addressed. A pure-loose client therefore needs no
// local certificate: its generated catalog row must exactly be
// legacy.loose/<source digest>, with content digest bound to the same suffix.
inline Resolution ResolveAdvertised(const Alias& alias,std::string_view expectedSchema,
                                    const std::vector<Entry>& catalog) noexcept {
    Resolution r;
    if(!ValidKey(alias.bundle_key)||!ValidSourceKey(alias.source_key)||
       !RealDigest(alias.runtime_sha256)||!RealDigest(expectedSchema))return r;
    const Entry* found=nullptr;
    for(const auto& e:catalog)if(e.logical_key==alias.source_key){
        if(found){r.status=Status::AmbiguousIdentity;return r;}found=&e;
    }
    if(!found){r.status=Status::MissingContent;return r;}
    r.entry=found;r.local_slot=found->physical_slot;
    if(!ValidSlot(found->physical_slot)||
       !identity::LegacyLooseIdentityBindsDigest(found->logical_key,found->content_sha256)){
        r.status=Status::HashMismatch;return r;
    }
    if(!SameDigest(found->schema_sha256,expectedSchema)){
        r.status=Status::SchemaMismatch;return r;
    }
    r.status=Status::Match;return r;
}

} // namespace edf6ml::sessionrt::sourcebridge
