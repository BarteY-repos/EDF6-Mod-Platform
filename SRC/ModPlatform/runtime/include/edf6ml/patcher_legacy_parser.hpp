#pragma once
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>
#include "edf6ml/patch_executor.hpp"

namespace edf6ml::patcher::legacy {

// An aob or alloc in file order. value: RVA of the hit, or index into FilePlan::allocations.
struct Symbol { bool is_alloc=false; std::string name; std::uint64_t value=0; std::string size_text; };
struct ParseResult {
    bool ok=false;
    std::string error;
    std::size_t line=0;
    std::size_t aob_count=0;
    std::unordered_map<std::string,Expr> labels;
    std::vector<Symbol> symbols;
};
struct PatternByte { std::uint8_t value=0,mask=0; };

inline bool Ws(char c) { return c==' '||c=='\t'||c=='\n'||c=='\v'||c=='\f'||c=='\r'; }
inline void LTrim(std::string& s) { auto i=std::find_if_not(s.begin(),s.end(),Ws);s.erase(s.begin(),i); }
inline void RTrim(std::string& s) { auto i=std::find_if_not(s.rbegin(),s.rend(),Ws).base();s.erase(i,s.end()); }
inline void Trim(std::string& s) { LTrim(s);RTrim(s); }
inline bool ValidLabel(std::string_view s) {
    if(s.empty()) return false;
    for(char c:s) if(Ws(c)||c==':'||c=='-'||c=='+') return false;
    return true;
}
inline int Nib(char c) {
    if(c=='?') return -2;
    if(c>='0'&&c<='9') return c-'0';
    if(c>='a'&&c<='f') return c-'a'+10;
    if(c>='A'&&c<='F') return c-'A'+10;
    return -1;
}
inline bool ParsePattern(std::string_view s,std::vector<PatternByte>& out) {
    std::string c;
    for(char x:s) if(!Ws(x)) c.push_back(x);
    if(c.empty()||c.size()%2) return false;
    out.clear();out.reserve(c.size()/2);
    for(std::size_t i=0;i<c.size();i+=2) {
        int a=Nib(c[i]),b=Nib(c[i+1]);
        if(a==-1||b==-1) return false;
        PatternByte p{};
        if(a>=0){p.value|=std::uint8_t(a<<4);p.mask|=0xf0;}
        if(b>=0){p.value|=std::uint8_t(b);p.mask|=0x0f;}
        out.push_back(p);
    }
    return true;
}
inline bool FindPatternFirst(const std::uint8_t* data,std::size_t size,const std::vector<PatternByte>& p,std::size_t& hit) {
    if(!data||p.empty()||p.size()>size) return false;
    for(std::size_t i=0;i+p.size()<=size;++i) {
        bool ok=true;
        for(std::size_t j=0;j<p.size();++j) {
            if((data[i+j]&p[j].mask)!=(p[j].value&p[j].mask)){ok=false;break;}
        }
        if(ok){hit=i;return true;}
    }
    return false;
}
inline bool ParseHexU64(std::string_view s,std::uint64_t& out) {
    if(s.empty()) return false;
    std::string z(s);char* e=nullptr;errno=0;
    auto v=std::strtoull(z.c_str(),&e,16);
    if(errno||e!=z.c_str()+z.size()) return false;
    out=v;return true;
}
inline bool ParseAutoU64(std::string_view s,std::uint64_t& out) {
    if(s.empty()||s.front()=='-') return false;
    std::string z(s);char* e=nullptr;errno=0;
    auto v=std::strtoull(z.c_str(),&e,0);
    if(errno||e!=z.c_str()+z.size()) return false;
    out=v;return true;
}
inline bool AddDelta(Expr base,std::int64_t d,Expr& out) {
    if((d>0&&base.delta>std::numeric_limits<std::int64_t>::max()-d)||
       (d<0&&base.delta<std::numeric_limits<std::int64_t>::min()-d)) return false;
    base.delta+=d;out=base;return true;
}
inline bool ParseAddress(std::string s,const std::unordered_map<std::string,Expr>& labels,Expr& out) {
    std::size_t pos=s.find('+');bool neg=false;
    if(pos==std::string::npos){pos=s.find('-');neg=pos!=std::string::npos;}
    std::string b=s,off;
    if(pos!=std::string::npos){b=s.substr(0,pos);off=s.substr(pos+1);RTrim(b);LTrim(off);}
    for(char c:b) if(Ws(c)) return false;
    auto it=labels.find(b);Expr base{};
    if(it!=labels.end()) base=it->second;
    else {
        std::uint64_t v=0;
        if(!ParseHexU64(b,v)) return false;
        base={BaseKind::Module,v,0};
    }
    if(off.empty()){out=base;return true;}
    std::uint64_t u=0;
    if(!ParseHexU64(off,u)||u>std::uint64_t(std::numeric_limits<std::int64_t>::max())) return false;
    return AddDelta(base,neg?-std::int64_t(u):std::int64_t(u),out);
}
inline bool Advance(Expr& e,std::size_t n) {
    if(n>std::size_t(std::numeric_limits<std::int64_t>::max())) return false;
    Expr x{};if(!AddDelta(e,std::int64_t(n),x)) return false;e=x;return true;
}
inline bool Raw(std::string_view s,std::vector<std::uint8_t>& out) {
    std::string c;for(char x:s) if(!Ws(x)&&x!='['&&x!=']') c.push_back(x);
    return HexDecode(c,out);
}
inline bool ParseIntValue(const std::string& typ,const std::string& v,std::vector<std::uint8_t>& out) {
    if(typ.size()<2) return false;
    char k=typ[0];int bits=0;
    try{bits=std::stoi(typ.substr(1));}catch(...){return false;}
    if(bits!=8&&bits!=16&&bits!=32&&bits!=64) return false;
    const std::size_t n=std::size_t(bits/8);out.assign(n,0);char* e=nullptr;errno=0;
    if(k=='u') {
        if(!v.empty()&&v[0]=='-') return false;
        unsigned long long x=std::strtoull(v.c_str(),&e,0);
        if(errno||e!=v.c_str()+v.size()) return false;
        const unsigned long long max=(bits==64)?~0ull:((1ull<<bits)-1);
        if(x>max) return false;
        std::memcpy(out.data(),&x,n);return true;
    }
    long long x=std::strtoll(v.c_str(),&e,0);
    if(errno||e!=v.c_str()+v.size()) return false;
    long long lo=bits==64?std::numeric_limits<long long>::min():-(1ll<<(bits-1));
    long long hi=bits==64?std::numeric_limits<long long>::max():((1ll<<(bits-1))-1);
    if(k=='p') lo=0; else if(k=='n') hi=0; else if(k!='s') return false;
    if(x<lo||x>hi) return false;
    std::memcpy(out.data(),&x,n);return true;
}

inline ParseResult Parse(std::string_view text,std::string name,const std::uint8_t* module,std::size_t module_size,FilePlan& plan) {
    ParseResult rr{};plan=FilePlan{};plan.name=std::move(name);
    std::unordered_map<std::string,Expr> labels;
    Expr current{BaseKind::Module,0,0};
    std::istringstream in{std::string(text)};std::string line;std::size_t ln=0;
    auto fail=[&](std::string e){rr.error=std::move(e);rr.line=ln;return rr;};
    while(std::getline(in,line)) {
        ++ln;
        if(!line.empty()&&line.back()=='\r') line.pop_back();
        auto sc=line.find(';');if(sc!=std::string::npos) line.resize(sc);
        Trim(line);if(line.empty()) continue;
        std::string data=line;
        auto col=line.find(':');
        if(col!=std::string::npos) {
            std::string pre=line.substr(0,col);RTrim(pre);
            bool hasws=std::any_of(pre.begin(),pre.end(),Ws);
            if(!hasws) {
                if(!ParseAddress(pre,labels,current)) return fail("invalid-address:"+pre);
                data=line.substr(col+1);LTrim(data);
            }
        }
        if(data.empty()) continue;
        auto si=std::find_if(data.begin(),data.end(),Ws);
        std::string command(data.begin(),si),arg;
        if(si!=data.end()){arg.assign(si+1,data.end());LTrim(arg);}
        if(command=="aob") {
            auto sp=std::find_if(arg.begin(),arg.end(),Ws);
            if(arg.empty()||sp==arg.end()) return fail("aob-args");
            std::string sym(arg.begin(),sp),pat(sp+1,arg.end());LTrim(pat);
            if(!ValidLabel(sym)) return fail("aob-label");
            std::vector<PatternByte> pv;if(!ParsePattern(pat,pv)) return fail("aob-pattern");
            std::size_t hit=0;if(!FindPatternFirst(module,module_size,pv,hit)) return fail("aob-not-found:"+sym);
            labels[sym]={BaseKind::Module,std::uint64_t(hit),0};++rr.aob_count;rr.symbols.push_back({false,sym,std::uint64_t(hit),{}});continue;
        }
        if(command=="alloc") {
            std::istringstream as(arg);std::vector<std::string> a;std::string q;while(as>>q)a.push_back(q);
            if(a.size()<2||a.size()>3||!ValidLabel(a[0])) return fail("alloc-args");
            std::uint64_t sz=0;
            // BlueAmulet Patcher 1.1.2 uses strtoull(..., 0): plain digits are decimal,
            // while 0x-prefixed values are hexadecimal. Preserve that drop-in contract.
            if(!ParseAutoU64(a[1],sz)||sz==0) return fail("alloc-size");
            Expr near_expr{BaseKind::Module,0,0};
            if(a.size()==3&&!ParseAddress(a[2],labels,near_expr)) return fail("alloc-target");
            std::uint32_t id=std::uint32_t(plan.allocations.size());
            plan.allocations.push_back({id,sz,near_expr});labels[a[0]]={BaseKind::Allocation,id,0};rr.symbols.push_back({true,a[0],id,a[1]});continue;
        }
        if(command=="label") {
            if(!ValidLabel(arg)) return fail("label");
            labels[arg]=current;
            continue;
        }
        WriteOp w{};w.address=current;std::size_t width=0;auto bang=data.find('!');
        if(bang!=std::string::npos) {
            std::string typ=data.substr(0,bang),val=data.substr(bang+1);RTrim(typ);LTrim(val);
            if(val.empty()) return fail("typed-empty");
            if(typ=="float"||typ=="f32") {
                char* e=nullptr;errno=0;float x=std::strtof(val.c_str(),&e);
                if(errno||e!=val.c_str()+val.size()) return fail("float");
                w.kind=WriteKind::Raw;w.raw.resize(4);std::memcpy(w.raw.data(),&x,4);width=4;
            } else if(typ=="double"||typ=="f64") {
                char* e=nullptr;errno=0;double x=std::strtod(val.c_str(),&e);
                if(errno||e!=val.c_str()+val.size()) return fail("double");
                w.kind=WriteKind::Raw;w.raw.resize(8);std::memcpy(w.raw.data(),&x,8);width=8;
            } else if(typ=="rel32"||typ=="rel64"||typ=="abs64") {
                if(!ParseAddress(val,labels,w.target)) return fail("pointer-target");
                w.kind=typ=="rel32"?WriteKind::Rel32:(typ=="rel64"?WriteKind::Rel64:WriteKind::Abs64);
                width=typ=="rel32"?4:8;
            } else {
                if(!ParseIntValue(typ,val,w.raw)) return fail("integer");
                w.kind=WriteKind::Raw;width=w.raw.size();
            }
        } else {
            if(!Raw(data,w.raw)) return fail("raw");
            if(w.raw.empty()) continue;
            w.kind=WriteKind::Raw;width=w.raw.size();
        }
        plan.writes.push_back(std::move(w));
        if(!Advance(current,width)) return fail("address-overflow");
    }
    rr.labels=std::move(labels);rr.ok=true;return rr;
}

} // namespace edf6ml::patcher::legacy
