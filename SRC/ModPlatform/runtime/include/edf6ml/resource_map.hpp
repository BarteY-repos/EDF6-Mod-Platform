#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "cri_path.hpp"

namespace edf6ml::runtime {
struct ResourceRoute { std::wstring logical; std::wstring target; };
struct ResourceMapSnapshot { std::uint64_t generation{};std::vector<ResourceRoute> routes; };
class ResourceMap {
public:
    ResourceMap(){auto s=std::make_unique<ResourceMapSnapshot>();const auto*p=s.get();initial_=std::move(s);snapshot_.store(p,std::memory_order_release);}
    bool Assign(const std::vector<ResourceRoute>& routes,std::string*error=nullptr){
        if(assigned_){if(error)*error="resource-map-already-assigned";return false;}
        auto next=std::make_unique<ResourceMapSnapshot>();const auto*old=snapshot_.load(std::memory_order_acquire);next->generation=(old?old->generation:0)+1;next->routes.reserve(routes.size());
        for(const auto&r:routes){std::wstring synthetic=kCriPrefix.data();synthetic+=r.logical;auto n=NormalizeLogical(synthetic);if(n.empty()||r.target.empty()){if(error)*error="unsafe-resource-route";return false;}next->routes.push_back({std::move(n),r.target});}
        std::sort(next->routes.begin(),next->routes.end(),[](const auto&a,const auto&b){return a.logical<b.logical;});
        auto dup=std::adjacent_find(next->routes.begin(),next->routes.end(),[](const auto&a,const auto&b){return a.logical==b.logical;});if(dup!=next->routes.end()){if(error)*error="case-fold-or-duplicate-resource-route";return false;}
        const auto*p=next.get();published_=std::move(next);snapshot_.store(p,std::memory_order_release);assigned_=true;return true;
    }
    const std::wstring* ResolveCri(std::wstring_view cri)const noexcept{
        if(!SafeCriPath(cri))return nullptr;
        const auto key=cri.substr(kCriPrefix.size());
        const auto*s=snapshot_.load(std::memory_order_acquire);
        if(!s)return nullptr;
        auto cmp=[](std::wstring_view a,std::wstring_view raw)noexcept{const auto n=std::min(a.size(),raw.size());for(std::size_t i=0;i<n;++i){const wchar_t rc=raw[i]==L'\\'?L'/':AsciiLower(raw[i]);if(a[i]<rc)return -1;if(a[i]>rc)return 1;}if(a.size()<raw.size())return -1;if(a.size()>raw.size())return 1;return 0;};
        auto it=std::lower_bound(s->routes.begin(),s->routes.end(),key,[&](const ResourceRoute&a,std::wstring_view b){return cmp(a.logical,b)<0;});if(it==s->routes.end()||cmp(it->logical,key)!=0)return nullptr;return &it->target;
    }
    std::size_t Size()const noexcept{const auto*s=snapshot_.load(std::memory_order_acquire);return s?s->routes.size():0;}
    std::uint64_t Generation()const noexcept{const auto*s=snapshot_.load(std::memory_order_acquire);return s?s->generation:0;}
private:
    std::unique_ptr<const ResourceMapSnapshot> initial_;std::unique_ptr<const ResourceMapSnapshot> published_;bool assigned_{};std::atomic<const ResourceMapSnapshot*> snapshot_{nullptr};
};
}
