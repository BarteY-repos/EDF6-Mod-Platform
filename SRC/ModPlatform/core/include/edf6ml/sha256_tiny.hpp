#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#ifdef _WIN32
#include <windows.h>
#endif

namespace mppp::sha256tiny {
struct Ctx { std::uint32_t h[8]; std::uint64_t total=0; std::uint8_t buf[64]{}; std::size_t used=0; };
constexpr std::uint32_t K[64]={
0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u};
inline std::uint32_t rr(std::uint32_t x,int n){return (x>>n)|(x<<(32-n));}
inline void init(Ctx& c){ const std::uint32_t v[8]={0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u}; std::memcpy(c.h,v,sizeof(v)); c.total=0;c.used=0; }
inline void block(Ctx& c,const std::uint8_t* p){ std::uint32_t w[64]; for(int i=0;i<16;i++)w[i]=(std::uint32_t(p[i*4])<<24)|(std::uint32_t(p[i*4+1])<<16)|(std::uint32_t(p[i*4+2])<<8)|p[i*4+3]; for(int i=16;i<64;i++){auto s0=rr(w[i-15],7)^rr(w[i-15],18)^(w[i-15]>>3);auto s1=rr(w[i-2],17)^rr(w[i-2],19)^(w[i-2]>>10);w[i]=w[i-16]+s0+w[i-7]+s1;} auto a=c.h[0],b=c.h[1],cc=c.h[2],d=c.h[3],e=c.h[4],f=c.h[5],g=c.h[6],h=c.h[7]; for(int i=0;i<64;i++){auto S1=rr(e,6)^rr(e,11)^rr(e,25);auto ch=(e&f)^((~e)&g);auto t1=h+S1+ch+K[i]+w[i];auto S0=rr(a,2)^rr(a,13)^rr(a,22);auto maj=(a&b)^(a&cc)^(b&cc);auto t2=S0+maj;h=g;g=f;f=e;e=d+t1;d=cc;cc=b;b=a;a=t1+t2;} c.h[0]+=a;c.h[1]+=b;c.h[2]+=cc;c.h[3]+=d;c.h[4]+=e;c.h[5]+=f;c.h[6]+=g;c.h[7]+=h; }
inline void update(Ctx& c,const void* data,std::size_t n){auto p=static_cast<const std::uint8_t*>(data);c.total+=n;while(n){std::size_t take=(64-c.used<n)?64-c.used:n;std::memcpy(c.buf+c.used,p,take);c.used+=take;p+=take;n-=take;if(c.used==64){block(c,c.buf);c.used=0;}}}
inline std::array<std::uint8_t,32> final(Ctx& c){std::uint64_t bits=c.total*8;c.buf[c.used++]=0x80;if(c.used>56){while(c.used<64)c.buf[c.used++]=0;block(c,c.buf);c.used=0;}while(c.used<56)c.buf[c.used++]=0;for(int i=7;i>=0;i--)c.buf[c.used++]=std::uint8_t(bits>>(i*8));block(c,c.buf);std::array<std::uint8_t,32> o{};for(int i=0;i<8;i++){o[i*4]=std::uint8_t(c.h[i]>>24);o[i*4+1]=std::uint8_t(c.h[i]>>16);o[i*4+2]=std::uint8_t(c.h[i]>>8);o[i*4+3]=std::uint8_t(c.h[i]);}return o;}
inline std::array<std::uint8_t,32> bytes(const void* data,std::size_t n){Ctx c;init(c);update(c,data,n);return final(c);}
#ifdef _WIN32
inline bool file(const wchar_t* path,std::array<std::uint8_t,32>& out){
HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);if(h==INVALID_HANDLE_VALUE)return false;
Ctx c;init(c);std::uint8_t buf[1<<16];DWORD got=0;bool ok=true;
for(;;){got=0;if(!ReadFile(h,buf,sizeof(buf),&got,nullptr)){ok=false;break;}if(!got)break;update(c,buf,got);}CloseHandle(h);if(!ok)return false;out=final(c);return true;
}
#endif
} // namespace
