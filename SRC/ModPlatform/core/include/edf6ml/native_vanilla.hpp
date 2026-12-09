#pragma once
#include <array>
#include <chrono>
#include <cstdint>
#include <limits>
#include <set>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include "edf6ml/native_atomic_file.hpp"
#include "edf6ml/native_cpk.hpp"
#include "edf6ml/sha256_tiny.hpp"
namespace edf6ml::core::vanilla {
namespace fs=std::filesystem;
inline constexpr std::array<std::string_view,4> kArchives={"Root.cpk","Chunk01.cpk","Chunk02.cpk","DX11.cpk"};
inline std::string fold(std::string s){for(auto&c:s)if(c>='A'&&c<='Z')c=char(c+32);return s;}
inline std::string utf8(const fs::path&p){auto u=p.generic_u8string();return {reinterpret_cast<const char*>(u.data()),u.size()};}
inline fs::path find_ci(const fs::path&root,std::string_view name){fs::path hit;for(const auto&e:fs::directory_iterator(root))if(e.is_regular_file()&&fold(utf8(e.path().filename()))==fold(std::string(name))){if(!hit.empty())throw std::runtime_error("case-colliding EDF6 CPK: "+std::string(name));hit=e.path();}return hit;}
inline std::string hex(const std::array<std::uint8_t,32>&h){static constexpr char d[]="0123456789abcdef";std::string o(64,'0');for(std::size_t i=0;i<32;++i){o[i*2]=d[h[i]>>4];o[i*2+1]=d[h[i]&15];}return o;}
inline std::string archive_metadata(const fs::path&game){std::string s="EDF6ML_VANILLA_ARCHIVE_IDENTITY_V1\n";for(auto n:kArchives){auto p=find_ci(game,n);if(p.empty())continue;const auto raw_size=fs::file_size(p);if(raw_size>std::numeric_limits<std::uint64_t>::max())throw std::runtime_error("CPK file size exceeds uint64");const auto st=std::chrono::duration_cast<std::chrono::nanoseconds>(fs::last_write_time(p).time_since_epoch()).count();s+=fold(utf8(p.filename()));s+='\t';s+=std::to_string(static_cast<unsigned long long>(static_cast<std::uint64_t>(raw_size)));s+='\t';s+=std::to_string(static_cast<long long>(st));s+='\n';}return s;}
inline std::string archive_identity(const fs::path&game){auto s=archive_metadata(game);return hex(mppp::sha256tiny::bytes(s.data(),s.size()));}
inline std::string key_for(const fs::path&game,std::string_view logical){std::string s=fold(std::string(logical));s+='\n';s+=archive_metadata(game);return hex(mppp::sha256tiny::bytes(s.data(),s.size()));}
struct PresenceIndex{
    std::set<std::string> keys;
    static std::string key(std::string v){std::replace(v.begin(),v.end(),'\\','/');return fold(std::move(v));}
    explicit PresenceIndex(const fs::path&game){for(auto n:kArchives){auto p=find_ci(game,n);if(p.empty())continue;auto idx=cpk::index(p);for(const auto&e:idx.entries)keys.insert(key(e.path));}}
    bool contains(std::string_view logical)const{return keys.count(key(std::string(logical)))!=0;}
};
inline std::vector<std::uint8_t> read_file(const fs::path&p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("cannot read vanilla cache");return {std::istreambuf_iterator<char>(f),{}};}
inline std::string trim_ascii(std::string s){while(!s.empty()&&(s.back()=='\r'||s.back()=='\n'||s.back()==' '||s.back()=='\t'))s.pop_back();std::size_t i=0;while(i<s.size()&&(s[i]==' '||s[i]=='\t'||s[i]=='\r'||s[i]=='\n'))++i;return s.substr(i);}
inline std::vector<std::uint8_t> read_cached(const fs::path&game,const fs::path&mods,std::string_view logical){auto base=mods/".edf6ml"/"cache"/"vanilla"/key_for(game,logical);auto cache=base;cache+=L".bin";auto sha=base;sha+=L".sha256";if(fs::is_regular_file(cache)&&fs::is_regular_file(sha)){auto b=read_file(cache);std::ifstream sf(sha,std::ios::binary);std::string expected((std::istreambuf_iterator<char>(sf)),{});expected=trim_ascii(expected);if(expected.size()==64&&fold(expected)==hex(mppp::sha256tiny::bytes(b.data(),b.size())))return b;}std::error_code ec;fs::remove(cache,ec);ec.clear();fs::remove(sha,ec);std::vector<std::vector<std::uint8_t>> hits;for(auto n:kArchives){auto p=find_ci(game,n);if(p.empty())continue;auto idx=cpk::index(p);if(auto*e=cpk::find(idx,logical))hits.push_back(cpk::read_entry(idx,*e));}if(hits.empty())throw std::runtime_error("vanilla resource not found in EDF6 CPKs: "+std::string(logical));auto h0=mppp::sha256tiny::bytes(hits.front().data(),hits.front().size());for(std::size_t i=1;i<hits.size();++i)if(mppp::sha256tiny::bytes(hits[i].data(),hits[i].size())!=h0)throw std::runtime_error("ambiguous differing vanilla CPK providers: "+std::string(logical));auto digest=hex(h0);atomicfile::write(cache,hits.back());atomicfile::write(sha,digest+"\n");return hits.back();}
}
