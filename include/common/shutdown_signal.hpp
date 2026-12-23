#pragma once

#include <mutex>
#include <condition_variable>
#include <chrono>
#include <optional>

enum class ShutdownReason {
    USER_REQUESTED,
    LISTENER_GAVEUP,
    TELEGRAM_GAVEUP,
    UNEXPECTED_FAILURE,
};

// One-shot shutdown signal. Any thread may call request(reason); only the first
// reason is kept, later calls are ignored. wait() / wait_for() block until a
// request arrives and return the stored reason.
class ShutdownSignal {
public:
    ShutdownSignal() = default;
    ~ShutdownSignal() = default;

    ShutdownSignal(const ShutdownSignal&) = delete;
    ShutdownSignal& operator=(const ShutdownSignal&) = delete;
    ShutdownSignal(ShutdownSignal&&) = delete;
    ShutdownSignal& operator=(ShutdownSignal&&) = delete;

    void request(ShutdownReason reason);
    ShutdownReason wait();
    std::optional<ShutdownReason> wait_for(std::chrono::seconds rel_time);

private:
    std::mutex m_mutex;
    std::condition_variable m_convar;
    std::optional<ShutdownReason> m_shutdown_reason;
};
