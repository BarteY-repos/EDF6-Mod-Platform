#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace edf6ml::source_snapshot {
constexpr std::string_view kFormat="EDF6ML_SOURCE_SNAPSHOT_V2";
constexpr std::size_t kMaxDecodedPath=4096;
struct Row { char kind=0; std::string_view path_hex{}; std::uint64_t size=0; std::uint64_t mtime_ns=0; };

inline bool ParseU64(std::string_view s,std::uint64_t& out) noexcept {
    if(s.empty())return false;
    std::uint64_t v=0;
    for(char c:s){
        if(c<'0'||c>'9')return false;
        const unsigned d=unsigned(c-'0');
        if(v>(UINT64_MAX-d)/10)return false;
        v=v*10+d;
    }
    out=v;return true;
}
inline int Nibble(char c) noexcept {if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;return -1;}
inline bool DecodeHex(std::string_view hex,char* out,std::size_t cap,std::size_t& n) noexcept {
    n=0;if((hex.size()&1)!=0||hex.size()/2+1>cap)return false;
    for(std::size_t i=0;i<hex.size();i+=2){int a=Nibble(hex[i]),b=Nibble(hex[i+1]);if(a<0||b<0)return false;const unsigned char c=static_cast<unsigned char>((a<<4)|b);if(c==0)return false;out[n++]=char(c);}out[n]=0;return true;
}
inline bool ParseRow(std::string_view line,Row& r) noexcept {
    r={};std::size_t a=line.find('\t');if(a==std::string_view::npos||a!=1)return false;r.kind=line[0];if(r.kind!='R'&&r.kind!='F'&&r.kind!='D'&&r.kind!='M')return false;
    std::size_t b=line.find('\t',a+1);if(b==std::string_view::npos)return false;std::size_t c=line.find('\t',b+1);if(c==std::string_view::npos||line.find('\t',c+1)!=std::string_view::npos)return false;
    r.path_hex=line.substr(a+1,b-a-1);if(r.kind=='R'){if(!r.path_hex.empty())return false;}else if(r.path_hex.empty())return false;
    if(!ParseU64(line.substr(b+1,c-b-1),r.size)||!ParseU64(line.substr(c+1),r.mtime_ns))return false;
    if((r.kind=='R'||r.kind=='D'||r.kind=='M')&&r.size!=0)return false;
    return true;
}
}
