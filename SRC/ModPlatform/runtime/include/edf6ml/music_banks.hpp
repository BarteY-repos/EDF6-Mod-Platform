#pragma once
// Bundle music banks (MissionBundle "music_banks", Core writes Mods/.edf6ml/shadow/MUSIC_BANKS_V1.tsv).
//
// EDF6 plays music from one bank only: Bgm/CrossFadeBgm/Bgm2/CrossFadeBgm2 (7B27B0, 7B15E0, 7B2EF0, 7B2E30) look the
// cue up in the SeManager's music bank (+8) with 7AA150 and play it with 7AA7B0 (by name) or 7AA700 (by id). That bank is
// loaded once at start-up from APP:/SOUND/ADX/TIKYUUX_MUSIC.ACB, a path the game turns into ./SOUND/PC/..., which no
// file route ever sees. So a Bundle's music is a bank of its own, loaded beside the game's (as EDF 4.1's Bundle does
// for its weapon sounds), and the music call sites ask it when the game's bank does not know the cue.
//
// Sound effects work the same way (Bundle "effect_banks", MissionBundles/<folder>/effects/<name>.acb): PlaySe takes the
// name of a preset of SOUND/SEPRESET.SGO; for a name the game does not have, the preset is filled from a Bundle bank.
//
// Spoken lines ("voice_banks", MissionBundles/<folder>/voices/<name>.awb with <name>_LIST.AWE beside it): the game asks a
// list of voice banks one after another (7B2B00, 7B2C00), and drops and reloads the banks of the voice language when that
// changes (7044A0). A Bundle's banks join that list after the game's last one, so nothing else needs a change.
//
// This header holds what can be tested without the game: the plan parser and the cue id mapping.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace edf6ml::music {
constexpr std::size_t kMaxBanks=64;

struct BankRow { std::string owner; std::string logical; std::string sha256; bool effects=false; bool voice=false; bool list=false; };

inline int HexNibble(char c) noexcept {
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    if(c>='A'&&c<='F')return c-'A'+10;
    return -1;
}
inline bool DecodeHex(std::string_view hx,std::string& out){
    out.clear();if(hx.size()%2)return false;out.reserve(hx.size()/2);
    for(std::size_t i=0;i<hx.size();i+=2){const int a=HexNibble(hx[i]),b=HexNibble(hx[i+1]);if(a<0||b<0)return false;out.push_back(char(a*16+b));}
    return true;
}
inline bool Sha256Hex(std::string_view s) noexcept {
    if(s.size()!=64)return false;
    for(char c:s)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;
    return true;
}
inline char Lower(char c) noexcept { return (c>='A'&&c<='Z')?char(c-'A'+'a'):c; }
// The folder a bank is in, the third of the four parts of its path.
inline std::string_view BankFolder(std::string_view p) noexcept {
    const auto dir=p.substr(0,p.rfind('/'));return dir.substr(dir.rfind('/')+1);
}
inline bool SameFolded(std::string_view a,std::string_view lower) noexcept {
    if(a.size()!=lower.size())return false;
    for(std::size_t i=0;i<a.size();++i)if(Lower(a[i])!=lower[i])return false;
    return true;
}
// MissionBundles/<folder>/music/<name>.acb or .../effects/<name>.acb: plain parts, no drive, no dot parts, nothing the game's path rules rewrite.
inline bool SafeLogical(std::string_view p) noexcept {
    if(p.size()<24||p.size()>240)return false;
    constexpr std::string_view head="missionbundles/";
    for(std::size_t i=0;i<head.size();++i)if(Lower(p[i])!=head[i])return false;
    std::size_t parts=0,s=0;
    while(s<=p.size()){
        const auto q=p.find('/',s);const auto e=q==std::string_view::npos?p.size():q;const auto part=p.substr(s,e-s);
        if(part.empty()||part=="."||part=="..")return false;
        for(unsigned char c:part)if(c<0x20||c=='\\'||c==':'||c=='"'||c=='<'||c=='>'||c=='|'||c=='*'||c=='?')return false;
        ++parts;if(q==std::string_view::npos)break;s=q+1;
    }
    if(parts!=4)return false;
    const auto ext=p.substr(p.size()-4);
    if(SameFolded(BankFolder(p),"voices"))return SameFolded(ext,".awb")||(p.size()>9&&SameFolded(p.substr(p.size()-9),"_list.awe"));
    if(!SameFolded(BankFolder(p),"music")&&!SameFolded(BankFolder(p),"effects"))return false;
    return ext[0]=='.'&&Lower(ext[1])=='a'&&Lower(ext[2])=='c'&&Lower(ext[3])=='b';
}
inline bool ParsePlan(std::string_view text,std::vector<BankRow>& out,std::string* error=nullptr){
    out.clear();
    auto fail=[&](const char* why){if(error)*error=why;out.clear();return false;};
    std::size_t at=0;std::vector<std::string_view> lines;
    while(at<text.size()){auto e=text.find('\n',at);if(e==std::string_view::npos)return fail("missing final newline");auto l=text.substr(at,e-at);if(!l.empty()&&l.back()=='\r')l.remove_suffix(1);lines.push_back(l);at=e+1;}
    if(lines.size()<3||lines.front()!="EDF6ML_MUSIC_BANKS_V1"||lines.back()!="EOF")return fail("bad header or end");
    for(std::size_t i=1;i+1<lines.size();++i){
        const auto l=lines[i];if(!l.empty()&&l.front()=='#')continue;
        const auto t1=l.find('\t');const auto t2=t1==std::string_view::npos?t1:l.find('\t',t1+1);
        if(t1==std::string_view::npos||t2==std::string_view::npos||l.find('\t',t2+1)!=std::string_view::npos)return fail("row needs three fields");
        BankRow r;
        if(!DecodeHex(l.substr(0,t1),r.owner)||r.owner.empty()||r.owner.size()>128)return fail("bad owner");
        if(!DecodeHex(l.substr(t1+1,t2-t1-1),r.logical)||!SafeLogical(r.logical))return fail("bad bank path");
        r.effects=SameFolded(BankFolder(r.logical),"effects");r.voice=SameFolded(BankFolder(r.logical),"voices");
        r.list=r.voice&&SameFolded(std::string_view(r.logical).substr(r.logical.size()-4),".awe");
        r.sha256=std::string(l.substr(t2+1));if(!Sha256Hex(r.sha256))return fail("bad sha256");
        for(const auto& o:out){
            if(o.logical.size()!=r.logical.size())continue;
            bool same=true;for(std::size_t k=0;k<o.logical.size();++k)if(Lower(o.logical[k])!=Lower(r.logical[k])){same=false;break;}
            if(same)return fail("duplicate bank");
        }
        out.push_back(std::move(r));
        if(out.size()>kMaxBanks)return fail("too many banks");
    }
    return true;
}

// The captions of the Bundles' spoken lines (Core writes Mods/.edf6ml/shadow/VOICE_CAPTIONS_V1.tsv), UTF-8, by the
// game's text language: 0 ja, 1 en, 2 kr, 3 cn, 4 sc. English stands in for a language without a text of its own.
constexpr std::size_t kMaxCaptionUnits=2000;   // Core allows 2000 bytes of UTF-8
using VoiceCaption=std::array<std::string,5>;
inline bool ParseCaptions(std::string_view text,std::unordered_map<std::string,VoiceCaption>& out){
    out.clear();
    constexpr std::string_view head="EDF6ML_VOICE_CAPTIONS_V1\n",end="\nEOF\n";
    if(text.size()<head.size()+4||text.substr(0,head.size())!=head||text.substr(text.size()-end.size())!=end)return false;
    text=text.substr(head.size(),text.size()-head.size()-4);
    constexpr std::array<std::string_view,5> languages={"JA","EN","KR","CN","SC"};
    while(!text.empty()){
        const auto e=text.find('\n');if(e==std::string_view::npos){out.clear();return false;}
        const auto l=text.substr(0,e);text.remove_prefix(e+1);if(!l.empty()&&l.front()=='#')continue;
        const auto t1=l.find('\t'),t2=t1==std::string_view::npos?t1:l.find('\t',t1+1);
        std::size_t language=languages.size();std::string caption;
        if(t2!=std::string_view::npos)for(std::size_t i=0;i<languages.size();++i)if(l.substr(t1+1,t2-t1-1)==languages[i])language=i;
        if(language==languages.size()||t1==0||t1>64||!DecodeHex(l.substr(t2+1),caption)||caption.empty()){out.clear();return false;}
        out[std::string(l.substr(0,t1))][language]=std::move(caption);
    }
    return true;
}
inline const std::string& CaptionFor(const VoiceCaption& c,std::int32_t language) noexcept {
    return language>=0&&language<5&&!c[std::size_t(language)].empty()?c[std::size_t(language)]:c[1];
}
// How long the game keeps a caption of this text at least, in seconds, as it counts its own (0x7B1D68).
inline float CaptionSeconds(std::wstring_view s) noexcept {
    float t=0;
    for(const wchar_t c:s)t+=c==0x3001?0.3f:(c==0x2026||c==0x3002||c==0x30FC||c==0xFF01||c==0xFF1F)?0.7f:0.25f;
    return t;
}
// A caption higher than its box of 4 lines of 32 px scrolls between two moments the game derives from the number of
// letters, so a long one moves only when its recording is over. This spreads the lines over the recording, 0.75 s ahead,
// and never later than the game had it. False: nothing to change.
inline bool CaptionScroll(float recording,float height,float& start,float& end) noexcept {
    constexpr float line=32.0f,visible=4.0f,ahead=0.75f;
    const float lines=std::round(height/line);
    if(!(recording>0.25f&&recording<180.0f)||!(lines>visible)||lines>1000.0f||std::fabs(height/line-lines)>=0.01f)return false;
    const float each=recording/lines,lead=std::min(ahead,(visible-1.0f)*each);
    const float s=std::min(start,(visible-1.0f)*each-lead),e=std::min(end,(lines-1.0f)*each-lead);
    if(!(s>=0.0f&&e>s+0.05f)||!(s<start-0.05f||e<end-0.05f))return false;
    start=s;end=e;return true;
}

// The name PlaySe was given, as a cue name of a Bundle bank (the editor allows A-Z a-z 0-9 _, at most 64). Anything
// else, the game's Japanese preset names among them, is not a Bundle's.
inline bool CueFromWide(const wchar_t* name,std::array<char,65>& out) noexcept {
    if(!name)return false;
    std::size_t n=0;
    for(;name[n];++n){
        const wchar_t c=name[n];
        if(n>=64||!((c>=L'0'&&c<=L'9')||(c>=L'A'&&c<=L'Z')||(c>=L'a'&&c<=L'z')||c==L'_'))return false;
        out[n]=char(c);
    }
    out[n]=0;return n>0;
}

// Cue ids of a Bundle bank, as the music functions see them. The game compares the id of the cue it is asked for
// with the id of the cue now playing (7A8920) to skip a restart, and passes the id from 7AA150 to 7AA700. A Bundle
// bank's id is handed out marked with its bank, so it never equals a game id or another bank's.
constexpr std::int32_t kMark=0x40000000;
constexpr std::int32_t kRawLimit=0x100000;
inline bool Mappable(std::size_t bank,std::int32_t raw) noexcept { return bank<kMaxBanks&&raw>=0&&raw<kRawLimit; }
inline std::int32_t MapId(std::size_t bank,std::int32_t raw) noexcept { return kMark|std::int32_t(bank<<20)|raw; }
inline bool IsMapped(std::int32_t id) noexcept { return id>=kMark; }
inline std::size_t BankOf(std::int32_t id) noexcept { return std::size_t((id&~kMark)>>20); }
inline std::int32_t RawOf(std::int32_t id) noexcept { return id&(kRawLimit-1); }
static_assert(kMaxBanks<=(1u<<10));
}
