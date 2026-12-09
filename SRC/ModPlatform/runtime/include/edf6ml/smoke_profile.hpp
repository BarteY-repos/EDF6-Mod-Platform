#pragma once
#include <cstdint>
#include <string_view>

namespace edf6ml::runtime {
enum class SmokeProfile : std::uint8_t { Full, Bootstrap, Vfs, Legacy, Mission };

inline constexpr const char* SmokeProfileName(SmokeProfile p) noexcept {
    switch(p){
        case SmokeProfile::Bootstrap:return "bootstrap";
        case SmokeProfile::Vfs:return "vfs";
        case SmokeProfile::Legacy:return "legacy";
        case SmokeProfile::Mission:return "mission";
        default:return "full";
    }
}
inline constexpr bool SmokeHasVfs(SmokeProfile p) noexcept { return p!=SmokeProfile::Bootstrap; }
inline constexpr bool SmokeHasLegacy(SmokeProfile p) noexcept { return p==SmokeProfile::Legacy || p==SmokeProfile::Full; }
inline constexpr bool SmokeHasMission(SmokeProfile p) noexcept { return p==SmokeProfile::Mission || p==SmokeProfile::Full; }

inline constexpr SmokeProfile ParseSmokeProfile(std::string_view value,bool* recognized=nullptr) noexcept {
    SmokeProfile p=SmokeProfile::Bootstrap;
    bool ok=true;
    if(value=="full")p=SmokeProfile::Full;
    else if(value=="bootstrap")p=SmokeProfile::Bootstrap;
    else if(value=="vfs")p=SmokeProfile::Vfs;
    else if(value=="legacy")p=SmokeProfile::Legacy;
    else if(value=="mission")p=SmokeProfile::Mission;
    else ok=false;
    if(recognized)*recognized=ok;
    return p;
}
}
