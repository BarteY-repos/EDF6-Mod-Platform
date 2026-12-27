#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>
#include "edf6ml/patch_executor.hpp"
#include "edf6ml/patcher_legacy_parser.hpp"

// Patcher.log lines in the wording of BlueAmulet's Patcher 1.1.2. Other mods read them to find
// where a patch's alloc blocks and labels ended up, so the wording, the number formats and the
// order of the lines are a contract. The label of an alloc is not logged: readers pair the lines
// with the alloc commands of the .txt by order and size, so the size is printed as the .txt has it.
namespace edf6ml::patcher::logcompat {

struct Span { std::uintptr_t start=0; std::size_t size=0; };

inline std::string Pointer(std::uintptr_t p) {
    char b[24];std::snprintf(b,sizeof(b),"%016llX",static_cast<unsigned long long>(p));return b;
}
inline std::string Hex(std::uint64_t v) {
    char b[24];std::snprintf(b,sizeof(b),"%llX",static_cast<unsigned long long>(v));return b;
}

// BlueAmulet joins a write only with the one right before it, never with an earlier one.
inline bool Spans(const FilePlan& plan,const Callbacks& cb,const std::vector<void*>& allocs,std::vector<Span>& out) {
    out.clear();
    for(const auto& w:plan.writes) {
        std::uintptr_t at=0;if(!Resolve(w.address,cb,allocs,at)) return false;
        const std::size_t size=Width(w.kind,w);
        if(!out.empty()) {
            auto& last=out.back();const auto end=last.start+last.size;
            if(last.start<=at&&end>=at+size) continue;
            if(last.start<=at&&at<=end) {last.size=std::size_t(at-last.start)+size;continue;}
        }
        out.push_back({at,size});
    }
    return true;
}

// The AOB and alloc lines of one file. allocs may be shorter than the plan (file not applied):
// an alloc without an address gets no line.
inline std::vector<std::string> SymbolLines(const legacy::ParseResult& parsed,const std::vector<void*>& allocs) {
    std::vector<std::string> out;
    for(const auto& s:parsed.symbols) {
        if(!s.is_alloc) out.push_back("AOB scan found "+s.name+" at "+Hex(s.value));
        else if(s.value<allocs.size()&&allocs[std::size_t(s.value)])
            out.push_back("Allocated "+s.size_text+" bytes at "+Pointer(reinterpret_cast<std::uintptr_t>(allocs[std::size_t(s.value)])));
    }
    return out;
}

inline std::vector<std::string> WriteLines(const FilePlan& plan,const Callbacks& cb,const std::vector<void*>& allocs,
                                           std::string_view module_name,std::size_t module_size) {
    std::vector<Span> spans;std::vector<std::string> out;
    if(!Spans(plan,cb,allocs,spans)) return out;
    for(const auto& s:spans) {
        const bool inside=s.start>=cb.module_base&&s.start-cb.module_base<module_size;
        out.push_back("Patching "+std::to_string(s.size)+" bytes at "+
            (inside?std::string(module_name)+"+"+Hex(s.start-cb.module_base):Pointer(s.start)));
    }
    if(out.empty()) out.push_back("No patches found in file");
    return out;
}

} // namespace edf6ml::patcher::logcompat
