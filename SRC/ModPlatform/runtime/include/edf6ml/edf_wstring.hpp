#pragma once
#include <cstddef>
#include <cstdint>

namespace edf6ml::runtime {
// Canonical EDF6/MSVC x64 std::wstring layout observed at EDF+0x741C0.
// capacity < 8 => inline UTF-16 buffer begins at object address.
// capacity >= 8 => first qword is heap wchar_t*.
struct EdfWString {
    wchar_t* pText;
    void* pad8;
    std::size_t size;
    std::size_t capacity;
};
static_assert(sizeof(EdfWString)==32);

inline wchar_t* WstrData(EdfWString* s) noexcept {
    if(!s) return nullptr;
    if(s->capacity < 8) return reinterpret_cast<wchar_t*>(s);
    return s->pText;
}
inline const wchar_t* WstrData(const EdfWString* s) noexcept {
    return WstrData(const_cast<EdfWString*>(s));
}
}
