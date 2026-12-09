#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include "cri_path.hpp"

namespace edf6ml::runtime {
struct ResourceSnapshot {
    std::uint64_t generation=0;
    std::vector<std::wstring> shadow_paths; // normalized lowercase logical CRI-relative paths
};

class ResourceIndex {
public:
    ResourceIndex() {
        auto s=std::make_unique<ResourceSnapshot>();
        const auto* published=s.get();
        initial_=std::move(s);
        snapshot_.store(published,std::memory_order_release);
    }

    // Startup-only single publication. Build/validate the complete immutable
    // snapshot first, then publish it atomically. The constructor snapshot and
    // the one published snapshot remain owned for the index lifetime, which
    // bounds retention to two generations and keeps lock-free readers safe.
    bool Assign(const std::vector<std::wstring>& logical_paths,std::string* error=nullptr) {
        if(assigned_){if(error)*error="resource-index-already-assigned";return false;}
        const auto* old=snapshot_.load(std::memory_order_acquire);
        auto next=std::make_unique<ResourceSnapshot>();
        next->generation=(old?old->generation:0)+1;
        next->shadow_paths.reserve(logical_paths.size());
        for(const auto& raw:logical_paths){
            std::wstring synthetic=kCriPrefix.data(); synthetic+=raw;
            auto n=NormalizeLogical(synthetic);
            if(n.empty()) { if(error)*error="unsafe-resource-path"; return false; }
            next->shadow_paths.push_back(std::move(n));
        }
        std::sort(next->shadow_paths.begin(),next->shadow_paths.end());
        auto dup=std::adjacent_find(next->shadow_paths.begin(),next->shadow_paths.end());
        if(dup!=next->shadow_paths.end()) { if(error)*error="case-fold-or-duplicate-resource-path"; return false; }
        const auto* published=next.get();
        published_=std::move(next);
        snapshot_.store(published,std::memory_order_release);
        assigned_=true;
        return true;
    }

    bool ContainsCri(std::wstring_view cri_path) const noexcept {
        if(!SafeCriPath(cri_path)) return false;
        const auto key=cri_path.substr(kCriPrefix.size());
        const auto* s=snapshot_.load(std::memory_order_acquire);
        if(!s) return false;
        auto cmp=[](std::wstring_view stored,std::wstring_view raw) noexcept {
            const std::size_t n=std::min(stored.size(),raw.size());
            for(std::size_t i=0;i<n;++i){
                const wchar_t rc=raw[i]==L'\\'?L'/':AsciiLower(raw[i]);
                if(stored[i]<rc)return -1;
                if(stored[i]>rc)return 1;
            }
            if(stored.size()<raw.size())return -1;
            if(stored.size()>raw.size())return 1;
            return 0;
        };
        auto it=std::lower_bound(s->shadow_paths.begin(),s->shadow_paths.end(),key,[&](const std::wstring& a,std::wstring_view b){return cmp(a,b)<0;});
        return it!=s->shadow_paths.end() && cmp(*it,key)==0;
    }
    std::uint64_t Generation() const noexcept {
        const auto* s=snapshot_.load(std::memory_order_acquire); return s?s->generation:0;
    }
    std::size_t Size() const noexcept {
        const auto* s=snapshot_.load(std::memory_order_acquire); return s?s->shadow_paths.size():0;
    }
private:
    std::unique_ptr<const ResourceSnapshot> initial_;
    std::unique_ptr<const ResourceSnapshot> published_;
    bool assigned_{false};
    std::atomic<const ResourceSnapshot*> snapshot_{nullptr};
};}
