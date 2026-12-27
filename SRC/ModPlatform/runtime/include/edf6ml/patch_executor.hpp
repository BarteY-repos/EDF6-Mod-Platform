#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace edf6ml::patcher {

enum class BaseKind : std::uint8_t { None, Module, Allocation };
enum class WriteKind : std::uint8_t { Raw, Rel32, Rel64, Abs64 };
struct Expr { BaseKind kind=BaseKind::None; std::uint64_t base=0; std::int64_t delta=0; };
struct Allocation { std::uint32_t id=0; std::uint64_t size=0; Expr near_expr{}; };
struct WriteOp { Expr address{}; WriteKind kind=WriteKind::Raw; std::vector<std::uint8_t> raw; Expr target{}; };
struct FilePlan { std::string name; std::vector<Allocation> allocations; std::vector<WriteOp> writes; };
struct PatchPlan { std::uint32_t edf_timestamp=0; std::uint32_t edf_size=0; std::string edf_sha256; std::vector<FilePlan> files; };

struct Callbacks {
    void* ctx{};
    std::uintptr_t module_base{};
    void* (*alloc)(void*, std::size_t, std::uintptr_t near_address){};
    void (*free_alloc)(void*, void*){};
    bool (*read)(void*, std::uintptr_t, void*, std::size_t){};
    bool (*write)(void*, std::uintptr_t, const void*, std::size_t){};
};
struct FileResult { bool ok=false; std::string error; std::size_t allocation_count=0; std::size_t write_region_count=0; std::vector<void*> allocations; };

inline bool HexDecode(std::string_view s,std::vector<std::uint8_t>& out){
    if(s.size()%2)return false;
    out.clear();out.reserve(s.size()/2);
    auto n=[](char c)->int{if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;};
    for(std::size_t i=0;i<s.size();i+=2){int a=n(s[i]),b=n(s[i+1]);if(a<0||b<0)return false;out.push_back(std::uint8_t((a<<4)|b));}return true;
}
inline bool HexName(std::string_view s,std::string& out){std::vector<std::uint8_t>b;if(!HexDecode(s,b))return false;out.assign(reinterpret_cast<const char*>(b.data()),b.size());return true;}
inline bool ParseBaseKind(const std::string& s,BaseKind& k){if(s=="N")k=BaseKind::None;else if(s=="M")k=BaseKind::Module;else if(s=="A")k=BaseKind::Allocation;else return false;return true;}
inline bool ParseU64(const std::string& s,std::uint64_t& v){try{std::size_t n=0;v=std::stoull(s,&n,10);return n==s.size();}catch(...){return false;}}
inline bool ParseI64(const std::string& s,std::int64_t& v){try{std::size_t n=0;v=std::stoll(s,&n,10);return n==s.size();}catch(...){return false;}}
inline bool ParseHexU32(const std::string& s,std::uint32_t& v){try{std::size_t n=0;auto x=std::stoull(s,&n,16);if(n!=s.size()||x>0xffffffffull)return false;v=std::uint32_t(x);return true;}catch(...){return false;}}

inline bool ParsePlan(std::string_view text,PatchPlan& out,std::string* error=nullptr){
    auto fail=[&](std::string s){if(error)*error=std::move(s);return false;};out=PatchPlan{};
    std::istringstream in{std::string(text)};std::string line;if(!std::getline(in,line)||line!="EDF6ML_PATCH_PLAN_V1")return fail("bad-magic");
    FilePlan* cur=nullptr;bool got_ts=false,got_sz=false,got_sha=false,got_eof=false;
    while(std::getline(in,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line.empty())continue;
        if(got_eof)return fail("trailing-data");
        std::istringstream ls(line);std::string op;ls>>op;auto extra=[&](){std::string x;return bool(ls>>x);};
        if(op=="EDF_TIMESTAMP"){std::string x;if(!(ls>>x)||!ParseHexU32(x,out.edf_timestamp)||extra())return fail("bad-timestamp");got_ts=true;}
        else if(op=="EDF_SIZE"){std::string x;if(!(ls>>x)||!ParseHexU32(x,out.edf_size)||extra())return fail("bad-size");got_sz=true;}
        else if(op=="EDF_SHA256"){if(!(ls>>out.edf_sha256)||out.edf_sha256.size()!=64||extra())return fail("bad-sha");got_sha=true;}
        else if(op=="FILE"){
            if(cur)return fail("nested-file");
            std::string hx,name;if(!(ls>>hx)||!HexName(hx,name)||extra())return fail("bad-file-name");out.files.push_back({});cur=&out.files.back();cur->name=std::move(name);
        } else if(op=="ALLOC"){
            if(!cur)return fail("alloc-outside-file");
            std::string sid,ssize,sk,sb,sd;if(!(ls>>sid>>ssize>>sk>>sb>>sd))return fail("bad-alloc");
            std::uint64_t id=0,size=0,base=0;std::int64_t delta=0;BaseKind k{};if(!ParseU64(sid,id)||id>0xffffffffull||!ParseU64(ssize,size)||size==0||size>std::numeric_limits<std::size_t>::max()||!ParseBaseKind(sk,k)||!ParseU64(sb,base)||!ParseI64(sd,delta)||extra())return fail("bad-alloc-values");
            if(k==BaseKind::Allocation&&base>=id)return fail("alloc-forward-reference");
            cur->allocations.push_back({std::uint32_t(id),size,{k,base,delta}});
        } else if(op=="WRITE"){
            if(!cur)return fail("write-outside-file");
            std::string ak,ab,ad,wk;if(!(ls>>ak>>ab>>ad>>wk))return fail("bad-write");
            BaseKind k{};std::uint64_t base=0;std::int64_t delta=0;if(!ParseBaseKind(ak,k)||k==BaseKind::None||!ParseU64(ab,base)||!ParseI64(ad,delta))return fail("bad-write-address");WriteOp w{};w.address={k,base,delta};
            if(wk=="RAW"){std::string hx;if(!(ls>>hx)||!HexDecode(hx,w.raw)||w.raw.empty()||extra())return fail("bad-raw");w.kind=WriteKind::Raw;}
            else {std::string tk,tb,td;if(!(ls>>tk>>tb>>td)||extra())return fail("bad-pointer");BaseKind kt{};std::uint64_t bt=0;std::int64_t dt=0;if(!ParseBaseKind(tk,kt)||kt==BaseKind::None||!ParseU64(tb,bt)||!ParseI64(td,dt))return fail("bad-pointer-target");w.target={kt,bt,dt};if(wk=="REL32")w.kind=WriteKind::Rel32;else if(wk=="REL64")w.kind=WriteKind::Rel64;else if(wk=="ABS64")w.kind=WriteKind::Abs64;else return fail("unknown-write-kind");}
            cur->writes.push_back(std::move(w));
        } else if(op=="END"){if(!cur||extra())return fail("end-without-file");cur=nullptr;}
        else if(op=="EOF"){if(cur||extra())return fail("unterminated-file");got_eof=true;}
        else return fail("unknown-line-op:"+op);
    }
    if(cur)return fail("unterminated-file");
    if(!got_eof)return fail("missing-eof");
    if(!got_ts||!got_sz||!got_sha)return fail("missing-header-field");
    return true;
}

inline bool AddSigned(std::uintptr_t base,std::int64_t d,std::uintptr_t& out){
    if(d>=0){auto u=std::uint64_t(d);if(base>std::numeric_limits<std::uintptr_t>::max()-u)return false;out=base+std::uintptr_t(u);return true;}
    auto u=std::uint64_t(-(d+1))+1;if(base<u)return false;out=base-std::uintptr_t(u);return true;
}
inline bool Resolve(const Expr& e,const Callbacks& cb,const std::vector<void*>& allocs,std::uintptr_t& out){
    std::uintptr_t b=0;if(e.kind==BaseKind::Module){if(cb.module_base>std::numeric_limits<std::uintptr_t>::max()-e.base)return false;b=cb.module_base+std::uintptr_t(e.base);}else if(e.kind==BaseKind::Allocation){if(e.base>=allocs.size()||!allocs[std::size_t(e.base)])return false;b=reinterpret_cast<std::uintptr_t>(allocs[std::size_t(e.base)]);}else {out=0;return true;}return AddSigned(b,e.delta,out);
}
inline std::size_t Width(WriteKind k,const WriteOp& w){return k==WriteKind::Raw?w.raw.size():(k==WriteKind::Rel32?4:8);}
inline bool Encode(const WriteOp& w,const Callbacks& cb,const std::vector<void*>& allocs,std::uintptr_t address,std::vector<std::uint8_t>& bytes,std::string& err){
    if(w.kind==WriteKind::Raw){bytes=w.raw;return true;}std::uintptr_t target=0;if(!Resolve(w.target,cb,allocs,target)){err="unresolved-target";return false;}
    const std::size_t width=Width(w.kind,w);if(width>std::numeric_limits<std::uintptr_t>::max()-address){err="write-range";return false;}bytes.assign(width,0);
    if(w.kind==WriteKind::Abs64){std::uint64_t v=std::uint64_t(target);std::memcpy(bytes.data(),&v,8);return true;}
    const std::uintptr_t next=address+width;
    if(w.kind==WriteKind::Rel32){
        std::int64_t d=0;if(target>=next){auto u=std::uint64_t(target-next);if(u>std::uint64_t(std::numeric_limits<std::int32_t>::max())){err="rel32-range";return false;}d=std::int64_t(u);}else{auto u=std::uint64_t(next-target);if(u>std::uint64_t(std::numeric_limits<std::int32_t>::max())+1ull){err="rel32-range";return false;}d=-std::int64_t(u);}
        auto v=std::int32_t(d);std::memcpy(bytes.data(),&v,4);return true;
    }
    // x86-64 rel64 is represented as a signed 64-bit displacement from end.
    std::uint64_t u=target>=next?std::uint64_t(target-next):std::uint64_t(next-target);if(u>std::uint64_t(std::numeric_limits<std::int64_t>::max())){err="rel64-range";return false;}std::int64_t d=target>=next?std::int64_t(u):-std::int64_t(u);std::memcpy(bytes.data(),&d,8);return true;
}

struct Region { std::uintptr_t start=0; std::vector<std::uint8_t> bytes; std::vector<std::uint8_t> original; bool is_module{}; };
inline FileResult ExecuteFile(const FilePlan& plan,const Callbacks& cb){
    FileResult r{};if(!cb.alloc||!cb.free_alloc||!cb.read||!cb.write||!cb.module_base){r.error="callbacks";return r;}
    std::vector<void*> allocs;allocs.reserve(plan.allocations.size());
    auto cleanup=[&]{for(auto it=allocs.rbegin();it!=allocs.rend();++it)if(*it)cb.free_alloc(cb.ctx,*it);};
    for(std::size_t i=0;i<plan.allocations.size();++i){const auto&a=plan.allocations[i];if(a.id!=i){r.error="allocation-id-order";cleanup();return r;}std::uintptr_t near_address=0;if(a.near_expr.kind!=BaseKind::None&&!Resolve(a.near_expr,cb,allocs,near_address)){r.error="allocation-near";cleanup();return r;}void*p=cb.alloc(cb.ctx,std::size_t(a.size),near_address);if(!p){r.error="allocation-failed";cleanup();return r;}allocs.push_back(p);}
    // Byte-level consolidation preserves sequential legacy semantics: later writes
    // in the same file override earlier overlapping bytes before first mutation.
    struct ByteWrite{std::uintptr_t a;std::uint8_t b;bool is_module;};std::vector<ByteWrite> bw;
    for(const auto&w:plan.writes){std::uintptr_t a=0;if(!Resolve(w.address,cb,allocs,a)){r.error="write-address";cleanup();return r;}std::vector<std::uint8_t>b;std::string e;if(!Encode(w,cb,allocs,a,b,e)){r.error=e;cleanup();return r;}if(b.size()>std::numeric_limits<std::uintptr_t>::max()-a){r.error="write-range";cleanup();return r;}for(std::size_t i=0;i<b.size();++i){auto addr=a+i;auto it=std::find_if(bw.begin(),bw.end(),[&](const ByteWrite&x){return x.a==addr;});if(it==bw.end())bw.push_back({addr,b[i],w.address.kind==BaseKind::Module});else {it->b=b[i];it->is_module=(w.address.kind==BaseKind::Module);}}}
    std::sort(bw.begin(),bw.end(),[](auto&a,auto&b){return a.a<b.a;});std::vector<Region> regions;
    for(const auto&x:bw){if(regions.empty()||regions.back().start+regions.back().bytes.size()!=x.a)regions.push_back({x.a,{x.b},{},x.is_module});else regions.back().bytes.push_back(x.b);}
    // Commit patched allocated code before any original EDF.dll entrypoint is
    // redirected. Never expose a jump to an uninitialized trampoline while
    // the game may be preparing its mission script runtime.
    std::stable_partition(regions.begin(),regions.end(),[](const Region&r){return !r.is_module;});
    // Pre-read every destination before the first write. Failure => no mutation.
    for(auto&g:regions){g.original.resize(g.bytes.size());if(!cb.read(cb.ctx,g.start,g.original.data(),g.original.size())){r.error="pre-read";cleanup();return r;}}
    auto restore_region=[&](Region&g){
        if(!cb.write(cb.ctx,g.start,g.original.data(),g.original.size()))return false;
        std::vector<std::uint8_t> verify(g.original.size());
        if(!cb.read(cb.ctx,g.start,verify.data(),verify.size()))return false;
        return verify==g.original;
    };
    std::size_t committed=0;
    for(;committed<regions.size();++committed){
        auto&g=regions[committed];
        std::vector<std::uint8_t> written(g.bytes.size());
        const bool wrote=cb.write(cb.ctx,g.start,g.bytes.data(),g.bytes.size());
        const bool verified=wrote && cb.read(cb.ctx,g.start,written.data(),written.size()) && written==g.bytes;
        if(!verified){
            // A platform callback may report failure after partially mutating a
            // region (for example if protection restoration failed). Restore
            // the current region as well as all previously committed regions,
            // and prove the byte rollback before releasing injected allocations.
            bool rollback_ok=restore_region(g);
            while(committed>0){--committed;auto&prev=regions[committed];if(!restore_region(prev))rollback_ok=false;}
            if(!rollback_ok){
                // Keep allocations resident: a partially-restored module may
                // still contain a reference to injected code/data. Leaking on
                // this fatal path is safer than creating a dangling target.
                r.error="write-failed-rollback-incomplete";
                r.allocation_count=allocs.size();
                r.write_region_count=regions.size();
                return r;
            }
            r.error="write-failed-rolled-back";cleanup();return r;
        }
    }
    r.ok=true;r.allocation_count=allocs.size();r.write_region_count=regions.size();r.allocations=allocs;
    // Successful allocations intentionally remain resident for injected code/data.
    return r;
}


// One atomic owner-level commit. FilePlan allocation IDs are local to each
// source file; remap every allocation expression before merging. The executor
// will pre-read every destination, perform all writes as one transaction and
// restore them all if any write fails. This is NOT a process-wide sandbox.
inline bool MergeFilesAtomic(const std::vector<FilePlan>& files,FilePlan& output,std::string&error){
    output=FilePlan{};output.name="scoped-owner-atomic";
    struct Interval{std::uint64_t first,last;std::size_t file;};
    std::vector<Interval> ranges;
    for(std::size_t f=0;f<files.size();++f){
        const auto&file=files[f];
        const auto shift=output.allocations.size();
        if(shift>UINT32_MAX-file.allocations.size()){error="too many allocations";return false;}
        auto adjust=[&](Expr e)->Expr{
            if(e.kind==BaseKind::Allocation)e.base+=shift;
            return e;
        };
        for(std::size_t i=0;i<file.allocations.size();++i){
            auto a=file.allocations[i];
            if(a.id!=i){error="source allocation ids out of order";return false;}
            a.id=std::uint32_t(i+shift);a.near_expr=adjust(a.near_expr);
            output.allocations.push_back(std::move(a));
        }
        for(auto w:file.writes){
            if(w.address.kind==BaseKind::Module){
                std::uint64_t off=w.address.base;
                if(w.address.delta>=0){auto d=std::uint64_t(w.address.delta);if(off>UINT64_MAX-d){error="module address overflow";return false;}off+=d;}
                else {auto d=std::uint64_t(-(w.address.delta+1))+1;if(off<d){error="module address underflow";return false;}off-=d;}
                const auto length=Width(w.kind,w);
                if(!length||off>UINT64_MAX-length){error="module write span overflow";return false;}
                for(const auto& prev:ranges)if(prev.file!=f && off<prev.last && prev.first<off+length){
                    error="overlapping module code writes across files";return false;
                }
                ranges.push_back({off,off+length,f});
            }
            w.address=adjust(w.address);w.target=adjust(w.target);
            output.writes.push_back(std::move(w));
        }
    }
    return true;
}
} // namespace edf6ml::patcher
