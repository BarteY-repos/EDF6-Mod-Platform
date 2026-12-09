#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <windows.h>

namespace mppp::nativeui {

// Canonical EDF6 PC 2025-01-19 image. This module intentionally uses the game's
// own HUiMessageBox path rather than creating a Win32 window.
constexpr std::uintptr_t kInitParamCtorRva      = 0x8E44E0; // ui::HUiMessageBox::InitParam ctor
constexpr std::uintptr_t kInitParamBaseDtorRva = 0x0008E540; // compiler-emitted base cleanup used by native caller
constexpr std::uintptr_t kNativeWStringAssignRva = 0x0003D450;
constexpr std::uintptr_t kNativeWStringDtorRva   = 0x0003D3C0;
constexpr std::uintptr_t kCreateUiFromLayoutRva  = 0x0119C600;
constexpr std::uintptr_t kUiAnchorGlobalRva      = 0x020B2960;
constexpr std::uintptr_t kMessageBoxLayoutRva    = 0x01763050; // app:/UI/lyt_HUiMessageBox.sgo
constexpr std::uintptr_t kNativeWarningOracleRva = 0x00900769;

constexpr std::array<std::uint8_t,16> kSigInitParamCtor={
    0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0xe8,0x32,0x7e,0x7a,0xff,0x48,0x8d};
constexpr std::array<std::uint8_t,16> kSigInitParamBaseDtor={
    0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xec,0x20,0x48};
constexpr std::array<std::uint8_t,16> kSigWStringAssign={
    0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x57};
constexpr std::array<std::uint8_t,16> kSigWStringDtor={
    0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0x51,0x18,0x48,0x8b,0xd9,0x48,0x83,0xfa};
constexpr std::array<std::uint8_t,16> kSigCreateUiFromLayout={
    0x40,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x8d,0x6c};
constexpr std::array<std::uint8_t,22> kSigNativeWarningOracle={
    0x48,0x8b,0x05,0xf0,0x21,0x7b,0x01,0x48,0x85,0xc0,0x48,0x8d,0x88,0x78,0xff,0xff,0xff,0x75,0x03,0x48,0x8b,0xcf};

inline PBYTE gEdfBase=nullptr;

template<std::size_t N>
inline bool Exact(PBYTE b,std::uintptr_t rva,const std::array<std::uint8_t,N>& sig) noexcept {
    return b && std::memcmp(b+rva,sig.data(),N)==0;
}
inline bool ExactUtf16(PBYTE b,std::uintptr_t rva,const char16_t* s) noexcept {
    if(!b||!s)return false;
    std::size_t n=0;while(s[n])++n;
    return std::memcmp(b+rva,s,(n+1)*sizeof(char16_t))==0;
}
inline bool ValidateWStringAssign(PBYTE b) noexcept {
    return Exact(b,kNativeWStringAssignRva,kSigWStringAssign);
}
inline bool ValidateSites(PBYTE b) noexcept {
    return Exact(b,kInitParamCtorRva,kSigInitParamCtor)&&
           Exact(b,kInitParamBaseDtorRva,kSigInitParamBaseDtor)&&
           Exact(b,kNativeWStringAssignRva,kSigWStringAssign)&&
           Exact(b,kNativeWStringDtorRva,kSigWStringDtor)&&
           Exact(b,kCreateUiFromLayoutRva,kSigCreateUiFromLayout)&&
           Exact(b,kNativeWarningOracleRva,kSigNativeWarningOracle)&&
           ExactUtf16(b,kMessageBoxLayoutRva,u"app:/UI/lyt_HUiMessageBox.sgo");
}
inline void Prepare(PBYTE b) noexcept {gEdfBase=b;}

struct NativeWeakUiRef { void* object=nullptr; void* control=nullptr; };
static_assert(sizeof(NativeWeakUiRef)==16,"native weak UI ref ABI");

inline void ReleaseWeakRef(NativeWeakUiRef& ref) noexcept {
    auto* ctrl=static_cast<std::uint8_t*>(ref.control);
    ref.object=nullptr;ref.control=nullptr;
    if(!ctrl)return;
    const int prev=__atomic_fetch_sub(reinterpret_cast<int*>(ctrl+0x0c),1,__ATOMIC_ACQ_REL);
    if(prev==1){
        auto** vt=*reinterpret_cast<void***>(ctrl);
        if(vt&&vt[1]){
            using DestroyWeakFn=void(__fastcall*)(void*);
            reinterpret_cast<DestroyWeakFn>(vt[1])(ctrl);
        }
    }
}

inline std::size_t WLen(const wchar_t* s) noexcept {std::size_t n=0;if(s)while(s[n])++n;return n;}

inline bool ShowMessageBox(const wchar_t* text) noexcept {
    if(!gEdfBase||!text||!*text)return false;
    auto anchor=*reinterpret_cast<std::uint8_t**>(gEdfBase+kUiAnchorGlobalRva);
    if(!anchor)return false;
    auto* uiFactory=anchor-0x88; // exact transform used by EDF+0x900769 native warning path

    alignas(16) std::array<std::uint8_t,0x148> param{};
    using InitCtorFn=void*(__fastcall*)(void*);
    using WAssignFn=void*(__fastcall*)(void*,const wchar_t*,std::size_t);
    using WDtorFn=void(__fastcall*)(void*);
    using ParamBaseDtorFn=void(__fastcall*)(void*);
    using CreateFn=NativeWeakUiRef*(__fastcall*)(void*,NativeWeakUiRef*,const wchar_t*,void*);

    auto ctor=reinterpret_cast<InitCtorFn>(gEdfBase+kInitParamCtorRva);
    auto assign=reinterpret_cast<WAssignFn>(gEdfBase+kNativeWStringAssignRva);
    auto wdtor=reinterpret_cast<WDtorFn>(gEdfBase+kNativeWStringDtorRva);
    auto baseDtor=reinterpret_cast<ParamBaseDtorFn>(gEdfBase+kInitParamBaseDtorRva);
    auto create=reinterpret_cast<CreateFn>(gEdfBase+kCreateUiFromLayoutRva);

    ctor(param.data());
    assign(param.data()+0xE8,text,WLen(text)); // native ContentSelect warning populates this exact field

    NativeWeakUiRef out{};
    const auto* layout=reinterpret_cast<const wchar_t*>(gEdfBase+kMessageBoxLayoutRva);
    create(uiFactory,&out,layout,param.data());
    const bool created=out.object!=nullptr;
    ReleaseWeakRef(out);

    // Mirrors EDF+0x9008D8 cleanup order after HUiMessageBox creation.
    wdtor(param.data()+0x108);
    wdtor(param.data()+0xE8);
    baseDtor(param.data());
    return created;
}

} // namespace mppp::nativeui
