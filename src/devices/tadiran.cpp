#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <signal.h>
#include <string>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#include "common/command_validation.hpp"
#include "common/device_result.hpp"
#include "common/message.hpp"
#include "devices/tadiran.hpp"

namespace {
    bool wait_for_bridge(const std::string& ip, int port, int timeout_ms);
}

Tadiran::Tadiran(const std::string& device_id) : IDevice(device_id) {
    std::string settings_path = "config/tadiran_config.json";
    std::ifstream file(settings_path);
    if (!file.is_open()) {
        throw std::runtime_error("Could not open: " + settings_path);
    }
    nlohmann::json j;
    file >> j;
    m_bridge_ip = j.at("bridge_ip");
    m_bridge_port = j.at("port");

    // run python bridge
    m_bridge_pid = fork();
    if (m_bridge_pid == 0) {
        // we are the child — run Python
        sigset_t signals;
        sigemptyset(&signals);
        pthread_sigmask(SIG_SETMASK, &signals,
                        nullptr); // don't inherit the hub's blocked signals (SIGTERM must reach the bridge)
        execl("/usr/bin/python3", "python3", "scripts/tadiran_bridge.py", nullptr);
        _exit(127);
    } else if (m_bridge_pid > 0) {
        if (!wait_for_bridge(m_bridge_ip, m_bridge_port, 5000)) {
            kill(m_bridge_pid, SIGTERM);
            waitpid(m_bridge_pid, nullptr, 0);
            throw std::runtime_error("Tadiran bridge did not start in time");
        }
    } else {
        // fork failed
        throw std::runtime_error("Failed to fork bridge process");
    }
}

Tadiran::~Tadiran() {
    kill(m_bridge_pid, SIGTERM);
    waitpid(m_bridge_pid, nullptr, 0);
}

DeviceResult Tadiran::process_command(const Message& input_msg) {
    size_t split_ind = input_msg.m_cmd.find(':');
    std::string command_type = input_msg.m_cmd.substr(0, split_ind);
    auto it = m_commands.find(command_type);
    if (it == m_commands.end()) {
        return {DeviceStatus::FAILURE, "Command doesnt exist"};
    }
    if (!it->second.empty()) { // this command has fixed optional values
        std::string value = input_msg.m_cmd.substr(split_ind + 1);
        try {
            if (!is_value_valid(it->second, value)) {
                std::cerr << "Ilegal value: " << value << "\n";
                return {DeviceStatus::FAILURE, "Ilegal value"};
            }
        } catch (const std::exception& e) {
            std::cerr << e.what() << '\n';
            return {DeviceStatus::FAILURE, "Wrong value format"};
        }
    } else {
        if (split_ind != std::string::npos) {
            return {DeviceStatus::FAILURE, "Wrong command format"};
        }
    }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        std::cerr << "Socket creation failed\n";
        return {DeviceStatus::FAILURE, "Socket creation failed"};
    }

    // set timeouts
    struct timeval timeout {};
    timeout.tv_sec = 10;
    timeout.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

    // Set destination
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(m_bridge_port);
    inet_pton(AF_INET, m_bridge_ip.c_str(), &addr.sin_addr);

    // Connect
    if (connect(sock, (sockaddr*)&addr, sizeof(addr)) < 0) {
        std::cerr << "Connection failed\n";
        close(sock);
        return {DeviceStatus::FAILURE, "Connection failed"};
    }

    // Send data
    int send_return_value = send(sock, input_msg.m_cmd.c_str(), input_msg.m_cmd.size(), 0);
    if (send_return_value < 0) {
        int send_errno = errno;
        close(sock);
        switch (send_errno) {
        case EWOULDBLOCK:
            return {DeviceStatus::FAILURE, "timed out while sending to bridge"};
        case EPIPE:
            return {DeviceStatus::FAILURE, "connection to bridge is closed"};
        case EINTR:
            return {DeviceStatus::FAILURE,
                    "send interrupted by signal (expected during shutdown; investigate if seen otherwise)"};
        case ENOTCONN:
            return {DeviceStatus::FAILURE, "socket not connected"};
        default:
            return {DeviceStatus::FAILURE, std::string("send error: ") + std::strerror(send_errno)};
        }
    }

    // Receive response
    char buffer[1024] = {};
    int recv_return_value = recv(sock, buffer, sizeof(buffer), 0);
    int recv_errno = errno;
    close(sock);
    if (recv_return_value == 0) {
        return {DeviceStatus::FAILURE, "connection closed before response received"};
    } else if (recv_return_value < 0) {
        // switch case by values and errors
        switch (recv_errno) {
        case EWOULDBLOCK:
            return {DeviceStatus::FAILURE, "timed out waiting for response from bridge"};
        case ECONNRESET:
            return {DeviceStatus::FAILURE, "connection reset by bridge"};
        case EINTR:
            return {DeviceStatus::FAILURE,
                    "receive interrupted by signal (expected during shutdown; investigate if seen otherwise)"};
        case ENOTCONN:
            return {DeviceStatus::FAILURE, "socket not connected"};
        default:
            return {DeviceStatus::FAILURE, std::string("receive error: ") + std::strerror(recv_errno)};
        }
    }
    std::string response(buffer);
    if (response.find("SUCCESSFUL EXECUTION") != std::string::npos) {
        return {DeviceStatus::SUCCESS, "command executed"};
    } else {
        return {DeviceStatus::FAILURE, response};
    }
}

namespace {
    bool wait_for_bridge(const std::string& ip, int port, int timeout_ms) {
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        inet_pton(AF_INET, ip.c_str(), &addr.sin_addr);

        for (int waited = 0; waited < timeout_ms; waited += 100) {
            int sock = socket(AF_INET, SOCK_STREAM, 0);
            if (sock >= 0) {
                bool ok = connect(sock, (sockaddr*)&addr, sizeof(addr)) == 0;
                close(sock);
                if (ok)
                    return true;
            }
            usleep(100 * 1000);
        }
        return false;
    }
} // namespace
