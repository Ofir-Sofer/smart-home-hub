#include "common/shutdown_signal.hpp"

void ShutdownSignal::request(ShutdownReason reason) {
    std::unique_lock<std::mutex> lock(m_mutex);
    if (!m_shutdown_reason.has_value()) {
        m_shutdown_reason = reason;
    }
    m_convar.notify_all();
}

ShutdownReason ShutdownSignal::wait() {
    std::unique_lock<std::mutex> lock(m_mutex);
    m_convar.wait(lock, [this] { return m_shutdown_reason.has_value();});
    return m_shutdown_reason.value();
}

std::optional<ShutdownReason> ShutdownSignal::wait_for(std::chrono::seconds rel_time) {
    std::unique_lock<std::mutex> lock(m_mutex);
    m_convar.wait_for(lock, rel_time, [this] { return (m_shutdown_reason.has_value()); });
    return m_shutdown_reason;
}
