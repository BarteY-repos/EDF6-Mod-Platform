#pragma once
#include <string>
#include <string_view>

namespace edf6ml::patchstatus {
inline constexpr wchar_t kRelativePath[] = L"Mods\\.edf6ml\\state\\PATCHER_RUNTIME_RESULT_V1.txt";
inline constexpr std::string_view kMagic = "EDF6ML_PATCHER_RUNTIME_RESULT_V1";

inline std::string Encode(bool ok) {
    return std::string(kMagic) + "\n" + (ok ? "PASS\n" : "FAIL\n");
}

inline bool Parse(std::string_view text, bool& ok) noexcept {
    if (text == "EDF6ML_PATCHER_RUNTIME_RESULT_V1\nPASS\n" ||
        text == "EDF6ML_PATCHER_RUNTIME_RESULT_V1\r\nPASS\r\n") {
        ok = true;
        return true;
    }
    if (text == "EDF6ML_PATCHER_RUNTIME_RESULT_V1\nFAIL\n" ||
        text == "EDF6ML_PATCHER_RUNTIME_RESULT_V1\r\nFAIL\r\n") {
        ok = false;
        return true;
    }
    return false;
}
}
