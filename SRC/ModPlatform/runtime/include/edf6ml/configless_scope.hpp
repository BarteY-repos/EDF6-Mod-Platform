#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include "mission_scope.hpp"

namespace edf6ml::configless {
constexpr std::string_view kModeListFormat="#format\tmppp-mode-config-list-v1";
constexpr std::string_view kModeListColumns="#slot\tbundle_id\tpack_id\tapp_path\tsha256";
constexpr std::string_view kGenerationPrefix="#generation\t";
constexpr std::string_view kContentGenerationPrefix="#content_generation\t";
constexpr std::string_view kModePathPrefix="app:/MissionBundles/_runtime/ModeConfigs/";

struct ModeConfigEntry { int slot=-1;std::string_view bundle_id{},pack_id{},app_path{},sha256{}; };
struct ParsedModeConfigList { std::array<ModeConfigEntry,97> entries{};std::size_t count=0;std::array<char,33> generation{};std::array<char,25> content_generation{}; };

inline bool IsLowerHex(std::string_view s,std::size_t n) noexcept { if(s.size()!=n)return false;for(char c:s)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;return true; }
inline bool SafeLogicalId(std::string_view s) noexcept { if(s.empty()||s.size()>64)return false;for(char c:s)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'))return false;return true; }
inline bool CopyToken(std::string_view s,char* out,std::size_t cap) noexcept { if(s.size()+1>cap)return false;for(std::size_t i=0;i<s.size();++i)out[i]=s[i];out[s.size()]=0;return true; }
inline bool ParseTwoDigitSlot(std::string_view s,int& slot) noexcept { if(s.size()!=2||s[0]<'0'||s[0]>'9'||s[1]<'0'||s[1]>'9')return false;slot=(s[0]-'0')*10+(s[1]-'0');return edf6ml::mission::ValidSlot(slot); }
inline bool Split5(std::string_view row,std::array<std::string_view,5>& f) noexcept { std::size_t start=0;for(std::size_t i=0;i<4;++i){auto t=row.find('\t',start);if(t==std::string_view::npos)return false;f[i]=row.substr(start,t-start);start=t+1;}if(row.find('\t',start)!=std::string_view::npos)return false;f[4]=row.substr(start);for(auto x:f)if(x.empty())return false;return true; }
inline bool NextLine(std::string_view text,std::size_t& pos,std::string_view& line) noexcept { if(pos>text.size())return false;auto nl=text.find('\n',pos);auto end=nl==std::string_view::npos?text.size():nl;line=text.substr(pos,end-pos);if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);pos=nl==std::string_view::npos?text.size()+1:nl+1;return true; }
inline wchar_t LowerAsciiWide(wchar_t c) noexcept { return (c>=L'A'&&c<=L'Z')?wchar_t(c-L'A'+L'a'):c; }
inline bool PreparedAppPathMatchesCri(std::wstring_view app,std::wstring_view cri) noexcept {
    constexpr std::wstring_view appPrefix=L"app:/",criPrefix=L"/cri_bind/";
    if(app.size()<=appPrefix.size()||cri.size()<=criPrefix.size())return false;
    for(std::size_t i=0;i<appPrefix.size();++i)if(LowerAsciiWide(app[i])!=LowerAsciiWide(appPrefix[i]))return false;
    for(std::size_t i=0;i<criPrefix.size();++i)if(LowerAsciiWide(cri[i])!=LowerAsciiWide(criPrefix[i]))return false;
    auto a=app.substr(appPrefix.size()),c=cri.substr(criPrefix.size());if(a.size()!=c.size())return false;
    for(std::size_t i=0;i<a.size();++i){wchar_t x=a[i]==L'\\'?L'/':LowerAsciiWide(a[i]);wchar_t y=c[i]==L'\\'?L'/':LowerAsciiWide(c[i]);if(x!=y)return false;}return true;
}

inline bool ParseActiveSlotMapGeneration(std::string_view text,std::array<bool,100>& slots,std::array<bool,100>& mode_required,std::array<char,33>& generation) noexcept {
    slots.fill(false);mode_required.fill(false);generation.fill(0);
    std::size_t pos=0;std::string_view line;bool sawHeader=false,sawGen=false;constexpr std::string_view header="#slot\tbundle_folder\tpack_root\tbundle_id\tpack_id";
    while(NextLine(text,pos,line)){
        if(line.empty())continue;
        if(!sawHeader){if(line.size()>=3&&static_cast<unsigned char>(line[0])==0xef&&static_cast<unsigned char>(line[1])==0xbb&&static_cast<unsigned char>(line[2])==0xbf)line.remove_prefix(3);if(line!=header)return false;sawHeader=true;continue;}
        if(line.starts_with(kGenerationPrefix)){if(sawGen)return false;auto g=line.substr(kGenerationPrefix.size());if(!IsLowerHex(g,32)||!CopyToken(g,generation.data(),generation.size()))return false;sawGen=true;continue;}
        if(line.front()=='#')continue;
        std::array<std::string_view,5> f{};std::size_t start=0;
        for(std::size_t i=0;i<4;++i){auto t=line.find('\t',start);if(t==std::string_view::npos)return false;f[i]=line.substr(start,t-start);start=t+1;}
        if(line.find('\t',start)!=std::string_view::npos)return false;
        f[4]=line.substr(start);for(auto x:f)if(x.empty())return false;
        int slot=-1;if(!ParseTwoDigitSlot(f[0],slot)||slots[std::size_t(slot)])return false;
        slots[std::size_t(slot)]=true;mode_required[std::size_t(slot)]=(f[3]!="legacy.loose");
    }
    if(!sawHeader||!sawGen){slots.fill(false);mode_required.fill(false);generation.fill(0);return false;}return true;
}
inline bool ParseActiveSlotMapGeneration(std::string_view text,std::array<bool,100>& slots,std::array<char,33>& generation) noexcept { std::array<bool,100> mode_required{};return ParseActiveSlotMapGeneration(text,slots,mode_required,generation); }

inline bool ParseModeConfigList(std::string_view text,const std::array<bool,100>& required,std::string_view expected_generation,ParsedModeConfigList& out) noexcept {
    out=ParsedModeConfigList{};if(!IsLowerHex(expected_generation,32))return false;std::size_t pos=0;std::string_view line;
    if(!NextLine(text,pos,line)||line!=kModeListFormat)return false;
    if(!NextLine(text,pos,line)||!line.starts_with(kGenerationPrefix))return false;
    auto gen=line.substr(kGenerationPrefix.size());
    if(gen!=expected_generation||!IsLowerHex(gen,32)||!CopyToken(gen,out.generation.data(),out.generation.size()))return false;
    if(!NextLine(text,pos,line)||!line.starts_with(kContentGenerationPrefix))return false;
    auto content=line.substr(kContentGenerationPrefix.size());
    if(!(content=="empty"||IsLowerHex(content,24))||!CopyToken(content,out.content_generation.data(),out.content_generation.size()))return false;
    if(!NextLine(text,pos,line)||line!=kModeListColumns)return false;
    std::array<bool,100> seen{};bool eof=false;
    while(NextLine(text,pos,line)){
        if(line.empty())continue;
        if(eof)return false;
        if(line=="EOF"){eof=true;continue;}
        if(line.front()=='#')return false;
        if(out.count>=out.entries.size())return false;
        std::array<std::string_view,5> f{};
        if(!Split5(line,f))return false;
        int slot=-1;if(!ParseTwoDigitSlot(f[0],slot)||!required[std::size_t(slot)]||seen[std::size_t(slot)])return false;
        if(!SafeLogicalId(f[1])||!SafeLogicalId(f[2])||!IsLowerHex(f[4],64))return false;
        if(content=="empty")return false;
        char ss[3]={char('0'+slot/10),char('0'+slot%10),0};std::array<char,256> expected{};std::size_t n=0;
        const auto emit=[&](std::string_view x)->bool{if(n+x.size()>=expected.size())return false;for(char c:x)expected[n++]=c;return true;};
        if(!emit(kModePathPrefix)||!emit(content)||!emit("/MP")||!emit(std::string_view(ss,2))||!emit("_")||!emit(f[1])||!emit("_")||!emit(f[2])||!emit(".sgo"))return false;
        if(f[3]!=std::string_view(expected.data(),n))return false;
        for(std::size_t i=0;i<out.count;++i)
            if(out.entries[i].bundle_id==f[1]&&out.entries[i].pack_id==f[2])return false;
        seen[std::size_t(slot)]=true;out.entries[out.count++]={slot,f[1],f[2],f[3],f[4]};
    }
    if(!eof)return false;
    std::size_t requiredCount=0;for(std::size_t i=0;i<required.size();++i)if(required[i]){++requiredCount;if(!seen[i]&&out.count>0)return false;}
    if(out.count==0)return content=="empty"&&requiredCount==0;
    return content!="empty"&&requiredCount==out.count;
}

inline int HexNibble(char c) noexcept { if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;return -1; }
inline bool ParseSha(std::string_view s,std::array<std::uint8_t,32>& out) noexcept { if(s.size()!=64)return false;for(std::size_t i=0;i<32;++i){int a=HexNibble(s[i*2]),b=HexNibble(s[i*2+1]);if(a<0||b<0)return false;out[i]=std::uint8_t((a<<4)|b);}return true; }
inline bool WidenAscii(std::string_view s,std::array<wchar_t,384>& out,std::size_t& n) noexcept { if(s.empty()||s.size()+1>out.size())return false;for(std::size_t i=0;i<s.size();++i){auto c=static_cast<unsigned char>(s[i]);if(c<0x20||c>0x7e)return false;out[i]=wchar_t(c);}out[s.size()]=0;n=s.size();return true; }
}
