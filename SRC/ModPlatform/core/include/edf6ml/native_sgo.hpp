#pragma once
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "edf6ml/native_base64.hpp"
#include "edf6ml/native_json.hpp"
#include "edf6ml/sha256_tiny.hpp"

namespace edf6ml::core::sgo {

struct Node {
    enum class Type : std::uint32_t { Ptr=0, Int=1, Float=2, String=3, Extra=4, Extra5=5 };
    std::string name;
    Type type{Type::Int};
    std::int32_t int_value{};
    float float_value{};
    std::string string_value;
    std::vector<std::uint8_t> extra_value;
    std::vector<Node> children;
};

struct Document {
    // SGOTT represents the compact 2017 header as the synthetic version 0xEDF2017.
    // Standard SGO headers preserve their on-disk version word (normally 0x0102).
    std::uint32_t version{0x0102};
    bool big_endian{false};
    bool header_2017{false};
    std::vector<Node> variables;
};

struct Conflict {
    std::string path;
    std::string note;
    std::vector<std::size_t> differing_variants;
};

namespace detail {
inline std::uint32_t u32(const std::vector<std::uint8_t>& b,std::size_t o,bool be=false){
    if(o+4>b.size()) throw std::runtime_error("SGO u32 OOB");
    if(be)return (std::uint32_t(b[o])<<24)|(std::uint32_t(b[o+1])<<16)|(std::uint32_t(b[o+2])<<8)|std::uint32_t(b[o+3]);
    return std::uint32_t(b[o])|(std::uint32_t(b[o+1])<<8)|(std::uint32_t(b[o+2])<<16)|(std::uint32_t(b[o+3])<<24);
}
inline std::int32_t i32(const std::vector<std::uint8_t>& b,std::size_t o,bool be=false){ return std::bit_cast<std::int32_t>(u32(b,o,be)); }
inline float f32(const std::vector<std::uint8_t>& b,std::size_t o,bool be=false){ return std::bit_cast<float>(u32(b,o,be)); }
inline void put_u32(std::vector<std::uint8_t>& b,std::size_t o,std::uint32_t v,bool be=false){
    if(o+4>b.size()) b.resize(o+4);
    if(be){b[o]=std::uint8_t(v>>24);b[o+1]=std::uint8_t(v>>16);b[o+2]=std::uint8_t(v>>8);b[o+3]=std::uint8_t(v);}
    else{b[o]=std::uint8_t(v);b[o+1]=std::uint8_t(v>>8);b[o+2]=std::uint8_t(v>>16);b[o+3]=std::uint8_t(v>>24);}
}
inline void put_i32(std::vector<std::uint8_t>& b,std::size_t o,std::int32_t v,bool be=false){ put_u32(b,o,std::bit_cast<std::uint32_t>(v),be); }
inline void put_f32(std::vector<std::uint8_t>& b,std::size_t o,float v,bool be=false){ put_u32(b,o,std::bit_cast<std::uint32_t>(v),be); }
inline std::size_t align_up(std::size_t n,std::size_t a){ return (n+(a-1))&~(a-1); }
inline void append_utf8(std::string&out,std::uint32_t cp){
    if(cp<=0x7f)out.push_back(char(cp));
    else if(cp<=0x7ff){out.push_back(char(0xc0|(cp>>6)));out.push_back(char(0x80|(cp&63)));}
    else if(cp<=0xffff){out.push_back(char(0xe0|(cp>>12)));out.push_back(char(0x80|((cp>>6)&63)));out.push_back(char(0x80|(cp&63)));}
    else{out.push_back(char(0xf0|(cp>>18)));out.push_back(char(0x80|((cp>>12)&63)));out.push_back(char(0x80|((cp>>6)&63)));out.push_back(char(0x80|(cp&63)));}
}
inline std::string utf16_z(const std::vector<std::uint8_t>& b,std::size_t o,bool be=false){
    if(o>=b.size()) throw std::runtime_error("SGO UTF16 target OOB");
    std::string out;
    while(o+1<b.size()){
        std::uint16_t w1=be?(std::uint16_t(b[o])<<8)|b[o+1]:std::uint16_t(b[o])|(std::uint16_t(b[o+1])<<8);o+=2;
        if(w1==0) return out;
        std::uint32_t cp=w1;
        if(w1>=0xd800&&w1<=0xdbff){if(o+1>=b.size())throw std::runtime_error("SGO truncated UTF16 surrogate");std::uint16_t w2=be?(std::uint16_t(b[o])<<8)|b[o+1]:std::uint16_t(b[o])|(std::uint16_t(b[o+1])<<8);o+=2;if(w2<0xdc00||w2>0xdfff)throw std::runtime_error("SGO invalid UTF16 surrogate");cp=0x10000u+((std::uint32_t(w1)-0xd800u)<<10)+(std::uint32_t(w2)-0xdc00u);}
        else if(w1>=0xdc00&&w1<=0xdfff)throw std::runtime_error("SGO stray UTF16 low surrogate");
        append_utf8(out,cp);
    }
    throw std::runtime_error("unterminated SGO UTF16 string");
}
inline std::vector<std::uint16_t> utf8_to_u16(std::string_view s){
    std::vector<std::uint16_t> out;
    for(std::size_t i=0;i<s.size();){
        std::uint32_t cp=0;unsigned n=0;const auto c=(unsigned char)s[i++];
        if(c<0x80){cp=c;n=0;}
        else if((c&0xe0)==0xc0){cp=c&0x1f;n=1;}
        else if((c&0xf0)==0xe0){cp=c&0x0f;n=2;}
        else if((c&0xf8)==0xf0){cp=c&0x07;n=3;}
        else throw std::runtime_error("invalid UTF8");
        if(i+n>s.size())throw std::runtime_error("truncated UTF8");
        for(unsigned k=0;k<n;++k){auto q=(unsigned char)s[i++];if((q&0xc0)!=0x80)throw std::runtime_error("invalid UTF8 continuation");cp=(cp<<6)|(q&63);}
        const std::uint32_t min=n==0?0:n==1?0x80:n==2?0x800:0x10000;
        if(cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))throw std::runtime_error("invalid UTF8 codepoint");
        if(cp<=0xffff)out.push_back(std::uint16_t(cp));else{cp-=0x10000;out.push_back(std::uint16_t(0xd800+(cp>>10)));out.push_back(std::uint16_t(0xdc00+(cp&0x3ff)));}
    }
    return out;
}
inline bool utf16_less(std::string_view a, std::string_view b){
    return utf8_to_u16(a) < utf8_to_u16(b);
}
inline std::size_t append_utf16(std::vector<std::uint8_t>& b,std::string_view s,bool be=false){
    const auto u=utf8_to_u16(s);const std::size_t at=b.size();b.reserve(b.size()+u.size()*2+2);
    for(auto cp:u){if(be){b.push_back(std::uint8_t(cp>>8));b.push_back(std::uint8_t(cp));}else{b.push_back(std::uint8_t(cp));b.push_back(std::uint8_t(cp>>8));}}
    b.push_back(0);b.push_back(0);return at;
}
inline Node parse_node(const std::vector<std::uint8_t>& b,std::size_t o,unsigned depth,bool be=false){
    if(depth>128||o+12>b.size()) throw std::runtime_error("SGO node invalid/depth");
    Node n;const auto t=u32(b,o,be),sz=u32(b,o+4,be),raw=u32(b,o+8,be);
    if(t>5) throw std::runtime_error("unsupported SGO node type");
    n.type=static_cast<Node::Type>(t);
    switch(n.type){
        case Node::Type::Ptr:{
            const auto rel=std::bit_cast<std::int32_t>(raw);const std::int64_t target=std::int64_t(o)+rel;
            if(target<0||std::uint64_t(target)+std::uint64_t(sz)*12>b.size()) throw std::runtime_error("SGO child array OOB");
            n.children.reserve(sz);for(std::uint32_t i=0;i<sz;++i)n.children.push_back(parse_node(b,std::size_t(target)+i*12,depth+1,be));break;
        }
        case Node::Type::Int:n.int_value=std::bit_cast<std::int32_t>(raw);break;
        case Node::Type::Float:n.float_value=std::bit_cast<float>(raw);break;
        case Node::Type::String:{const auto rel=std::bit_cast<std::int32_t>(raw);const std::int64_t target=std::int64_t(o)+rel;if(target<0)throw std::runtime_error("SGO string OOB");n.string_value=utf16_z(b,std::size_t(target),be);break;}
        case Node::Type::Extra:
        case Node::Type::Extra5:{const auto rel=std::bit_cast<std::int32_t>(raw);const std::int64_t target=std::int64_t(o)+rel;if(target<0||std::uint64_t(target)+sz>b.size())throw std::runtime_error("SGO extra OOB");n.extra_value.assign(b.begin()+target,b.begin()+target+sz);break;}
    }
    return n;
}
inline void encode_node(std::vector<std::uint8_t>& b,std::size_t o,const Node& n,bool be=false){
    if(o+12>b.size())b.resize(o+12);
    put_u32(b,o,std::uint32_t(n.type),be);
    switch(n.type){
        case Node::Type::Int:put_u32(b,o+4,4,be);put_i32(b,o+8,n.int_value,be);break;
        case Node::Type::Float:put_u32(b,o+4,4,be);put_f32(b,o+8,n.float_value,be);break;
        case Node::Type::String:{
            put_u32(b,o+4,std::uint32_t(utf8_to_u16(n.string_value).size()),be);
            if(b.size()%2) b.push_back(0);
            const auto at=append_utf16(b,n.string_value,be);
            const auto rel=std::int64_t(at)-std::int64_t(o);
            if(rel<INT32_MIN||rel>INT32_MAX) throw std::runtime_error("SGO string rel overflow");
            put_i32(b,o+8,std::int32_t(rel),be);
            break;
        }
        case Node::Type::Extra:
        case Node::Type::Extra5:{
            put_u32(b,o+4,std::uint32_t(n.extra_value.size()),be);
            const auto at=detail::align_up(b.size(),4);
            b.resize(at);
            b.insert(b.end(),n.extra_value.begin(),n.extra_value.end());
            const auto rel=std::int64_t(at)-std::int64_t(o);
            if(rel<INT32_MIN||rel>INT32_MAX) throw std::runtime_error("SGO extra rel overflow");
            put_i32(b,o+8,std::int32_t(rel),be);
            break;
        }
        case Node::Type::Ptr:{
            put_u32(b,o+4,std::uint32_t(n.children.size()),be);
            if(n.children.empty()){put_u32(b,o+8,0,be);break;}
            const auto at=detail::align_up(b.size(),4);
            b.resize(at+n.children.size()*12);
            const auto rel=std::int64_t(at)-std::int64_t(o);
            if(rel<INT32_MIN||rel>INT32_MAX) throw std::runtime_error("SGO ptr rel overflow");
            put_i32(b,o+8,std::int32_t(rel),be);
            for(std::size_t i=0;i<n.children.size();++i) encode_node(b,at+i*12,n.children[i],be);
            break;
        }
    }
}
inline bool equal_node(const Node&a,const Node&b){
    if(a.type!=b.type)return false;
    switch(a.type){
        case Node::Type::Int:return a.int_value==b.int_value;
        case Node::Type::Float:return std::bit_cast<std::uint32_t>(a.float_value)==std::bit_cast<std::uint32_t>(b.float_value);
        case Node::Type::String:return a.string_value==b.string_value;
        case Node::Type::Extra:case Node::Type::Extra5:return a.extra_value==b.extra_value;
        case Node::Type::Ptr:if(a.children.size()!=b.children.size())return false;for(std::size_t i=0;i<a.children.size();++i)if(!equal_node(a.children[i],b.children[i]))return false;return true;
    }
    return false;
}
inline Node merge_node(const Node& base,const std::vector<const Node*>& vars,const std::string& path,std::vector<Conflict>& conflicts){
    // If all variants are semantically identical, no baseline reasoning is needed.
    bool allsame=true;for(std::size_t i=1;i<vars.size();++i)if(!equal_node(*vars[0],*vars[i])){allsame=false;break;}if(allsame)return *vars[0];
    // Providers equal to baseline did not modify this location. Distinct non-baseline values are true conflicts.
    std::vector<std::size_t> changed;for(std::size_t i=0;i<vars.size();++i)if(!equal_node(base,*vars[i]))changed.push_back(i);
    if(changed.empty())return base;
    bool changed_same=true;for(std::size_t k=1;k<changed.size();++k)if(!equal_node(*vars[changed[0]],*vars[changed[k]])){changed_same=false;break;}
    if(changed_same)return *vars[changed[0]];
    // Recurse only through structurally stable pointer collections. Variable-length divergence is ambiguous and fails closed.
    if(base.type==Node::Type::Ptr){
        bool shape=true;for(auto* v:vars)if(v->type!=Node::Type::Ptr||v->children.size()!=base.children.size()){shape=false;break;}
        if(shape){
            Node out=base;
            for(std::size_t i=0;i<base.children.size();++i){std::vector<const Node*> cv;cv.reserve(vars.size());for(auto* v:vars)cv.push_back(&v->children[i]);out.children[i]=merge_node(base.children[i],cv,path+"/["+std::to_string(i)+"]",conflicts);}
            return out;
        }
    }
    conflicts.push_back({path,"distinct provider changes at same semantic location",changed});
    // Deterministic preview/load-order fallback: last provider. Caller decides whether to publish or ask the user.
    return *vars.back();
}
}

inline Document decode(const std::vector<std::uint8_t>& b){
    if(b.size()<0x10)throw std::runtime_error("native SGO codec: short header");
    const bool be=std::memcmp(b.data(),"\0OGS",4)==0;
    if(!be&&std::memcmp(b.data(),"SGO\0",4)!=0)throw std::runtime_error("native SGO codec: unsupported leader");
    Document d;d.big_endian=be;
    const auto word4=detail::u32(b,4,be);
    const auto word8=detail::u32(b,8,be);
    // SGOTT's format discriminator: in the compact 2017 header, +8 is a relative
    // pointer to a node array which starts immediately after the 0x10-byte header.
    // Standard SGO uses +4 as version and +8 as the root-variable count.
    const bool style2017=(word8==0x10u&&word4!=0x0102u);
    if(style2017){
        const auto nv=word4;
        const std::int64_t vo=word8;
        const std::int64_t no=detail::u32(b,12,be);
        if(nv>1'000'000||vo<0||no<0||std::uint64_t(vo)+std::uint64_t(nv)*12>b.size()||std::uint64_t(no)+std::uint64_t(nv)*4>b.size())throw std::runtime_error("native SGO codec: invalid 2017 header ranges");
        d.header_2017=true;d.version=0x0EDF2017u;
        d.variables.reserve(nv);
        for(std::uint32_t i=0;i<nv;++i)d.variables.push_back(detail::parse_node(b,std::size_t(vo)+i*12,0,be));
        for(std::uint32_t i=0;i<nv;++i){
            const auto ro=std::size_t(no)+i*4;
            const auto rel=detail::i32(b,ro,be);
            const std::int64_t target=std::int64_t(ro)+rel;
            if(target<0||std::uint64_t(target)>=b.size())throw std::runtime_error("native SGO codec: invalid 2017 label pointer");
            d.variables[i].name=detail::utf16_z(b,std::size_t(target),be);
        }
        return d;
    }
    if(b.size()<0x20)throw std::runtime_error("native SGO codec: short standard header");
    d.version=word4;
    const auto nv=word8,vo=detail::u32(b,12,be),nn=detail::u32(b,16,be),no=detail::u32(b,20,be);
    if(nv>1'000'000||nn>1'000'000||std::uint64_t(vo)+std::uint64_t(nv)*12>b.size()||std::uint64_t(no)+std::uint64_t(nn)*8>b.size())throw std::runtime_error("native SGO codec: invalid header ranges");
    d.variables.reserve(nv);for(std::uint32_t i=0;i<nv;++i)d.variables.push_back(detail::parse_node(b,std::size_t(vo)+i*12,0,be));
    for(std::uint32_t j=0;j<nn;++j){
        const auto ro=std::size_t(no)+j*8;
        const auto rel=detail::i32(b,ro,be);
        const auto idx=detail::u32(b,ro+4,be);
        const std::int64_t target=std::int64_t(ro)+rel;
        if(idx<nv&&target>=0&&std::uint64_t(target)<b.size()) d.variables[idx].name=detail::utf16_z(b,std::size_t(target),be);
    }
    return d;
}

inline std::vector<std::uint8_t> encode(const Document& d){
    if(d.variables.size()>0xffffffffu)throw std::runtime_error("too many SGO vars");
    const bool be=d.big_endian;const std::size_t nv=d.variables.size();
    const bool style2017=d.header_2017||d.version==0x0EDF2017u;
    if(style2017){
        const std::size_t vo=0x10,no=detail::align_up(vo+nv*12,0x10);
        std::vector<std::uint8_t> b(no+nv*4,0);
        if(be)std::memcpy(b.data(),"\0OGS",4);else std::memcpy(b.data(),"SGO\0",4);
        detail::put_u32(b,4,std::uint32_t(nv),be);
        detail::put_u32(b,8,std::uint32_t(vo),be);
        detail::put_u32(b,12,std::uint32_t(no),be);
        for(std::size_t i=0;i<nv;++i)detail::encode_node(b,vo+i*12,d.variables[i],be);
        for(std::size_t i=0;i<nv;++i){
            const auto ro=no+i*4;const auto at=detail::append_utf16(b,d.variables[i].name,be);const auto rel=std::int64_t(at)-std::int64_t(ro);
            if(rel<INT32_MIN||rel>INT32_MAX) throw std::runtime_error("SGO 2017 name rel overflow");
            detail::put_i32(b,ro,std::int32_t(rel),be);
        }
        b.resize(detail::align_up(b.size(),4),0);return b;
    }
    const std::size_t vo=0x20,no=vo+nv*12;
    std::vector<std::uint8_t> b(no+nv*8,0);
    if(be)std::memcpy(b.data(),"\0OGS",4);else std::memcpy(b.data(),"SGO\0",4);
    detail::put_u32(b,4,d.version,be);detail::put_u32(b,8,std::uint32_t(nv),be);detail::put_u32(b,12,std::uint32_t(vo),be);detail::put_u32(b,16,std::uint32_t(nv),be);detail::put_u32(b,20,std::uint32_t(no),be);detail::put_u32(b,24,0,be);detail::put_u32(b,28,0,be);
    for(std::size_t i=0;i<nv;++i)detail::encode_node(b,vo+i*12,d.variables[i],be);
    struct Name{std::string s;std::size_t idx;};std::vector<Name> names;names.reserve(nv);for(std::size_t i=0;i<nv;++i)names.push_back({d.variables[i].name,i});
    std::sort(names.begin(),names.end(),[](const Name&a,const Name&b){return detail::utf16_less(a.s,b.s);});
    for(std::size_t j=0;j<names.size();++j){const auto ro=no+j*8;const auto at=detail::append_utf16(b,names[j].s,be);const auto rel=std::int64_t(at)-std::int64_t(ro);if(rel<INT32_MIN||rel>INT32_MAX)throw std::runtime_error("SGO name rel overflow");detail::put_i32(b,ro,std::int32_t(rel),be);detail::put_u32(b,ro+4,std::uint32_t(names[j].idx),be);}
    b.resize(detail::align_up(b.size(),4),0);return b;
}


inline json::Value to_json(const Document& d);
inline json::Value node_to_json(const Node& n){
    json::Object o;
    if(!n.name.empty())o["name"]=n.name;
    switch(n.type){
        case Node::Type::Ptr:{o["type"]="ptr";json::Array a;for(const auto&c:n.children)a.emplace_back(node_to_json(c));o["value"]=std::move(a);break;}
        case Node::Type::Int:o["type"]="int";o["value"]=double(n.int_value);break;
        case Node::Type::Float:o["type"]="float";o["value"]=double(n.float_value);break;
        case Node::Type::String:o["type"]="string";o["value"]=n.string_value;break;
        case Node::Type::Extra:
        case Node::Type::Extra5:{
            o["type"]=n.type==Node::Type::Extra?"extra":"extra5";
            if(n.extra_value.size()>=4&&(std::memcmp(n.extra_value.data(),"SGO\0",4)==0||std::memcmp(n.extra_value.data(),"\0OGS",4)==0)){
                try{o["value"]=to_json(decode(n.extra_value));}
                catch(...){o["value"]=base64::encode(n.extra_value);}
            }else o["value"]=base64::encode(n.extra_value);
            break;
        }
    }
    return json::Value(std::move(o));
}
inline json::Value to_json(const Document& d){json::Object o;o["endian"]=d.big_endian?"BE":"LE";o["version"]=double(d.header_2017?0x0EDF2017u:d.version);json::Array a;for(const auto&n:d.variables)a.emplace_back(node_to_json(n));o["variables"]=std::move(a);return json::Value(std::move(o));}
inline Node node_from_json(const json::Value&v);
inline Document from_json(const json::Value&v){if(!v.is_object())throw std::runtime_error("SGO semantic document must be object");auto endian=v.string_or("endian","LE");if(endian!="LE"&&endian!="BE")throw std::runtime_error("native SGO endian must be LE or BE");auto*vars=v.get("variables");if(!vars||!vars->is_array())throw std::runtime_error("SGO semantic variables missing");Document d;std::uint32_t ver=0x102;if(auto*q=v.get("version")){if(!q->is_num())throw std::runtime_error("SGO semantic version not numeric");ver=json::exact_u32(q->num(),"SGO semantic version");}d.version=ver;d.header_2017=(d.version==0x0EDF2017u);d.big_endian=(endian=="BE");for(const auto&x:vars->array())d.variables.push_back(node_from_json(x));return d;}
inline Node node_from_json(const json::Value&v){if(!v.is_object())throw std::runtime_error("SGO semantic node must be object");Node n;n.name=v.string_or("name");auto t=v.string_or("type");auto*val=v.get("value");if(!val)throw std::runtime_error("SGO semantic node value missing");if(t=="ptr"){if(!val->is_array())throw std::runtime_error("SGO ptr value must be array");n.type=Node::Type::Ptr;for(const auto&x:val->array())n.children.push_back(node_from_json(x));}else if(t=="int"){if(!val->is_num())throw std::runtime_error("SGO int value must be number");auto x=val->num();if(x<double(INT32_MIN)||x>double(INT32_MAX)||std::floor(x)!=x)throw std::runtime_error("SGO int value OOB");n.type=Node::Type::Int;n.int_value=std::int32_t(x);}else if(t=="float"){if(!val->is_num())throw std::runtime_error("SGO float value must be number");auto x=val->num();if(x>double(std::numeric_limits<float>::max())||x<-double(std::numeric_limits<float>::max()))throw std::runtime_error("SGO float value OOB");n.type=Node::Type::Float;n.float_value=float(x);}else if(t=="string"){if(!val->is_str())throw std::runtime_error("SGO string value must be string");n.type=Node::Type::String;n.string_value=val->str();}else if(t=="extra"||t=="extra5"){n.type=t=="extra"?Node::Type::Extra:Node::Type::Extra5;if(val->is_str())n.extra_value=base64::decode(val->str());else if(val->is_object())n.extra_value=encode(from_json(*val));else throw std::runtime_error("SGO extra value must be base64 or embedded SGO");}else throw std::runtime_error("unsupported SGO semantic node type: "+t);return n;}
inline std::string semantic_canonical(const Document&d){return json::canonical(to_json(d));}
inline std::string semantic_sha256(const Document&d){auto c=semantic_canonical(d);auto h=mppp::sha256tiny::bytes(c.data(),c.size());static constexpr char x[]="0123456789abcdef";std::string o(64,'0');for(std::size_t i=0;i<h.size();++i){o[i*2]=x[h[i]>>4];o[i*2+1]=x[h[i]&15];}return o;}

inline bool semantic_equal(const Document&a,const Document&b){
    if(a.variables.size()!=b.variables.size())return false;
    // Names are semantic at the root. Compare by root variable name where possible, not by table order.
    for(const auto& x:a.variables){auto it=std::find_if(b.variables.begin(),b.variables.end(),[&](const Node&n){return n.name==x.name;});if(it==b.variables.end()||!detail::equal_node(x,*it))return false;}return true;
}

inline Document merge_base_relative(const Document& base,const std::vector<Document>& variants,std::vector<Conflict>& conflicts){
    if(variants.empty())return base;
    Document out=base;
    for(std::size_t i=0;i<base.variables.size();++i){
        const auto& bn=base.variables[i];std::vector<const Node*> vv;vv.reserve(variants.size());bool ok=true;
        for(const auto& d:variants){auto it=std::find_if(d.variables.begin(),d.variables.end(),[&](const Node&n){return n.name==bn.name;});if(it==d.variables.end()){ok=false;break;}vv.push_back(&*it);}
        if(!ok){conflicts.push_back({"/"+bn.name,"root variable missing/renamed",{}});continue;}
        out.variables[i]=detail::merge_node(bn,vv,"/"+bn.name,conflicts);out.variables[i].name=bn.name;
    }
    // Any provider-added root variable is ambiguous unless all providers add exactly the same value.
    std::vector<std::string> additions;
    for(const auto& d:variants)for(const auto& n:d.variables)if(std::none_of(base.variables.begin(),base.variables.end(),[&](const Node&b){return b.name==n.name;}))if(std::find(additions.begin(),additions.end(),n.name)==additions.end())additions.push_back(n.name);
    for(const auto& name:additions){std::vector<const Node*> vv;bool present=true;for(const auto& d:variants){auto it=std::find_if(d.variables.begin(),d.variables.end(),[&](const Node&n){return n.name==name;});if(it==d.variables.end()){present=false;break;}vv.push_back(&*it);}if(present){bool same=true;for(std::size_t i=1;i<vv.size();++i)if(!detail::equal_node(*vv[0],*vv[i])){same=false;break;}if(same){out.variables.push_back(*vv[0]);continue;}}conflicts.push_back({"/"+name,"provider-added root variable is not identical across providers",{}});}
    return out;
}

}
