#pragma once
#include <windows.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>
#include <stdexcept>
#include <thread>
#include <vector>
#include "edf6ml/core_api.hpp"
#include "edf6ml/native_conflict_flow.hpp"
#include "edf6ml/native_mission_bundle.hpp"

namespace edf6ml::core::ui {
namespace fs = std::filesystem;

inline std::wstring widen(std::string_view s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0);
    if (n <= 0) return L"<invalid UTF-8>";
    std::wstring w(std::size_t(n), L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), w.data(), n) != n) return L"<invalid UTF-8>";
    return w;
}

inline void error_box(std::wstring_view message, std::wstring_view title = L"EDF6 Mod Platform") noexcept {
    try {
        std::wstring m(message), t(title);
        MessageBoxW(nullptr, m.c_str(), t.c_str(), MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
    } catch (...) {}
}
inline void error_box_utf8(std::string_view message) noexcept { error_box(widen(message)); }

// Asks whether a bundle's changed DLL may run. "No" is the default button, because the DLL is code.
inline bool accept_changed_plugin(const missionbundle::PluginHashMismatch& m) {
    const std::wstring text = L"A plugin of this MissionBundle is not the version its bundle.json describes.\n\n"
        L"Bundle:  " + widen(m.bundle_name.empty() ? m.bundle_id : m.bundle_name) + L"\nPlugin:  " + widen(m.path) +
        L"\nExpected:  " + widen(m.pinned.substr(0, 12)) + L"\nFound:  " + widen(m.actual.substr(0, 12)) +
        L"\n\nUse the new version?\n\n"
        L"Yes: the checksum in bundle.json is updated and EDF6 starts. Choose this if you updated the plugin yourself or trust where it came from.\n"
        L"No: EDF6 closes and nothing is changed.\n\n"
        L"For online play, every player needs the same plugin version.";
    return MessageBoxW(nullptr, text.c_str(), L"EDF6 Mod Platform \u2014 Plugin changed", MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING | MB_SETFOREGROUND) == IDYES;
}

namespace detail {
constexpr int kConflictWidth = 820;
constexpr int kConflictHeight = 570;
constexpr int kProgressWidth = 520;
constexpr int kProgressHeight = 190;
constexpr int kChoiceListId = 7101;
constexpr int kHideId = 7102;
constexpr UINT_PTR kProgressTimerId = 1;

inline int centered_x(int width) noexcept { return (GetSystemMetrics(SM_CXSCREEN) - width) / 2; }
inline int centered_y(int height) noexcept { return (GetSystemMetrics(SM_CYSCREEN) - height) / 2; }
inline HINSTANCE instance() noexcept { return reinterpret_cast<HINSTANCE>(GetModuleHandleW(nullptr)); }
inline int low_word(WPARAM v) noexcept { return int(std::uintptr_t(v) & 0xffffu); }
inline int high_word(WPARAM v) noexcept { return int((std::uintptr_t(v) >> 16u) & 0xffffu); }

struct ConflictWindow {
    std::vector<std::wstring> labels;
    int default_index{};
    int result{-1};
    bool closed{};
    HWND hwnd{};
    HWND list{};
    std::wstring content;

    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) noexcept {
        ConflictWindow* self = reinterpret_cast<ConflictWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (msg == WM_NCCREATE) {
            const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lp);
            self = reinterpret_cast<ConflictWindow*>(cs ? cs->lpCreateParams : nullptr);
            if (self) {
                self->hwnd = hwnd;
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            }
        }
        if (!self) return DefWindowProcW(hwnd, msg, wp, lp);
        if (msg == WM_COMMAND) {
            const int id = low_word(wp), code = high_word(wp);
            if (id == IDOK || (id == kChoiceListId && code == LBN_DBLCLK)) {
                const auto sel = static_cast<int>(SendMessageW(self->list, LB_GETCURSEL, 0, 0));
                if (sel != LB_ERR && sel >= 0 && std::size_t(sel) < self->labels.size()) self->result = sel;
                self->closed = true;
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDCANCEL) {
                self->result = -1;
                self->closed = true;
                DestroyWindow(hwnd);
                return 0;
            }
        }
        if (msg == WM_CLOSE) {
            self->result = -1;
            self->closed = true;
            DestroyWindow(hwnd);
            return 0;
        }
        if (msg == WM_NCDESTROY) {
            self->closed = true;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            return DefWindowProcW(hwnd, msg, wp, lp);
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    static ATOM ensure_class() {
        static ATOM atom = [] {
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = wnd_proc;
            wc.hInstance = instance();
            wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
            wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
            wc.lpszClassName = L"EDF6MLConflictWindowV1";
            const ATOM a = RegisterClassExW(&wc);
            if (!a && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return ATOM(0);
            return a ? a : ATOM(1);
        }();
        return atom;
    }

    int run() {
        if (!ensure_class()) throw std::runtime_error("cannot register conflict UI window class");
        hwnd = CreateWindowExW(
            WS_EX_DLGMODALFRAME, L"EDF6MLConflictWindowV1", L"EDF6 Mod Platform — Mod conflict",
            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
            centered_x(kConflictWidth), centered_y(kConflictHeight), kConflictWidth, kConflictHeight,
            nullptr, nullptr, instance(), this);
        if (!hwnd) throw std::runtime_error("cannot create conflict UI window");
        (void)CreateWindowExW(0, L"STATIC", L"Two or more mods change the same EDF6 setting differently.",
            WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX, 18, 14, 770, 26, hwnd, nullptr, instance(), nullptr);
        (void)CreateWindowExW(0, L"STATIC", content.c_str(),
            WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX, 18, 44, 770, 104, hwnd, nullptr, instance(), nullptr);
        list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
            18, 154, 770, 320, hwnd, reinterpret_cast<HMENU>(std::intptr_t(kChoiceListId)), instance(), nullptr);
        if (!list) { DestroyWindow(hwnd); throw std::runtime_error("cannot create conflict choice list"); }
        for (const auto& label : labels) SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        if (!labels.empty()) SendMessageW(list, LB_SETCURSEL, WPARAM(default_index), 0);
        (void)CreateWindowExW(0, L"BUTTON", L"Apply", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
            598, 490, 90, 30, hwnd, reinterpret_cast<HMENU>(std::intptr_t(IDOK)), instance(), nullptr);
        (void)CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            698, 490, 90, 30, hwnd, reinterpret_cast<HMENU>(std::intptr_t(IDCANCEL)), instance(), nullptr);
        ShowWindow(hwnd, SW_SHOW);
        UpdateWindow(hwnd);
        SetForegroundWindow(hwnd);
        MSG msg{};
        while (!closed) {
            const BOOL gm = GetMessageW(&msg, nullptr, 0, 0);
            if (gm <= 0) { closed = true; result = -1; break; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        return result;
    }
};

using ProgressReader = void(*)(coreapi::Progress*);
inline std::wstring stage_name(coreapi::Stage s) {
    switch (s) {
        case coreapi::Stage::FastCheck: return L"Checking changes";
        case coreapi::Stage::Scan: return L"Scanning mods";
        case coreapi::Stage::Plan: return L"Planning providers";
        case coreapi::Stage::VanillaReference: return L"Reading vanilla resource";
        case coreapi::Stage::Decode: return L"Decoding";
        case coreapi::Stage::Merge: return L"Merging";
        case coreapi::Stage::Conflict: return L"Resolving conflict";
        case coreapi::Stage::Encode: return L"Encoding";
        case coreapi::Stage::Publish: return L"Publishing";
        case coreapi::Stage::Done: return L"Done";
        case coreapi::Stage::Failed: return L"Failed";
        default: return L"Preparing";
    }
}

struct ProgressWindow {
    std::atomic<bool>* done{};
    std::atomic<HWND>* published{};
    ProgressReader read{};
    bool closed{};
    HWND hwnd{};
    HWND status{};

    void refresh() noexcept {
        if (!status) return;
        coreapi::Progress p{};
        p.size = sizeof(p);
        if (read) read(&p);
        std::wstring text = stage_name(p.stage);
        if (p.message[0]) { text += L"\r\n"; text += p.message; }
        if (p.total) { text += L"\r\n"; text += std::to_wstring(p.current); text += L" / "; text += std::to_wstring(p.total); }
        SetWindowTextW(status, text.c_str());
    }

    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) noexcept {
        ProgressWindow* self = reinterpret_cast<ProgressWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (msg == WM_NCCREATE) {
            const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lp);
            self = reinterpret_cast<ProgressWindow*>(cs ? cs->lpCreateParams : nullptr);
            if (self) {
                self->hwnd = hwnd;
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            }
        }
        if (!self) return DefWindowProcW(hwnd, msg, wp, lp);
        if (msg == WM_TIMER && wp == kProgressTimerId) {
            if (self->done && self->done->load(std::memory_order_acquire)) {
                self->closed = true;
                DestroyWindow(hwnd);
            } else self->refresh();
            return 0;
        }
        if (msg == WM_COMMAND && low_word(wp) == kHideId) {
            self->closed = true;
            DestroyWindow(hwnd);
            return 0;
        }
        if (msg == WM_CLOSE) {
            self->closed = true;
            DestroyWindow(hwnd);
            return 0;
        }
        if (msg == WM_NCDESTROY) {
            KillTimer(hwnd, kProgressTimerId);
            self->closed = true;
            if (self->published) self->published->store(nullptr, std::memory_order_release);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            return DefWindowProcW(hwnd, msg, wp, lp);
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    static ATOM ensure_class() {
        static ATOM atom = [] {
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = wnd_proc;
            wc.hInstance = instance();
            wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
            wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
            wc.lpszClassName = L"EDF6MLProgressWindowV1";
            const ATOM a = RegisterClassExW(&wc);
            if (!a && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return ATOM(0);
            return a ? a : ATOM(1);
        }();
        return atom;
    }

    void run() noexcept {
        try {
            if (!ensure_class()) return;
            hwnd = CreateWindowExW(
                WS_EX_TOOLWINDOW, L"EDF6MLProgressWindowV1", L"EDF6 Mod Platform",
                WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                centered_x(kProgressWidth), centered_y(kProgressHeight), kProgressWidth, kProgressHeight,
                nullptr, nullptr, instance(), this);
            if (!hwnd) return;
            if (published) published->store(hwnd, std::memory_order_release);
            if (done && done->load(std::memory_order_acquire)) { DestroyWindow(hwnd); return; }
            (void)CreateWindowExW(0, L"STATIC", L"Preparing mods before EDF6 starts",
                WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX, 18, 14, 470, 24, hwnd, nullptr, instance(), nullptr);
            status = CreateWindowExW(0, L"STATIC", L"Working...",
                WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX, 18, 44, 470, 62, hwnd, nullptr, instance(), nullptr);
            (void)CreateWindowExW(0, L"BUTTON", L"Hide this window", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                344, 116, 144, 30, hwnd, reinterpret_cast<HMENU>(std::intptr_t(kHideId)), instance(), nullptr);
            refresh();
            SetTimer(hwnd, kProgressTimerId, 100, nullptr);
            ShowWindow(hwnd, SW_SHOWNOACTIVATE);
            UpdateWindow(hwnd);
            MSG msg{};
            while (!closed) {
                const BOOL gm = GetMessageW(&msg, nullptr, 0, 0);
                if (gm <= 0) { closed = true; break; }
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        } catch (...) {}
    }
};
} // namespace detail

inline conflict_flow::Action choose_conflict(const conflict_flow::Plan& plan) {
    struct Choice { std::wstring label; conflict_flow::Action action; };
    std::vector<Choice> choices;
    choices.reserve(plan.participants.size() * 2 + 1);
    for (const auto& p : plan.participants) {
        choices.push_back({L"Use " + widen(p.label) + L" — " + widen(p.display), {conflict_flow::ActionKind::Provider, p.provider}});
    }
    const auto winner = plan.load_order_winner;
    std::string winnerLabel = winner;
    for (const auto& p : plan.participants) if (p.provider == winner) { winnerLabel = p.label; break; }
    const int loadOrderIndex = int(choices.size());
    choices.push_back({L"Use current load order — current winner: " + widen(winnerLabel.empty() ? std::string("last provider") : winnerLabel), {conflict_flow::ActionKind::LoadOrder, {}}});
    for (const auto& p : plan.participants) if (p.can_disable) {
        choices.push_back({L"Disable " + widen(p.label) + L" and retry", {conflict_flow::ActionKind::Disable, p.provider}});
    }
    detail::ConflictWindow window;
    window.default_index = loadOrderIndex;
    window.content = L"Resource: " + widen(plan.resource) + L"\r\nSemantic target: " + widen(plan.path.empty() ? std::string("<root>") : plan.path) + L"\r\nType: " + widen(plan.kind);
    if (!plan.note.empty()) window.content += L"\r\n" + widen(plan.note);
    for (const auto& c : choices) window.labels.push_back(c.label);
    const int selected = window.run();
    if (selected < 0 || std::size_t(selected) >= choices.size()) return {conflict_flow::ActionKind::Cancel, {}};
    return choices[std::size_t(selected)].action;
}

inline conflict_flow::Outcome resolve_conflicts(const fs::path& mods) {
    for (const auto& plan : conflict_flow::load_plans(mods)) {
        for (;;) {
            const auto a = choose_conflict(plan);
            if (a.kind == conflict_flow::ActionKind::Cancel) return conflict_flow::Outcome::Cancelled;
            if (a.kind == conflict_flow::ActionKind::Provider) {
                if (!conflict_flow::participant(plan, a.provider)) throw std::runtime_error("conflict UI selected non-participant provider: " + a.provider);
                conflict::save_provider_decision(mods, plan.conflict_id, a.provider);
                break;
            }
            if (a.kind == conflict_flow::ActionKind::LoadOrder) {
                conflict::save_load_order_decision(mods, plan.conflict_id);
                break;
            }
            if (a.kind == conflict_flow::ActionKind::Disable) {
                if (!conflict_flow::participant(plan, a.provider)) throw std::runtime_error("conflict UI selected non-participant package: " + a.provider);
                try {
                    package::disable_package(mods, a.provider);
                    return conflict_flow::Outcome::Retry;
                } catch (const std::exception& e) {
                    error_box_utf8(std::string("That package cannot be disabled automatically:\n\n") + e.what());
                }
            }
        }
    }
    return conflict_flow::Outcome::Resolved;
}

using ProgressReader = void(*)(coreapi::Progress*);
class DelayedProgress {
public:
    DelayedProgress(bool enabled, ProgressReader reader) : enabled_(enabled), reader_(reader) {
        if (enabled_) worker_ = std::thread([this] { run(); });
    }
    DelayedProgress(const DelayedProgress&) = delete;
    DelayedProgress& operator=(const DelayedProgress&) = delete;
    ~DelayedProgress() { stop(); }
    void stop() {
        if (!enabled_) return;
        done_.store(true, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lock(delay_mutex_);
            delay_cancelled_ = true;
        }
        delay_cv_.notify_all();
        if (const HWND h = published_.load(std::memory_order_acquire)) (void)PostMessageW(h, WM_CLOSE, 0, 0);
        if (worker_.joinable()) worker_.join();
        enabled_ = false;
    }
private:
    bool enabled_{};
    ProgressReader reader_{};
    std::atomic<bool> done_{false};
    std::atomic<HWND> published_{nullptr};
    std::mutex delay_mutex_;
    std::condition_variable delay_cv_;
    bool delay_cancelled_{};
    std::thread worker_;
    void run() {
        {
            std::unique_lock<std::mutex> lock(delay_mutex_);
            if (delay_cv_.wait_for(lock, std::chrono::milliseconds(450), [this] { return delay_cancelled_; })) return;
        }
        if (done_.load(std::memory_order_acquire)) return;
        detail::ProgressWindow window;
        window.done = &done_;
        window.published = &published_;
        window.read = reader_;
        window.run();
    }
};
}
