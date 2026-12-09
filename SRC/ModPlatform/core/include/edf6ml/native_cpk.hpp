#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <map>
#include <stdexcept>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace edf6ml::core::cpk {

struct Entry { std::string path;std::uint64_t offset{};std::uint64_t packed_size{};std::uint64_t extracted_size{};bool compressed{};std::int64_t id{-1}; };
struct Index { std::filesystem::path file;std::vector<Entry> entries;std::uint64_t declared_files{};std::uint64_t toc_offset{};std::uint64_t content_offset{};bool cpk_utf_encrypted{};bool toc_utf_encrypted{}; };

namespace utf {
constexpr std::uint8_t STORAGE_MASK=0xF0, STORAGE_ZERO=0x10, STORAGE_CONSTANT=0x30, STORAGE_PERROW=0x50;
constexpr std::uint8_t TYPE_MASK=0x0F, TYPE_U8=0x00, TYPE_S8=0x01, TYPE_U16=0x02, TYPE_S16=0x03, TYPE_U32=0x04, TYPE_S32=0x05, TYPE_U64=0x06, TYPE_S64=0x07, TYPE_FLOAT=0x08, TYPE_STRING=0x0A, TYPE_DATA=0x0B;
struct DataRef { std::uint32_t offset{},size{}; };
using Value=std::variant<std::monostate,std::uint64_t,std::int64_t,double,std::string,DataRef>;
using Row=std::map<std::string,Value,std::less<>>;
struct Table { bool encrypted{};std::string name;std::vector<Row> rows; };

inline std::uint16_t be16(const std::vector<std::uint8_t>& b,std::size_t o){if(o+2>b.size())throw std::runtime_error("UTF be16 OOB");return (std::uint16_t(b[o])<<8)|b[o+1];}
inline std::uint32_t be32(const std::vector<std::uint8_t>& b,std::size_t o){if(o+4>b.size())throw std::runtime_error("UTF be32 OOB");return (std::uint32_t(b[o])<<24)|(std::uint32_t(b[o+1])<<16)|(std::uint32_t(b[o+2])<<8)|b[o+3];}
inline std::uint64_t be64(const std::vector<std::uint8_t>& b,std::size_t o){return (std::uint64_t(be32(b,o))<<32)|be32(b,o+4);}
inline std::int64_t sign(std::uint64_t v,unsigned bits){const auto m=std::uint64_t(1)<<(bits-1);return std::int64_t((v^m)-m);}
inline std::vector<std::uint8_t> decrypt(std::vector<std::uint8_t> b){std::uint8_t c=0x5f;constexpr std::uint8_t m=0x15;for(auto& x:b){x^=c;c=std::uint8_t(c*m);}return b;}
inline std::string cstring(const std::vector<std::uint8_t>& c,std::size_t so,std::uint32_t rel){if(so>c.size()||std::uint64_t(rel)>std::uint64_t(c.size()-so))throw std::runtime_error("UTF string offset OOB");const std::size_t p=so+std::size_t(rel);if(p>=c.size())throw std::runtime_error("UTF string offset OOB");auto e=p;while(e<c.size()&&c[e])++e;if(e==c.size())throw std::runtime_error("UTF unterminated string");return std::string(reinterpret_cast<const char*>(c.data()+p),e-p);}
inline std::pair<Value,std::size_t> value(const std::vector<std::uint8_t>& c,std::size_t pos,std::uint8_t typ,std::size_t strings){
    auto need=[&](std::size_t n){if(pos+n>c.size())throw std::runtime_error("UTF value OOB");};
    switch(typ){
        case TYPE_U8:need(1);return {std::uint64_t(c[pos]),pos+1};
        case TYPE_S8:need(1);return {std::int64_t(std::int8_t(c[pos])),pos+1};
        case TYPE_U16:need(2);return {std::uint64_t(be16(c,pos)),pos+2};
        case TYPE_S16:need(2);return {sign(be16(c,pos),16),pos+2};
        case TYPE_U32:need(4);return {std::uint64_t(be32(c,pos)),pos+4};
        case TYPE_S32:need(4);return {sign(be32(c,pos),32),pos+4};
        case TYPE_U64:need(8);return {be64(c,pos),pos+8};
        case TYPE_S64:need(8);return {sign(be64(c,pos),64),pos+8};
        case TYPE_FLOAT:{need(4);const auto u=be32(c,pos);return {double(std::bit_cast<float>(u)),pos+4};}
        case TYPE_STRING:need(4);return {cstring(c,strings,be32(c,pos)),pos+4};
        case TYPE_DATA:need(8);return {DataRef{be32(c,pos),be32(c,pos+4)},pos+8};
        default:throw std::runtime_error("unsupported UTF value type");
    }
}
inline Table parse(std::vector<std::uint8_t> packet){
    if(packet.size()<8) throw std::runtime_error("UTF packet short");
    bool encrypted=false;
    if(std::memcmp(packet.data(),"@UTF",4)!=0){packet=decrypt(std::move(packet));encrypted=true;}
    if(packet.size()<8||std::memcmp(packet.data(),"@UTF",4)!=0)throw std::runtime_error("not plain/encrypted @UTF");
    const auto ts=be32(packet,4);if(ts==0||std::uint64_t(ts)+8>packet.size())throw std::runtime_error("bad UTF table size");
    std::vector<std::uint8_t> c(packet.begin()+8,packet.begin()+8+ts);if(c.size()<24)throw std::runtime_error("UTF content short");
    const auto rows_off=be32(c,0);
    const auto strings_off=be32(c,4);
    const auto data_off=be32(c,8);
    const auto name_rel=be32(c,12);
    const auto cols=be16(c,16);
    const auto roww=be16(c,18);
    const auto rowc=be32(c,20);
    if(!(24<=rows_off&&rows_off<=strings_off&&strings_off<=data_off&&data_off<=c.size())||rowc>10'000'000||cols>4096)throw std::runtime_error("bad UTF ranges");
    struct Col{std::uint8_t storage{},type{};std::string name;Value constant;};std::vector<Col> schema;std::size_t cur=24;
    for(std::uint16_t i=0;i<cols;++i){
        if(cur+5>c.size()) throw std::runtime_error("UTF schema short");
        const auto flags=c[cur];
        const auto storage=std::uint8_t(flags&STORAGE_MASK);
        const auto type=std::uint8_t(flags&TYPE_MASK);
        const auto nr=be32(c,cur+1);
        cur+=5;
        Col col{storage,type,cstring(c,strings_off,nr),{}};
        if(storage==STORAGE_CONSTANT){auto p=value(c,cur,type,strings_off);col.constant=std::move(p.first);cur=p.second;}
        else if(storage!=STORAGE_ZERO&&storage!=STORAGE_PERROW) throw std::runtime_error("unsupported UTF storage");
        schema.push_back(std::move(col));
    }
    if(cur!=rows_off)throw std::runtime_error("UTF schema/rows mismatch");
    Table t;t.encrypted=encrypted;t.name=cstring(c,strings_off,name_rel);t.rows.reserve(rowc);
    for(std::uint32_t ri=0;ri<rowc;++ri){const std::size_t rp=std::size_t(rows_off)+std::size_t(ri)*roww;if(rp+roww>c.size())throw std::runtime_error("UTF row OOB");std::size_t rc=rp;Row row;for(const auto& col:schema){if(col.storage==STORAGE_CONSTANT)row[col.name]=col.constant;else if(col.storage==STORAGE_ZERO)row[col.name]=std::monostate{};else{auto p=value(c,rc,col.type,strings_off);row[col.name]=std::move(p.first);rc=p.second;}}if(rc-rp!=roww)throw std::runtime_error("UTF row width mismatch");t.rows.push_back(std::move(row));}
    return t;
}
inline std::int64_t as_i64(const Row&r,std::string_view k,std::int64_t def=-1){auto it=r.find(k);if(it==r.end())return def;if(auto p=std::get_if<std::int64_t>(&it->second))return *p;if(auto p=std::get_if<std::uint64_t>(&it->second))return *p<=std::uint64_t(INT64_MAX)?std::int64_t(*p):def;return def;}
inline std::uint64_t as_u64(const Row&r,std::string_view k,std::uint64_t def=0){auto it=r.find(k);if(it==r.end())return def;if(auto p=std::get_if<std::uint64_t>(&it->second))return *p;if(auto p=std::get_if<std::int64_t>(&it->second))return *p>=0?std::uint64_t(*p):def;return def;}
inline std::string as_string(const Row&r,std::string_view k){auto it=r.find(k);if(it==r.end())return {};if(auto p=std::get_if<std::string>(&it->second))return *p;return {};}
}

namespace layla {
inline bool is(const std::vector<std::uint8_t>& d){return d.size()>=16&&std::memcmp(d.data(),"CRILAYLA",8)==0;}
struct ReverseBits{const std::vector<std::uint8_t>&b;std::int64_t i;std::uint8_t mask{0x80};explicit ReverseBits(const std::vector<std::uint8_t>&x):b(x),i(std::int64_t(x.size())-1){}std::uint32_t read(unsigned n){std::uint32_t v=0;for(unsigned q=0;q<n;++q){if(i<0)throw std::runtime_error("CRILAYLA bitstream ended");v=(v<<1)|((b[std::size_t(i)]&mask)?1u:0u);mask>>=1;if(!mask){mask=0x80;--i;}}return v;}};
inline std::uint32_t le32(const std::vector<std::uint8_t>&d,std::size_t o){if(o+4>d.size())throw std::runtime_error("CRILAYLA header OOB");return std::uint32_t(d[o])|(std::uint32_t(d[o+1])<<8)|(std::uint32_t(d[o+2])<<16)|(std::uint32_t(d[o+3])<<24);}
inline std::vector<std::uint8_t> decompress(const std::vector<std::uint8_t>& data,std::int64_t expected=-1){
    if(!is(data)) throw std::runtime_error("not CRILAYLA");
    const auto body=le32(data,8);
    const auto comp=le32(data,12);
    const std::uint64_t total=std::uint64_t(body)+0x100;
    if(total>(1ull<<30)) throw std::runtime_error("CRILAYLA output >1GiB");
    if(expected>=0&&std::uint64_t(expected)!=total) throw std::runtime_error("CRILAYLA ExtractSize mismatch");
    const std::uint64_t ho=0x10ull+comp;
    if(ho+0x100>data.size()) throw std::runtime_error("CRILAYLA ranges OOB");
    std::vector<std::uint8_t> result(static_cast<std::size_t>(total));
    std::copy_n(data.begin()+std::ptrdiff_t(ho),0x100,result.begin());
    std::vector<std::uint8_t> bits(data.begin()+0x10,data.begin()+std::ptrdiff_t(ho));
    ReverseBits rd(bits);
    const std::int64_t out_end=std::int64_t(total)-1;
    std::uint64_t done=0;
    while(done<body){
        if(rd.read(1)==0){
            result[std::size_t(out_end-std::int64_t(done))]=std::uint8_t(rd.read(8));
            ++done;
            continue;
        }
        const auto offs=rd.read(13);
        std::int64_t src=out_end-std::int64_t(done)+offs+3;
        std::uint64_t len=3;
        bool all=true;
        for(unsigned w:{2u,3u,5u,8u}){
            const auto x=rd.read(w);len+=x;
            if(x!=((1u<<w)-1)){all=false;break;}
        }
        if(all){for(;;){const auto x=rd.read(8);len+=x;if(x!=255)break;}}
        if(len>body-done) throw std::runtime_error("CRILAYLA backref overruns output");
        for(std::uint64_t j=0;j<len;++j){
            if(src<0||std::uint64_t(src)>=result.size()) throw std::runtime_error("CRILAYLA source OOB");
            result[std::size_t(out_end-std::int64_t(done))]=result[std::size_t(src)];
            --src;++done;
        }
    }
    return result;
}
}

inline std::string io_path_utf8(const std::filesystem::path& p){
#if defined(__cpp_lib_char8_t)
    auto u=p.u8string();return std::string(reinterpret_cast<const char*>(u.data()),u.size());
#else
    return p.u8string();
#endif
}
inline std::vector<std::uint8_t> read_exact(const std::filesystem::path& path,std::uint64_t off,std::size_t n){
    std::vector<std::uint8_t>b(n);
#ifdef _WIN32
    HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)throw std::runtime_error("cannot open CPK: "+io_path_utf8(path)+" win32="+std::to_string(GetLastError()));
    struct Close{HANDLE h;~Close(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}} close{h};
    if(off>std::uint64_t(std::numeric_limits<LONGLONG>::max()))throw std::runtime_error("CPK offset exceeds Win32 signed range: "+io_path_utf8(path));
    LARGE_INTEGER pos{};pos.QuadPart=static_cast<LONGLONG>(off);
    if(!SetFilePointerEx(h,pos,nullptr,FILE_BEGIN))throw std::runtime_error("CPK seek failed: "+io_path_utf8(path)+" off="+std::to_string(off)+" win32="+std::to_string(GetLastError()));
    std::size_t done=0;
    while(done<n){const auto remain=n-done;const DWORD chunk=remain>std::size_t(std::numeric_limits<DWORD>::max())?std::numeric_limits<DWORD>::max():static_cast<DWORD>(remain);DWORD got=0;if(!ReadFile(h,b.data()+done,chunk,&got,nullptr))throw std::runtime_error("CPK read failed: "+io_path_utf8(path)+" off="+std::to_string(off+done)+" win32="+std::to_string(GetLastError()));if(got==0)throw std::runtime_error("short CPK read: "+io_path_utf8(path)+" off="+std::to_string(off)+" need="+std::to_string(n)+" got="+std::to_string(done));done+=got;}
#else
    std::ifstream f(path,std::ios::binary);if(!f)throw std::runtime_error("cannot open CPK: "+io_path_utf8(path));
    if(off>std::uint64_t(std::numeric_limits<std::streamoff>::max()))throw std::runtime_error("CPK offset exceeds stream range: "+io_path_utf8(path));
    f.seekg(static_cast<std::streamoff>(off),std::ios::beg);if(!f)throw std::runtime_error("CPK seek failed: "+io_path_utf8(path)+" off="+std::to_string(off));
    f.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(n));if(std::size_t(f.gcount())!=n)throw std::runtime_error("short CPK read: "+io_path_utf8(path)+" off="+std::to_string(off));
#endif
    return b;
}
inline utf::Table packet(const std::filesystem::path&path,std::uint64_t off,const char expected[4]){auto h=read_exact(path,off,16);if(std::memcmp(h.data(),expected,4)!=0)throw std::runtime_error("bad CPK packet leader");std::uint64_t size=0;for(int i=0;i<8;++i)size|=std::uint64_t(h[8+i])<<(8*i);if(size<8||size>256ull*1024*1024)throw std::runtime_error("unreasonable CPK packet size");if(off>std::numeric_limits<std::uint64_t>::max()-16)throw std::runtime_error("CPK packet offset overflow");return utf::parse(read_exact(path,off+16,std::size_t(size)));}
inline Index index(const std::filesystem::path& path){
    std::error_code ec;const auto fslen=std::filesystem::file_size(path,ec);if(ec)throw std::runtime_error("cannot stat CPK: "+io_path_utf8(path)+" ec="+std::to_string(ec.value()));const auto len=std::uint64_t(fslen);auto cpk=packet(path,0,"CPK ");if(cpk.rows.empty())throw std::runtime_error("CPK header no rows");const auto& h=cpk.rows[0];const auto toc_off=utf::as_i64(h,"TocOffset",-1),content_off=utf::as_i64(h,"ContentOffset",-1);if(toc_off<0||content_off<0)throw std::runtime_error("CPK TOC/content offset missing");if(std::uint64_t(toc_off)>len)throw std::runtime_error("CPK TOC offset OOB: "+io_path_utf8(path));auto toc=packet(path,std::uint64_t(toc_off),"TOC ");std::int64_t min_ro=INT64_MAX;for(const auto&r:toc.rows){auto fn=utf::as_string(r,"FileName");auto ro=utf::as_i64(r,"FileOffset",-1);if(!fn.empty()&&ro>=0)min_ro=std::min(min_ro,ro);}if(min_ro==INT64_MAX)throw std::runtime_error("CPK TOC no files");Index out{path,{},utf::as_u64(h,"Files",0),std::uint64_t(toc_off),std::uint64_t(content_off),cpk.encrypted,toc.encrypted};
    for(const auto&r:toc.rows){auto fn=utf::as_string(r,"FileName");if(fn.empty())continue;auto dn=utf::as_string(r,"DirName");std::replace(dn.begin(),dn.end(),'\\','/');std::replace(fn.begin(),fn.end(),'\\','/');while(!dn.empty()&&(dn.front()=='/'||dn.front()==' '))dn.erase(dn.begin());while(!dn.empty()&&(dn.back()=='/'||dn.back()==' '))dn.pop_back();while(!fn.empty()&&fn.front()=='/')fn.erase(fn.begin());std::string rel=dn.empty()?fn:dn+"/"+fn;const auto ps=utf::as_u64(r,"FileSize",0),es=utf::as_u64(r,"ExtractSize",ps);const auto ro=utf::as_i64(r,"FileOffset",-1),id=utf::as_i64(r,"ID",-1);if(ro<0||ro<min_ro)throw std::runtime_error("CPK entry offset invalid: "+rel);const auto delta=std::uint64_t(ro-min_ro),base=std::uint64_t(content_off);if(delta>std::numeric_limits<std::uint64_t>::max()-base)throw std::runtime_error("CPK entry offset overflow: "+rel);const auto ao=base+delta;if(ao>len||ps>len-ao)throw std::runtime_error("CPK entry OOB: "+rel);out.entries.push_back({rel,ao,ps,es,ps!=es,id});}return out;
}
inline std::vector<std::uint8_t> read_entry(const Index&i,const Entry&e){if(e.compressed&&e.extracted_size>std::uint64_t(std::numeric_limits<std::int64_t>::max()))throw std::runtime_error("CPK ExtractSize exceeds signed decoder range: "+e.path);if(e.packed_size>std::uint64_t(std::numeric_limits<std::size_t>::max()))throw std::runtime_error("CPK packed size exceeds addressable range: "+e.path);auto b=read_exact(i.file,e.offset,std::size_t(e.packed_size));if(!e.compressed)return b;return layla::decompress(b,std::int64_t(e.extracted_size));}
inline const Entry* find(const Index&i,std::string_view logical){auto fold=[](char c){return c>='A'&&c<='Z'?char(c+32):c;};for(const auto&e:i.entries){if(e.path.size()!=logical.size())continue;bool ok=true;for(std::size_t q=0;q<logical.size();++q){char a=e.path[q]=='\\'?'/':e.path[q],b=logical[q]=='\\'?'/':logical[q];if(fold(a)!=fold(b)){ok=false;break;}}if(ok)return &e;}return nullptr;}

}
