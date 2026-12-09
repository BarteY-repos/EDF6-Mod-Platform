#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "edf6ml/sha256_tiny.hpp"

namespace edf6ml::core::rab {
struct Entry {
    std::string name;
    std::string type_name;
    std::uint32_t hd{};
    std::uint32_t ft1{};
    std::uint32_t ft2{};
    std::uint32_t z{};
    std::vector<std::uint8_t> blob;
};
struct Archive { std::uint32_t version{}; std::vector<std::string> types; std::vector<Entry> entries; };
struct MergeResult { std::vector<std::uint8_t> bytes; std::size_t conflicts{}; std::size_t issues{}; std::size_t warnings{}; std::size_t actions{}; };

namespace detail {
inline std::uint32_t u32(const std::vector<std::uint8_t>& b,std::size_t p){if(p+4>b.size())throw std::runtime_error("RAB u32 OOB");return std::uint32_t(b[p])|(std::uint32_t(b[p+1])<<8)|(std::uint32_t(b[p+2])<<16)|(std::uint32_t(b[p+3])<<24);}
inline std::int32_t i32(const std::vector<std::uint8_t>& b,std::size_t p){return static_cast<std::int32_t>(u32(b,p));}
inline void put32(std::vector<std::uint8_t>& b,std::size_t p,std::uint32_t v){if(p+4>b.size())b.resize(p+4);b[p]=std::uint8_t(v);b[p+1]=std::uint8_t(v>>8);b[p+2]=std::uint8_t(v>>16);b[p+3]=std::uint8_t(v>>24);}
inline void puti32(std::vector<std::uint8_t>& b,std::size_t p,std::int32_t v){put32(b,p,static_cast<std::uint32_t>(v));}
inline std::uint32_t be32(const std::vector<std::uint8_t>& b,std::size_t p){if(p+4>b.size())throw std::runtime_error("RAB BE32 OOB");return (std::uint32_t(b[p])<<24)|(std::uint32_t(b[p+1])<<16)|(std::uint32_t(b[p+2])<<8)|std::uint32_t(b[p+3]);}
inline std::int32_t rel(std::size_t from,std::size_t to){const auto d=static_cast<std::int64_t>(to)-static_cast<std::int64_t>(from);if(d<INT32_MIN||d>INT32_MAX)throw std::runtime_error("RAB relative pointer OOB");return static_cast<std::int32_t>(d);}
inline void append_utf8(std::string& out,std::uint32_t cp){if(cp<=0x7f)out.push_back(char(cp));else if(cp<=0x7ff){out.push_back(char(0xc0|(cp>>6)));out.push_back(char(0x80|(cp&0x3f)));}else if(cp<=0xffff){out.push_back(char(0xe0|(cp>>12)));out.push_back(char(0x80|((cp>>6)&0x3f)));out.push_back(char(0x80|(cp&0x3f)));}else if(cp<=0x10ffff){out.push_back(char(0xf0|(cp>>18)));out.push_back(char(0x80|((cp>>12)&0x3f)));out.push_back(char(0x80|((cp>>6)&0x3f)));out.push_back(char(0x80|(cp&0x3f)));}else throw std::runtime_error("RAB UTF-16 invalid codepoint");}
inline std::string read_utf16(const std::vector<std::uint8_t>& b,std::size_t off){if(off>=b.size())throw std::runtime_error("RAB string offset OOB");std::string out;for(;;){if(off+2>b.size())throw std::runtime_error("RAB unterminated UTF-16 string");std::uint16_t w=std::uint16_t(b[off])|(std::uint16_t(b[off+1])<<8);off+=2;if(!w)break;std::uint32_t cp=w;if(w>=0xd800&&w<=0xdbff){if(off+2>b.size())throw std::runtime_error("RAB truncated UTF-16 surrogate");std::uint16_t lo=std::uint16_t(b[off])|(std::uint16_t(b[off+1])<<8);off+=2;if(lo<0xdc00||lo>0xdfff)throw std::runtime_error("RAB invalid UTF-16 surrogate");cp=0x10000u+((std::uint32_t(w-0xd800)<<10)|std::uint32_t(lo-0xdc00));}else if(w>=0xdc00&&w<=0xdfff)throw std::runtime_error("RAB stray UTF-16 surrogate");append_utf8(out,cp);}return out;}
inline std::vector<std::uint16_t> utf16(std::string_view s){std::vector<std::uint16_t> out;for(std::size_t i=0;i<s.size();){const auto c=static_cast<unsigned char>(s[i]);std::uint32_t cp=0;std::size_t n=0;if(c<0x80){cp=c;n=1;}else if((c&0xe0)==0xc0){cp=c&0x1f;n=2;}else if((c&0xf0)==0xe0){cp=c&0x0f;n=3;}else if((c&0xf8)==0xf0){cp=c&0x07;n=4;}else throw std::runtime_error("RAB invalid UTF-8");if(i+n>s.size())throw std::runtime_error("RAB truncated UTF-8");for(std::size_t j=1;j<n;++j){const auto q=static_cast<unsigned char>(s[i+j]);if((q&0xc0)!=0x80)throw std::runtime_error("RAB invalid UTF-8 continuation");cp=(cp<<6)|(q&0x3f);}if((n==2&&cp<0x80)||(n==3&&cp<0x800)||(n==4&&cp<0x10000)||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))throw std::runtime_error("RAB non-canonical UTF-8");if(cp<=0xffff)out.push_back(static_cast<std::uint16_t>(cp));else{cp-=0x10000;out.push_back(static_cast<std::uint16_t>(0xd800|(cp>>10)));out.push_back(static_cast<std::uint16_t>(0xdc00|(cp&0x3ff)));}i+=n;}return out;}
inline void append_utf16(std::vector<std::uint8_t>& b,std::string_view s){for(auto w:utf16(s)){b.push_back(std::uint8_t(w));b.push_back(std::uint8_t(w>>8));}b.push_back(0);b.push_back(0);}
inline std::string sha(const std::vector<std::uint8_t>& b){const auto h=mppp::sha256tiny::bytes(b.data(),b.size());static constexpr char d[]="0123456789abcdef";std::string o(64,'0');for(std::size_t i=0;i<32;++i){o[i*2]=d[h[i]>>4];o[i*2+1]=d[h[i]&15];}return o;}
inline bool same(const Entry* a,const Entry* b){return a&&b&&a->type_name==b->type_name&&a->hd==b->hd&&a->ft1==b->ft1&&a->ft2==b->ft2&&a->z==b->z&&a->blob==b->blob;}
inline std::uint32_t dec_size(const std::vector<std::uint8_t>& b){if(b.size()>=8&&std::memcmp(b.data(),"CMPL",4)==0)return be32(b,4);if(b.size()>UINT32_MAX)throw std::runtime_error("RAB payload too large");return static_cast<std::uint32_t>(b.size());}
}

inline Archive decode(const std::vector<std::uint8_t>& b){
    if(b.size()<0x28||std::memcmp(b.data(),"SSA\0",4)!=0)throw std::runtime_error("not an SSA/RAB container");
    Archive a;a.version=detail::u32(b,4);const auto count=detail::u32(b,20),info=detail::u32(b,24),ntypes=detail::u32(b,32),tt=detail::u32(b,36);
    if(std::uint64_t(info)+std::uint64_t(count)*0x20>b.size()) throw std::runtime_error("RAB info table OOB");
    if(std::uint64_t(tt)+std::uint64_t(ntypes)*4>b.size()) throw std::runtime_error("RAB type table OOB");
    a.types.reserve(ntypes);for(std::uint32_t i=0;i<ntypes;++i){const auto p=std::size_t(tt)+std::size_t(i)*4;const auto r=detail::i32(b,p);const auto q=static_cast<std::int64_t>(p)+r;if(q<0||std::uint64_t(q)>=b.size())throw std::runtime_error("RAB type string pointer OOB");a.types.push_back(detail::read_utf16(b,std::size_t(q)));}
    std::set<std::string> names;a.entries.reserve(count);for(std::uint32_t i=0;i<count;++i){const auto p=std::size_t(info)+std::size_t(i)*0x20;const auto nr=detail::i32(b,p);const auto cs=detail::u32(b,p+4),ti=detail::u32(b,p+8),hd=detail::u32(b,p+12),ft1=detail::u32(b,p+16),ft2=detail::u32(b,p+20),off=detail::u32(b,p+24),z=detail::u32(b,p+28);const auto nq=static_cast<std::int64_t>(p)+nr;if(nq<0||std::uint64_t(nq)>=b.size())throw std::runtime_error("RAB entry name pointer OOB");if(ti>=a.types.size())throw std::runtime_error("RAB type index OOB");if(std::uint64_t(off)+cs>b.size())throw std::runtime_error("RAB entry payload OOB");Entry e;e.name=detail::read_utf16(b,std::size_t(nq));if(!names.insert(e.name).second)throw std::runtime_error("duplicate exact RAB entry name: "+e.name);e.type_name=a.types[ti];e.hd=hd;e.ft1=ft1;e.ft2=ft2;e.z=z;e.blob.assign(b.begin()+off,b.begin()+off+cs);a.entries.push_back(std::move(e));}
    return a;
}

inline std::vector<std::uint8_t> encode(const Archive& in,bool preserve_order=false){
    std::vector<Entry> entries=in.entries;if(!preserve_order)std::sort(entries.begin(),entries.end(),[](const Entry&a,const Entry&b){if(a.type_name!=b.type_name)return a.type_name<b.type_name;return a.name<b.name;});
    std::map<std::string,std::uint32_t> type_index;for(std::uint32_t i=0;i<in.types.size();++i)if(!type_index.emplace(in.types[i],i).second)throw std::runtime_error("duplicate RAB type name");for(const auto&e:entries)if(!type_index.count(e.type_name))throw std::runtime_error("RAB entry references missing type name: "+e.type_name);
    const std::size_t count=entries.size(),ntypes=in.types.size(),info=0x28,names=info+count*0x20,tt=names+count*8,pos0=tt+ntypes*4;if(count>UINT32_MAX||ntypes>UINT32_MAX||pos0>UINT32_MAX)throw std::runtime_error("RAB table size OOB");
    struct S{std::string text;bool type;std::size_t index;};std::vector<S> strings;strings.reserve(ntypes+count);for(std::size_t i=0;i<ntypes;++i)strings.push_back({in.types[i],true,i});for(std::size_t i=0;i<count;++i)strings.push_back({entries[i].name,false,i});std::sort(strings.begin(),strings.end(),[](const S&a,const S&b){return a.text<b.text;});
    std::vector<std::size_t> type_abs(ntypes);std::map<std::string,std::size_t> name_abs;std::vector<std::uint8_t> pool;for(const auto&s:strings){const auto abs=pos0+pool.size();if(s.type)type_abs[s.index]=abs;else name_abs.emplace(s.text,abs);detail::append_utf16(pool,s.text);}const std::size_t data_start=pos0+pool.size();if(data_start>UINT32_MAX)throw std::runtime_error("RAB data offset OOB");std::vector<std::size_t> doffs;doffs.reserve(count);std::size_t cursor=data_start;std::uint32_t max_comp=0,max_dec=0;for(const auto&e:entries){doffs.push_back(cursor);cursor+=e.blob.size();if(cursor>UINT32_MAX)throw std::runtime_error("RAB output >4GiB");max_comp=std::max(max_comp,static_cast<std::uint32_t>(e.blob.size()));max_dec=std::max(max_dec,detail::dec_size(e.blob));}
    std::vector<std::uint8_t> out(data_start,0);std::memcpy(out.data(),"SSA\0",4);detail::put32(out,4,in.version);detail::put32(out,8,static_cast<std::uint32_t>(data_start));detail::put32(out,12,max_comp);detail::put32(out,16,max_dec);detail::put32(out,20,static_cast<std::uint32_t>(count));detail::put32(out,24,static_cast<std::uint32_t>(info));detail::put32(out,28,static_cast<std::uint32_t>(names));detail::put32(out,32,static_cast<std::uint32_t>(ntypes));detail::put32(out,36,static_cast<std::uint32_t>(tt));
    for(std::size_t i=0;i<count;++i){const auto p=info+i*0x20;detail::puti32(out,p,detail::rel(p,name_abs.at(entries[i].name)));detail::put32(out,p+4,static_cast<std::uint32_t>(entries[i].blob.size()));detail::put32(out,p+8,type_index.at(entries[i].type_name));detail::put32(out,p+12,entries[i].hd);detail::put32(out,p+16,entries[i].ft1);detail::put32(out,p+20,entries[i].ft2);detail::put32(out,p+24,static_cast<std::uint32_t>(doffs[i]));detail::put32(out,p+28,entries[i].z);}
    std::vector<std::size_t> byname(count);for(std::size_t i=0;i<count;++i)byname[i]=i;std::sort(byname.begin(),byname.end(),[&](auto a,auto b){return entries[a].name<entries[b].name;});for(std::size_t i=0;i<count;++i){const auto ei=byname[i],p=names+i*8;detail::puti32(out,p,detail::rel(p,name_abs.at(entries[ei].name)));detail::put32(out,p+4,static_cast<std::uint32_t>(ei));}for(std::size_t i=0;i<ntypes;++i){const auto p=tt+i*4;detail::puti32(out,p,detail::rel(p,type_abs[i]));}std::copy(pool.begin(),pool.end(),out.begin()+static_cast<std::ptrdiff_t>(pos0));for(const auto&e:entries)out.insert(out.end(),e.blob.begin(),e.blob.end());return out;
}

inline MergeResult merge(const std::vector<std::uint8_t>& base_bytes,const std::vector<std::pair<std::string,std::vector<std::uint8_t>>>& providers){
    const auto base=decode(base_bytes);std::vector<std::pair<std::string,Archive>> mods;mods.reserve(providers.size());MergeResult result;for(const auto&[label,b]:providers){auto a=decode(b);if(a.version!=base.version)++result.issues;mods.emplace_back(label,std::move(a));}
    auto model=[](const Archive&a){std::map<std::string,const Entry*> m;for(const auto&e:a.entries)m.emplace(e.name,&e);return m;};const auto bm=model(base);std::vector<std::map<std::string,const Entry*>> mm;for(const auto&[_,a]:mods)mm.push_back(model(a));std::set<std::string> names;for(const auto&[n,_]:bm)names.insert(n);for(const auto&m:mm)for(const auto&[n,_]:m)names.insert(n);std::map<std::string,Entry> final;
    for(const auto&n:names){const Entry*b=nullptr;if(auto it=bm.find(n);it!=bm.end())b=it->second;std::vector<const Entry*> changed;for(const auto&m:mm){const Entry*s=nullptr;if(auto it=m.find(n);it!=m.end())s=it->second;const bool ch=(!b&&s)||(b&&!s)||(b&&s&&!detail::same(b,s));if(ch)changed.push_back(s);}if(changed.empty()){if(b)final.emplace(n,*b);continue;}const Entry*first=changed.front();bool same=true;for(auto*s:changed)if(!((!first&&!s)||(first&&s&&detail::same(first,s)))){same=false;break;}if(same){if(first)final[n]=*first;++result.actions;continue;}++result.conflicts;if(b)final[n]=*b;}
    std::map<std::string,std::vector<std::string>> cf;for(const auto&[n,_]:final){std::string k=n;for(auto&c:k)if(c>='A'&&c<='Z')c=char(c+32);cf[k].push_back(n);}for(const auto&[_,v]:cf)if(v.size()>1)++result.warnings;
    Archive out;out.version=base.version;out.types=base.types;for(const auto&[_,a]:mods)for(const auto&t:a.types)if(std::find(out.types.begin(),out.types.end(),t)==out.types.end())out.types.push_back(t);for(const auto&[_,e]:final)out.entries.push_back(e);result.bytes=encode(out,false);const auto rt=encode(decode(result.bytes),true);if(rt!=result.bytes)throw std::runtime_error("RAB fixed-point rebuild mismatch");return result;
}
}
