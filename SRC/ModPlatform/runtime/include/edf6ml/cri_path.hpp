#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cwchar>
#include <string>
#include <string_view>
#include "edf_wstring.hpp"

namespace edf6ml::runtime {
constexpr std::wstring_view kCriPrefix=L"/cri_bind/";
constexpr std::wstring_view kShadowPrefix=L"./Mods/.edf6ml/shadow/";
constexpr std::wstring_view kLegacyModsPrefix=L"./Mods/";
static_assert(kCriPrefix.size()==10);

inline wchar_t AsciiLower(wchar_t c) noexcept {
    return (c>=L'A'&&c<=L'Z')?wchar_t(c-L'A'+L'a'):c;
}
inline bool StartsWithInsensitive(std::wstring_view a,std::wstring_view b) noexcept {
    if(a.size()<b.size()) return false;
    for(std::size_t i=0;i<b.size();++i) if(AsciiLower(a[i])!=AsciiLower(b[i])) return false;
    return true;
}
inline bool SafeCriPath(std::wstring_view p) noexcept {
    if(!StartsWithInsensitive(p,kCriPrefix)||p.size()<=kCriPrefix.size()) return false;
    const auto r=p.substr(kCriPrefix.size());
    std::size_t s=0;
    while(s<=r.size()){
        const auto q=r.find_first_of(L"/\\",s);
        const auto e=q==std::wstring_view::npos?r.size():q;
        const auto part=r.substr(s,e-s);
        if(part.empty()||part==L"."||part==L".."||part.find(L':')!=std::wstring_view::npos) return false;
        for(wchar_t c:part) if(c<0x20 || c==L'"'||c==L'<'||c==L'>'||c==L'|'||c==L'*'||c==L'?') return false;
        if(q==std::wstring_view::npos) break;
        s=q+1;
    }
    return true;
}
inline std::wstring NormalizeLogical(std::wstring_view p) {
    if(!SafeCriPath(p)) return {};
    std::wstring out; out.reserve(p.size()-kCriPrefix.size());
    for(wchar_t c:p.substr(kCriPrefix.size())) out.push_back(c==L'\\'?L'/':AsciiLower(c));
    return out;
}

// The final generated shadow lives under Mods/.edf6ml/shadow.  This prefix is
// longer than /cri_bind/, so generic shadow routing must not mutate the EDF
// string in-place.  Build the candidate into caller-owned scratch and assign it
// with EDF's native wstring assign routine (the same qualified primitive used by
// alias-free MissionPack providers).
inline bool BuildShadowCandidate(std::wstring_view cri,wchar_t* out,std::size_t cap,std::size_t& out_len) noexcept {
    out_len=0;if(!out||cap==0||!SafeCriPath(cri))return false;
    const auto tail=cri.substr(kCriPrefix.size());
    const std::size_t need=kShadowPrefix.size()+tail.size();
    if(need+1>cap)return false;
    std::wmemcpy(out,kShadowPrefix.data(),kShadowPrefix.size());
    std::wmemcpy(out+kShadowPrefix.size(),tail.data(),tail.size());
    out[need]=0;out_len=need;return true;
}

// Legacy BlueAmulet-compatible loose Mods fallback. The target prefix is three
// UTF-16 code units shorter, so move the tail left in-place and update size.
// capacity/storage ownership stay unchanged. The terminating NUL is moved too.
inline bool RewriteToLegacyMods(EdfWString* s) noexcept {
    if(!s||s->size<=kCriPrefix.size()||s->capacity<s->size) return false;
    auto* text=WstrData(s); if(!text) return false;
    const std::wstring_view original(text,s->size);
    if(!SafeCriPath(original)) return false;
    constexpr std::size_t src=kCriPrefix.size(), dst=kLegacyModsPrefix.size();
    static_assert(dst<src);
    std::wmemcpy(text,kLegacyModsPrefix.data(),dst);
    const std::size_t tail=s->size-src;
    std::wmemmove(text+dst,text+src,tail+1);
    s->size=dst+tail;
    return true;
}
}
