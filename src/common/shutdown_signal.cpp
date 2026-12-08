#include <mutex>

#include "common/shutdown_signal.hpp"

void ShutdownSignal::request() {
    std::unique_lock<std::mutex> lock(m_mutex);
    m_shutdown_requested = true;
    m_convar.notify_all();
}

void ShutdownSignal::wait() {
    std::unique_lock<std::mutex> lock(m_mutex);
    m_convar.wait(lock, [this] { return m_shutdown_requested;});
}

bool ShutdownSignal::wait_for(std::chrono::seconds rel_time) {
    std::unique_lock<std::mutex> lock(m_mutex);
    return m_convar.wait_for(lock, rel_time, [this] { return m_shutdown_requested; });
}
