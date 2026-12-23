#include <csignal>
#include <cstdio>
#include <exception>
#include <iostream>
#include <pthread.h>
#include <thread>

#include "common/shutdown_signal.hpp"
#include "smart_home_hub/smart_home_hub.hpp"

namespace {
    class SignalWatcher {
    public:
        SignalWatcher(const sigset_t& signals, SmartHomeHub& hub);
        ~SignalWatcher();

        SignalWatcher(const SignalWatcher&) = delete;
        SignalWatcher& operator=(const SignalWatcher&) = delete;
        SignalWatcher(SignalWatcher&&) = delete;
        SignalWatcher& operator=(SignalWatcher&&) = delete;

    private:
        std::thread m_sig_thread;
    };

    SignalWatcher::SignalWatcher(const sigset_t& signals, SmartHomeHub& hub)
        : m_sig_thread([signals, &hub] {
              int sig = 0;
              sigwait(&signals, &sig);
              if (sig != SIGUSR1) {
                  hub.request_shutdown();
              }
          }) {}

    SignalWatcher::~SignalWatcher() {
        if (m_sig_thread.joinable()) {
            pthread_kill(m_sig_thread.native_handle(), SIGUSR1);
            m_sig_thread.join();
        }
    }
} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    std::signal(SIGPIPE, SIG_IGN); // err handle inside device obj that uses socket/pipe
    sigset_t signals;
    sigemptyset(&signals);        // start with an empty set
    sigaddset(&signals, SIGINT);  // Ctrl+C
    sigaddset(&signals, SIGTERM); // kill / systemd stop
    sigaddset(&signals, SIGUSR1); // our own internal wake-up
    pthread_sigmask(SIG_BLOCK, &signals, nullptr);
    int exit_code = 1;
    try {
        SmartHomeHub hub;
        SignalWatcher signal_watcher(signals, hub);
        ShutdownReason reason = hub.run();
        switch (reason) {
        case ShutdownReason::USER_REQUESTED:
            std::cout << "Shutdown requested by user\n";
            exit_code = 0;
            break;
        case ShutdownReason::UNEXPECTED_FAILURE:
            std::cerr << "Shutting down: unexpected failure (see log above)\n";
            exit_code = 1;
            break;
        case ShutdownReason::LISTENER_GAVEUP:
            std::cerr << "Shutting down: Telegram listener gave up reconnecting\n";
            exit_code = 2;
            break;
        case ShutdownReason::TELEGRAM_GAVEUP:
            std::cerr << "Shutting down: Telegram sender gave up after repeated send failures\n";
            exit_code = 2;
            break;
        }
    } catch (const std::exception& e) {
        std::cerr << "Unexpected failure: " << e.what() << '\n';
        exit_code = 1;
    } catch (...) {
        std::cerr << "Unknown exception caught in main\n";
        exit_code = 1;
    }
    return exit_code;
}
