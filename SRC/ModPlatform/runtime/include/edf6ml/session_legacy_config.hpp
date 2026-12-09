#pragma once
// Explicit local opt-in for old/legacy peers under E6MS V3. This is deliberately
// narrow: exact EOS PUID + exact physical custom MPxx + ALLOW_SAME_SLOT.
// Missing/malformed input grants nothing; silence/timeout is never capability.
#include "session_runtime.hpp"
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::sessionv3::legacycfg {
struct Grant { std::string puid; int slot=-1; };

inline bool Parse(std::string_view text,std::vector<Grant>& out,std::size_t maxGrants=64) {
    out.clear();
    std::size_t pos=0;
    while(pos<=text.size()){
        const auto nl=text.find('\n',pos);
        std::string_view line=text.substr(pos,nl==std::string_view::npos?text.size()-pos:nl-pos);
        pos=nl==std::string_view::npos?text.size()+1:nl+1;
        if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
        if(line.empty()||line.front()=='#')continue;
        const auto a=line.find('\t');if(a==std::string_view::npos)return false;
        const auto b=line.find('\t',a+1);if(b==std::string_view::npos||line.find('\t',b+1)!=std::string_view::npos)return false;
        const auto puid=line.substr(0,a),mp=line.substr(a+1,b-a-1),mode=line.substr(b+1);
        if(puid.empty()||puid.size()>=128||mode!="ALLOW_SAME_SLOT")return false;
        for(char c:puid){const auto u=static_cast<unsigned char>(c);if(u<=0x20||u>=0x7f)return false;}
        if(mp.size()!=4||mp[0]!='M'||mp[1]!='P'||mp[2]<'0'||mp[2]>'9'||mp[3]<'0'||mp[3]>'9')return false;
        const int slot=(mp[2]-'0')*10+(mp[3]-'0');if(!sessionrt::ValidSlot(slot))return false;
        for(const auto& g:out)if(g.puid==puid&&g.slot==slot)return false;
        if(out.size()>=maxGrants)return false;
        out.push_back({std::string(puid),slot});
    }
    return true;
}
} // namespace edf6ml::sessionv3::legacycfg
