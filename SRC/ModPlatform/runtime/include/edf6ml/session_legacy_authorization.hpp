#pragma once
// HF17 offline-only explicit legacy authorization. There is deliberately no
// timeout-based or "remaining peer" inference. A legacy exception is bound to
// one named native PUID, room generation and same physical slot.
#include "session_runtime.hpp"
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::admission::legacy {
struct Grant {std::string puid;int slot=-1;};
class Authorization {
    std::uint64_t generation_=0;std::string owner_,room_;int host_slot_=-1;
    std::vector<Grant> grants_;bool active_=false;
public:
    bool begin(std::uint64_t generation,std::string owner,std::string room,int hostSlot,
               const std::vector<std::string>& fullRoster,const std::vector<std::string>& explicitlyNamedLegacyPeers,
               bool explicitUserConsent){
        if(active_||!explicitUserConsent||!generation||owner.empty()||!sessionrt::RealDigest(room)||
           !sessionrt::ValidSlot(hostSlot)||fullRoster.empty()||fullRoster.size()>8||explicitlyNamedLegacyPeers.empty())return false;
        unsigned ownerCount=0;for(const auto& p:fullRoster)if(p==owner)++ownerCount;if(ownerCount!=1)return false;
        auto names=explicitlyNamedLegacyPeers;std::sort(names.begin(),names.end());
        if(std::any_of(names.begin(),names.end(),[](const auto& x){return x.empty();})||
           std::adjacent_find(names.begin(),names.end())!=names.end()||
           std::binary_search(names.begin(),names.end(),owner))return false;
        for(const auto& p:names){if(std::count(fullRoster.begin(),fullRoster.end(),p)!=1)return false;grants_.push_back({p,hostSlot});}
        generation_=generation;owner_=std::move(owner);room_=std::move(room);host_slot_=hostSlot;active_=true;return true;
    }
    bool allows(std::uint64_t generation,std::string_view puid,std::string_view owner,std::string_view room,int reportedSlot)const noexcept {
        if(!active_||generation!=generation_||owner!=owner_||!sessionrt::SameDigest(room,room_)||reportedSlot!=host_slot_)return false;
        for(const auto& g:grants_)if(g.puid==puid&&g.slot==reportedSlot)return true;
        return false;
    }
    void reset()noexcept{active_=false;owner_.clear();room_.clear();grants_.clear();host_slot_=-1;}
};
} // namespace edf6ml::admission::legacy
