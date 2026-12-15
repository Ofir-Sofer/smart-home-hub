#include <string>
#include <exception>
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <tgbot/tgbot.h>
#include <cstdint>
#include <filesystem>
#include <chrono>
#include <typeinfo>
#include <stdexcept>

#include "listener/listener.hpp"
#include "common/shutdown_signal.hpp"

namespace {
    constexpr std::chrono::seconds k_initial_backoff{1};
    constexpr int k_min_consecutive_failures = 1;
    constexpr int k_max_consecutive_failures = 6;
    constexpr int k_min_backoff_multiplier = 2;  // the multiplier must be greater than 1
    constexpr int k_max_backoff_multiplier = 5;
    constexpr std::chrono::seconds k_max_backoff_wait = std::chrono::minutes{10};  // the longest single wait must stay below this
}

Listener::Listener(MessageQueue<RawMessage>& main_queue, VoiceMsgManager& voice_manager, TgBot::Bot& bot,
        ShutdownSignal& shutdown_signal, const std::string& temp_path,
        const std::string& authorized_users_path,
        int max_consecutive_failures,
        int backoff_multiplier)
    :m_main_queue(main_queue), m_voice_manager(voice_manager), m_bot(bot), m_shutdown_signal(shutdown_signal), m_temp_path(temp_path),
    m_max_consecutive_failures(max_consecutive_failures), m_backoff_multiplier(backoff_multiplier){
        if (max_consecutive_failures < k_min_consecutive_failures || max_consecutive_failures > k_max_consecutive_failures) {
            throw std::invalid_argument("max_consecutive_failures must be between " + std::to_string(k_min_consecutive_failures)
                + " and " + std::to_string(k_max_consecutive_failures) + ", got " + std::to_string(max_consecutive_failures));
        }
        if (backoff_multiplier < k_min_backoff_multiplier || backoff_multiplier > k_max_backoff_multiplier) {
            throw std::invalid_argument("backoff_multiplier must be greater than 1 and at most " + std::to_string(k_max_backoff_multiplier)
                + ", got " + std::to_string(backoff_multiplier));
        }
        // the last retry waits initial * multiplier^(max - 1); the limits above keep this loop small, so no overflow
        std::chrono::seconds longest_wait = k_initial_backoff;
        for (int i = 1; i < max_consecutive_failures; ++i) {
            longest_wait *= backoff_multiplier;
        }
        if (longest_wait >= k_max_backoff_wait) {
            throw std::invalid_argument("the longest backoff wait would be " + std::to_string(longest_wait.count())
                + "s, it must be below " + std::to_string(k_max_backoff_wait.count()) + "s");
        }
        std::ifstream file(authorized_users_path);
        if (!file.is_open()) {
            throw std::runtime_error("Could not open: " + authorized_users_path);
        }
        nlohmann::json j;
        file >> j;
        for (const auto& user_id : j.at("authorized_users")) {
            m_authorized_users.insert(user_id.get<int64_t>());
        }
    }

void Listener::push_to_main_queue(const RawMessage& user_input) {
    m_main_queue.push(user_input);
}

void Listener::start() {
    // register callback ONCE before loop
    m_bot.getEvents().onAnyMessage([&](TgBot::Message::Ptr message) {
        int64_t user_id = message->chat->id;
        if(is_authorized(user_id)) {
            if (message->voice) {
                // handle voice message
                // push to recordings queue
                std::string file_id = message->voice->fileId;
                TgBot::File::Ptr file_info = m_bot.getApi().getFile(file_id);
                std::string file_content = m_bot.getApi().downloadFile(file_info->filePath);
                std::string file_path = (std::filesystem::path(m_temp_path) / (file_id + ".ogg")).string();
                std::ofstream file(file_path, std::ios::binary);
                file.write(file_content.c_str(), file_content.size());
                file.close();
                RawMessage raw_msg = {file_path, user_id};
                m_voice_manager.push(raw_msg);
            } else {
                RawMessage raw_msg = {message->text, user_id};
                push_to_main_queue(raw_msg);
            }
        } else {
            m_bot.getApi().sendMessage(message->chat->id, "This is a private bot.");
        }
    });

    // polling loop
    TgBot::TgLongPoll long_poll(m_bot, 100, 3);
    try {
        int consecutive_failures = 0;
        std::chrono::seconds wait_time = k_initial_backoff;
        while (!m_shutdown) {
            try {
                long_poll.start();
                if (consecutive_failures > 0) {
                    std::cout << "Listener recovered after " << consecutive_failures << " failed attempts.\n";
                }
                consecutive_failures = 0;
                wait_time = k_initial_backoff;
            } catch (const std::exception& poll_error) {
                if (consecutive_failures == m_max_consecutive_failures) {
                    std::cerr << "Listener error: giving up after " << consecutive_failures
                              << " retries. last error: " << poll_error.what()
                              << " (" << typeid(poll_error).name() << "). Requesting shutdown.\n";
                    m_shutdown_signal.request(ShutdownReason::LISTENER_GAVEUP);
                    break;
                }
                ++consecutive_failures;
                std::cerr << "Listener error: " << poll_error.what()
                          << " (" << typeid(poll_error).name() << "). retry "
                          << consecutive_failures << "/" << m_max_consecutive_failures
                          << " in " << wait_time.count() << "s\n";
                if (m_shutdown_signal.wait_for(wait_time)) {
                    break;  // shutdown was requested while waiting
                }
                wait_time *= m_backoff_multiplier;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Listener error: unexpected exception: " << e.what()
                  << " (" << typeid(e).name() << "). Requesting shutdown.\n";
        m_shutdown_signal.request(ShutdownReason::UNEXPECTED_FAILURE);
    } catch (...) {
        std::cerr << "Listener error: unknown exception. Requesting shutdown.\n";
        m_shutdown_signal.request(ShutdownReason::UNEXPECTED_FAILURE);
    }
}

void Listener::shutdown() {
    m_shutdown = true;
}

bool Listener::is_authorized(int64_t user_id) const{
    return m_authorized_users.find(user_id) != m_authorized_users.end();
}
