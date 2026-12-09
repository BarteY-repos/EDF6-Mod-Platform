#pragma once
#include <cstdint>

namespace edf6ml::coreapi {
constexpr std::uint32_t kAbi=0x00020000u;
enum PrepareFlags:std::uint32_t { None=0, InteractiveConflicts=1u<<0, AllowProgressUi=1u<<1 };
enum Result:std::uint32_t { Ok=0, Cancelled=21, ConflictUnresolved=20, Busy=30, Failed=100 };
enum class Stage:std::uint32_t { Idle=0,FastCheck=1,Scan=2,Plan=3,VanillaReference=4,Decode=5,Merge=6,Conflict=7,Encode=8,Publish=9,Done=10,Failed=11 };
struct Progress {
    std::uint32_t abi{kAbi};
    std::uint32_t size{sizeof(Progress)};
    Stage stage{Stage::Idle};
    std::uint32_t current{};
    std::uint32_t total{};
    std::uint32_t flags{};
    wchar_t message[256]{};
};
using PrepareFn=std::uint32_t(*)(const wchar_t*,std::uint32_t);
using GetProgressFn=std::uint32_t(*)(Progress*);
using GetExecScopeCellFn=volatile std::int32_t*(*)();
}

#ifdef _WIN32
#define EDF6ML_CORE_EXPORT extern "C" __declspec(dllexport)
#else
#define EDF6ML_CORE_EXPORT extern "C"
#endif
