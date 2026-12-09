#pragma once
#include <atomic>
#include <cstdint>
namespace edf6ml::runtime {
enum class BootstrapState:std::int32_t { NotStarted=0, WaitingForEdf=1, Installing=2, Ready=3, Failed=-1, Stopping=-2 };
class BootstrapStateMachine {
public:
    BootstrapState state() const noexcept { return state_.load(std::memory_order_acquire); }
    bool BeginWaiting() noexcept { auto e=BootstrapState::NotStarted; return state_.compare_exchange_strong(e,BootstrapState::WaitingForEdf,std::memory_order_acq_rel); }
    bool BeginInstall() noexcept { auto e=BootstrapState::WaitingForEdf; return state_.compare_exchange_strong(e,BootstrapState::Installing,std::memory_order_acq_rel); }
    void Ready() noexcept { state_.store(BootstrapState::Ready,std::memory_order_release); }
    void RetryWaiting() noexcept { state_.store(BootstrapState::WaitingForEdf,std::memory_order_release); }
    void Fail() noexcept { state_.store(BootstrapState::Failed,std::memory_order_release); }
    void Stop() noexcept { state_.store(BootstrapState::Stopping,std::memory_order_release); }
private:
    std::atomic<BootstrapState> state_{BootstrapState::NotStarted};
};
}
