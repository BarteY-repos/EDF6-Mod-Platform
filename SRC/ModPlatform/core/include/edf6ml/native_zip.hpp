#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::core::zip {
namespace fs=std::filesystem;

inline std::uint16_t rd16(const std::uint8_t*p){return std::uint16_t(p[0])|std::uint16_t(p[1])<<8;}
inline std::uint32_t rd32(const std::uint8_t*p){return std::uint32_t(rd16(p))|std::uint32_t(rd16(p+2))<<16;}
inline std::uint64_t rd64(const std::uint8_t*p){return std::uint64_t(rd32(p))|std::uint64_t(rd32(p+4))<<32;}
inline std::string lower_ascii(std::string s){for(char&c:s)if(c>='A'&&c<='Z')c=char(c+32);return s;}
inline bool valid_utf8(std::string_view s){std::size_t i=0;while(i<s.size()){auto c=(unsigned char)s[i++];if(c<0x80)continue;int n=0;std::uint32_t cp=0,min=0;if((c&0xe0)==0xc0){n=1;cp=c&0x1f;min=0x80;}else if((c&0xf0)==0xe0){n=2;cp=c&0x0f;min=0x800;}else if((c&0xf8)==0xf0){n=3;cp=c&0x07;min=0x10000;}else return false;if(i+std::size_t(n)>s.size())return false;for(int k=0;k<n;++k){auto q=(unsigned char)s[i++];if((q&0xc0)!=0x80)return false;cp=(cp<<6)|(q&0x3f);}if(cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return false;}return true;}

struct Entry {
    std::string name;
    std::uint16_t flags{};
    std::uint16_t method{};
    std::uint32_t crc32{};
    std::uint64_t compressed_size{};
    std::uint64_t uncompressed_size{};
    std::uint64_t local_offset{};
    std::uint32_t external_attr{};
    std::uint16_t made_by{};
    bool directory{};
    bool unix_symlink{};
};

class BufferedInput {
public:
    BufferedInput(const fs::path&p,std::uint64_t off,std::uint64_t len):f_(p,std::ios::binary),remaining_(len){if(!f_)throw std::runtime_error("cannot open ZIP");if(off>std::uint64_t(std::numeric_limits<std::streamoff>::max()))throw std::runtime_error("ZIP offset too large");f_.seekg(std::streamoff(off));if(!f_)throw std::runtime_error("cannot seek ZIP");}
    std::uint8_t byte(){if(pos_==end_)fill();if(pos_==end_)throw std::runtime_error("truncated ZIP entry");return buf_[pos_++];}
    void read(std::uint8_t*out,std::size_t n){while(n){if(pos_==end_)fill();if(pos_==end_)throw std::runtime_error("truncated ZIP entry");auto q=std::min(n,end_-pos_);std::copy_n(buf_.data()+pos_,q,out);pos_+=q;out+=q;n-=q;}}
    std::uint64_t remaining()const{return remaining_+std::uint64_t(end_-pos_);} 
private:
    void fill(){pos_=end_=0;if(!remaining_)return;auto n=std::size_t(std::min<std::uint64_t>(remaining_,buf_.size()));f_.read(reinterpret_cast<char*>(buf_.data()),std::streamsize(n));auto got=f_.gcount();if(got<=0)throw std::runtime_error("ZIP read error");end_=std::size_t(got);remaining_-=std::uint64_t(got);}
    std::ifstream f_;std::uint64_t remaining_{};std::array<std::uint8_t,65536>buf_{};std::size_t pos_{},end_{};
};

class BitReader {
public:
    explicit BitReader(BufferedInput&in):in_(in){}
    std::uint32_t bits(unsigned n){if(n>24)throw std::runtime_error("deflate bit request too large");while(nbits_<n){bits_|=std::uint64_t(in_.byte())<<nbits_;nbits_+=8;}auto v=std::uint32_t(bits_&((std::uint64_t(1)<<n)-1));bits_>>=n;nbits_-=n;return v;}
    void align_byte(){auto drop=nbits_&7u;bits_>>=drop;nbits_-=drop;}
private:BufferedInput&in_;std::uint64_t bits_{};unsigned nbits_{};
};

class Huffman {
public:
    explicit Huffman(const std::vector<std::uint8_t>&lens){build(lens);}
    int decode(BitReader&br)const{std::uint32_t code=0;for(unsigned len=1;len<=max_len_;++len){code|=br.bits(1)<<(len-1);if(code<table_[len].size()){int s=table_[len][code];if(s>=0)return s;}}throw std::runtime_error("invalid deflate Huffman code");}
private:
    static std::uint32_t reverse(std::uint32_t v,unsigned n){std::uint32_t r=0;for(unsigned i=0;i<n;++i){r=(r<<1)|(v&1);v>>=1;}return r;}
    void build(const std::vector<std::uint8_t>&lens){std::array<unsigned,16>count{};for(auto l:lens){if(l>15)throw std::runtime_error("invalid Huffman length");if(l){++count[l];max_len_=std::max(max_len_,unsigned(l));}}if(!max_len_)throw std::runtime_error("empty Huffman tree");int left=1;for(unsigned l=1;l<=15;++l){left<<=1;left-=int(count[l]);if(left<0)throw std::runtime_error("oversubscribed Huffman tree");}std::array<unsigned,16>next{};unsigned code=0;for(unsigned l=1;l<=15;++l){code=(code+count[l-1])<<1;next[l]=code;}table_.resize(max_len_+1);for(unsigned l=1;l<=max_len_;++l)table_[l].assign(std::size_t(1)<<l,-1);for(std::size_t sym=0;sym<lens.size();++sym){unsigned l=lens[sym];if(!l)continue;auto c=next[l]++;auto r=reverse(c,l);if(table_[l][r]>=0)throw std::runtime_error("duplicate Huffman code");table_[l][r]=int(sym);}}
    unsigned max_len_{};std::vector<std::vector<int>>table_;
};

inline std::uint32_t crc32_update(std::uint32_t crc,const std::uint8_t*p,std::size_t n){static const auto table=[](){std::array<std::uint32_t,256>t{};for(std::uint32_t i=0;i<256;++i){auto c=i;for(int k=0;k<8;++k)c=(c&1)?0xedb88320u^(c>>1):c>>1;t[i]=c;}return t;}();crc=~crc;for(std::size_t i=0;i<n;++i)crc=table[(crc^p[i])&255]^(crc>>8);return ~crc;}

struct Sink {
    std::function<void(const std::uint8_t*,std::size_t)> write;
    std::uint64_t count{};std::uint32_t crc{};std::uint64_t output_limit{std::numeric_limits<std::uint64_t>::max()};
    std::array<std::uint8_t,32768>window{};std::uint64_t produced{};
    std::array<std::uint8_t,65536>chunk{};std::size_t used{};
    void emit(std::uint8_t b){if(produced>=output_limit)throw std::runtime_error("ZIP entry exceeds declared uncompressed size");window[std::size_t(produced)&32767]=b;++produced;chunk[used++]=b;if(used==chunk.size())flush();}
    void copy(std::uint32_t dist,std::uint32_t len){if(!dist||dist>32768||dist>produced)throw std::runtime_error("invalid deflate distance");for(std::uint32_t i=0;i<len;++i)emit(window[std::size_t(produced-dist)&32767]);}
    void flush(){if(!used)return;write(chunk.data(),used);crc=crc32_update(crc,chunk.data(),used);count+=used;used=0;}
};

inline void inflate_block(BitReader&br,const Huffman&lit,const Huffman&dist,Sink&out){
    static constexpr std::array<std::uint16_t,29> lb={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
    static constexpr std::array<std::uint8_t,29> le={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
    static constexpr std::array<std::uint16_t,30> db={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
    static constexpr std::array<std::uint8_t,30> de={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
    for(;;){int s=lit.decode(br);if(s<256){out.emit(std::uint8_t(s));continue;}if(s==256)return;if(s<257||s>285)throw std::runtime_error("invalid deflate length symbol");auto i=std::size_t(s-257);std::uint32_t len=lb[i]+(le[i]?br.bits(le[i]):0);int ds=dist.decode(br);if(ds<0||ds>=30)throw std::runtime_error("invalid deflate distance symbol");std::uint32_t d=db[std::size_t(ds)]+(de[std::size_t(ds)]?br.bits(de[std::size_t(ds)]):0);out.copy(d,len);}
}
inline void inflate_raw(BufferedInput&in,Sink&out){BitReader br(in);bool final=false;while(!final){final=br.bits(1)!=0;unsigned type=br.bits(2);if(type==0){br.align_byte();auto len=br.bits(16),nlen=br.bits(16);if((len^0xffffu)!=nlen)throw std::runtime_error("invalid stored deflate block");for(unsigned i=0;i<len;++i)out.emit(std::uint8_t(br.bits(8)));}else if(type==1){std::vector<std::uint8_t>ll(288),dd(32,5);for(int i=0;i<=143;++i)ll[i]=8;for(int i=144;i<=255;++i)ll[i]=9;for(int i=256;i<=279;++i)ll[i]=7;for(int i=280;i<=287;++i)ll[i]=8;inflate_block(br,Huffman(ll),Huffman(dd),out);}else if(type==2){unsigned hlit=br.bits(5)+257,hdist=br.bits(5)+1,hclen=br.bits(4)+4;static constexpr std::array<int,19>order={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};std::vector<std::uint8_t>cl(19);for(unsigned i=0;i<hclen;++i)cl[std::size_t(order[i])]=std::uint8_t(br.bits(3));Huffman ch(cl);std::vector<std::uint8_t>all;all.reserve(hlit+hdist);while(all.size()<hlit+hdist){int s=ch.decode(br);if(s<=15)all.push_back(std::uint8_t(s));else if(s==16){if(all.empty())throw std::runtime_error("deflate repeat without previous length");unsigned n=br.bits(2)+3;auto v=all.back();if(all.size()+n>hlit+hdist)throw std::runtime_error("deflate code length overflow");all.insert(all.end(),n,v);}else if(s==17){unsigned n=br.bits(3)+3;if(all.size()+n>hlit+hdist)throw std::runtime_error("deflate zero repeat overflow");all.insert(all.end(),n,0);}else if(s==18){unsigned n=br.bits(7)+11;if(all.size()+n>hlit+hdist)throw std::runtime_error("deflate long zero repeat overflow");all.insert(all.end(),n,0);}else throw std::runtime_error("bad deflate code length symbol");}std::vector<std::uint8_t>ll(all.begin(),all.begin()+hlit),dd(all.begin()+hlit,all.end());if(ll.size()<=256||ll[256]==0)throw std::runtime_error("deflate tree lacks end code");bool anyDist=std::any_of(dd.begin(),dd.end(),[](auto x){return x!=0;});if(!anyDist)dd.assign(1,1);inflate_block(br,Huffman(ll),Huffman(dd),out);}else throw std::runtime_error("reserved deflate block type");}out.flush();}

class Archive {
public:
    explicit Archive(fs::path path):path_(std::move(path)){parse();}
    const std::vector<Entry>& entries()const{return entries_;}
    const Entry* find(std::string_view name)const{auto key=lower_ascii(std::string(name));for(const auto&e:entries_)if(lower_ascii(e.name)==key)return &e;return nullptr;}
    void extract(const Entry&e,const std::function<void(const std::uint8_t*,std::size_t)>&writer)const{
        if(e.directory)throw std::runtime_error("cannot extract ZIP directory");
        if(e.flags&1)throw std::runtime_error("encrypted ZIP entries are unsupported");
        if(e.method!=0&&e.method!=8)throw std::runtime_error("unsupported ZIP compression method");
        auto dataOff=local_data_offset(e);BufferedInput in(path_,dataOff,e.compressed_size);Sink sink;sink.write=writer;sink.output_limit=e.uncompressed_size;if(e.method==0){std::array<std::uint8_t,65536>b{};std::uint64_t left=e.compressed_size;while(left){auto n=std::size_t(std::min<std::uint64_t>(left,b.size()));in.read(b.data(),n);for(std::size_t i=0;i<n;++i)sink.emit(b[i]);left-=n;}sink.flush();}else inflate_raw(in,sink);if(sink.count!=e.uncompressed_size)throw std::runtime_error("ZIP uncompressed size mismatch");if(sink.crc!=e.crc32)throw std::runtime_error("ZIP CRC32 mismatch");
    }
    std::vector<std::uint8_t> read(const Entry&e,std::uint64_t limit=64ull*1024*1024)const{if(e.uncompressed_size>limit)throw std::runtime_error("ZIP entry exceeds memory read limit");std::vector<std::uint8_t>out;out.reserve(std::size_t(e.uncompressed_size));extract(e,[&](const std::uint8_t*p,std::size_t n){out.insert(out.end(),p,p+n);});return out;}
    void extract_to_file(const Entry&e,const fs::path&dst)const{fs::create_directories(dst.parent_path());if(fs::exists(dst))throw std::runtime_error("ZIP extraction target already exists/aliases another member: "+dst.string());std::ofstream o(dst,std::ios::binary|std::ios::trunc);if(!o)throw std::runtime_error("cannot create extracted ZIP file");try{extract(e,[&](const std::uint8_t*p,std::size_t n){o.write(reinterpret_cast<const char*>(p),std::streamsize(n));if(!o)throw std::runtime_error("write extracted ZIP file failed");});o.close();if(!o)throw std::runtime_error("finalize extracted ZIP file failed");}catch(...){o.close();std::error_code ec;fs::remove(dst,ec);throw;}}
private:
    static std::vector<std::uint8_t> read_at(std::ifstream&f,std::uint64_t off,std::size_t n){if(off>std::uint64_t(std::numeric_limits<std::streamoff>::max()))throw std::runtime_error("ZIP offset too large");f.seekg(std::streamoff(off));if(!f)throw std::runtime_error("ZIP seek failed");std::vector<std::uint8_t>b(n);f.read(reinterpret_cast<char*>(b.data()),std::streamsize(n));if(std::size_t(f.gcount())!=n)throw std::runtime_error("truncated ZIP");return b;}
    static std::uint64_t file_size(std::ifstream&f){f.seekg(0,std::ios::end);auto p=f.tellg();if(p<0)throw std::runtime_error("ZIP size failed");return std::uint64_t(p);}
    static void parse_zip64_extra(const std::uint8_t*p,std::size_t n,bool needU,bool needC,bool needOff,bool needDisk,std::uint64_t&u,std::uint64_t&c,std::uint64_t&o,std::uint32_t&disk){std::size_t q=0;while(q+4<=n){auto tag=rd16(p+q),len=rd16(p+q+2);q+=4;if(q+len>n)throw std::runtime_error("truncated ZIP extra field");if(tag==1){std::size_t z=q,ze=q+len;auto get64=[&](){if(z+8>ze)throw std::runtime_error("truncated ZIP64 extra");auto v=rd64(p+z);z+=8;return v;};auto get32=[&](){if(z+4>ze)throw std::runtime_error("truncated ZIP64 extra");auto v=rd32(p+z);z+=4;return v;};if(needU)u=get64();if(needC)c=get64();if(needOff)o=get64();if(needDisk)disk=get32();return;}q+=len;}if(needU||needC||needOff||needDisk)throw std::runtime_error("missing ZIP64 extra");}
    void parse(){std::ifstream f(path_,std::ios::binary);if(!f)throw std::runtime_error("cannot open ZIP archive");auto sz=file_size(f);if(sz<22)throw std::runtime_error("not a ZIP archive");auto tailN=std::size_t(std::min<std::uint64_t>(sz,65535ull+22ull+20ull));auto tail=read_at(f,sz-tailN,tailN);std::size_t eocd=std::string::npos;for(std::size_t i=tail.size()-22;;--i){if(rd32(tail.data()+i)==0x06054b50u){auto comment=rd16(tail.data()+i+20);if(i+22+comment==tail.size()){eocd=i;break;}}if(i==0)break;}if(eocd==std::string::npos)throw std::runtime_error("ZIP EOCD not found");auto ep=tail.data()+eocd;auto disk=rd16(ep+4),cdDisk=rd16(ep+6),entriesDisk=rd16(ep+8),entries16=rd16(ep+10);std::uint64_t cdSize=rd32(ep+12),cdOff=rd32(ep+16),count=entries16;if(disk||cdDisk||entriesDisk!=entries16)throw std::runtime_error("multi-disk ZIP unsupported");bool z64=entries16==0xffffu||cdSize==0xffffffffu||cdOff==0xffffffffu;if(z64){auto eocdAbs=sz-tailN+eocd;if(eocdAbs<20)throw std::runtime_error("ZIP64 locator missing");auto loc=read_at(f,eocdAbs-20,20);if(rd32(loc.data())!=0x07064b50u||rd32(loc.data()+4)!=0||rd32(loc.data()+16)!=1)throw std::runtime_error("invalid ZIP64 locator");auto zoff=rd64(loc.data()+8);auto zh=read_at(f,zoff,56);if(rd32(zh.data())!=0x06064b50u)throw std::runtime_error("ZIP64 EOCD missing");if(rd32(zh.data()+16)!=0||rd32(zh.data()+20)!=0)throw std::runtime_error("multi-disk ZIP64 unsupported");if(rd64(zh.data()+24)!=rd64(zh.data()+32))throw std::runtime_error("ZIP64 entry count mismatch");count=rd64(zh.data()+32);cdSize=rd64(zh.data()+40);cdOff=rd64(zh.data()+48);}if(count>100000)throw std::runtime_error("ZIP has too many entries");if(cdOff>sz||cdSize>sz-cdOff)throw std::runtime_error("ZIP central directory OOB");std::uint64_t pos=cdOff;entries_.reserve(std::size_t(count));for(std::uint64_t idx=0;idx<count;++idx){auto h=read_at(f,pos,46);if(rd32(h.data())!=0x02014b50u)throw std::runtime_error("invalid ZIP central directory entry");Entry e;e.made_by=rd16(h.data()+4);e.flags=rd16(h.data()+8);e.method=rd16(h.data()+10);e.crc32=rd32(h.data()+16);e.compressed_size=rd32(h.data()+20);e.uncompressed_size=rd32(h.data()+24);auto nl=rd16(h.data()+28),xl=rd16(h.data()+30),cl=rd16(h.data()+32);std::uint32_t diskStart=rd16(h.data()+34);e.external_attr=rd32(h.data()+38);e.local_offset=rd32(h.data()+42);auto var=read_at(f,pos+46,std::size_t(nl)+xl+cl);e.name.assign(reinterpret_cast<const char*>(var.data()),nl);if(e.name.find('\0')!=std::string::npos)throw std::runtime_error("ZIP filename contains NUL");if((e.flags&(1u<<11))!=0){if(!valid_utf8(e.name))throw std::runtime_error("invalid UTF-8 ZIP filename");}else{bool ascii=std::all_of(e.name.begin(),e.name.end(),[](unsigned char c){return c<0x80;});if(!ascii)throw std::runtime_error("non-UTF8 non-ASCII ZIP filename unsupported");}bool nu=e.uncompressed_size==0xffffffffull,nc=e.compressed_size==0xffffffffull,no=e.local_offset==0xffffffffull,nd=diskStart==0xffffu;if(nu||nc||no||nd)parse_zip64_extra(var.data()+nl,xl,nu,nc,no,nd,e.uncompressed_size,e.compressed_size,e.local_offset,diskStart);if(diskStart)throw std::runtime_error("multi-disk ZIP member unsupported");e.directory=!e.name.empty()&&e.name.back()=='/';auto host=std::uint8_t(e.made_by>>8);if(host==3){auto mode=(e.external_attr>>16)&0xffffu;e.unix_symlink=(mode&0170000u)==0120000u;e.directory=e.directory||((mode&0170000u)==0040000u);}entries_.push_back(std::move(e));pos+=46ull+nl+xl+cl;}if(pos>cdOff+cdSize)throw std::runtime_error("ZIP central directory size mismatch");}
    std::uint64_t local_data_offset(const Entry&e)const{std::ifstream f(path_,std::ios::binary);if(!f)throw std::runtime_error("cannot open ZIP");auto h=read_at(f,e.local_offset,30);if(rd32(h.data())!=0x04034b50u)throw std::runtime_error("invalid ZIP local header");auto flags=rd16(h.data()+6),method=rd16(h.data()+8),nl=rd16(h.data()+26),xl=rd16(h.data()+28);if((flags&1)!=(e.flags&1)||method!=e.method)throw std::runtime_error("ZIP local/central metadata mismatch");auto off=e.local_offset+30ull+nl+xl;auto sz=file_size(f);if(off>sz||e.compressed_size>sz-off)throw std::runtime_error("ZIP entry data OOB");return off;}
    fs::path path_;std::vector<Entry>entries_;
};
}
