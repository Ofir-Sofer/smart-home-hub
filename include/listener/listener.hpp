#pragma once

#include <atomic>
#include <cstdint> // for int64_t
#include <string>
#include <unordered_set>

#include "common/message.hpp"
#include "common/shutdown_signal.hpp"
#include "common/telegram_bot.hpp"
#include "message_handling/voice_msg_manager/voice_msg_manager.hpp"
#include "queues/message_queue.hpp"

class Listener {
public:
    Listener(MessageQueue<RawMessage>& main_queue, VoiceMsgManager& voice_manager, TelegramBot& bot,
             ShutdownSignal& shutdown_signal, const std::string& temp_path, const std::string& authorized_users_path,
             int max_consecutive_failures = k_default_max_consecutive_failures,
             int backoff_multiplier = k_default_backoff_multiplier);

    void start();
    void shutdown();

private:
    static constexpr int k_default_max_consecutive_failures = 5;
    static constexpr int k_default_backoff_multiplier = 3;

    MessageQueue<RawMessage>& m_main_queue;
    VoiceMsgManager& m_voice_manager;
    TelegramBot& m_bot;
    ShutdownSignal& m_shutdown_signal;
    std::string m_temp_path;
    std::unordered_set<int64_t> m_authorized_users;
    std::atomic<bool> m_shutdown{false};
    int m_max_consecutive_failures;
    int m_backoff_multiplier;

    void push_to_main_queue(const RawMessage& user_input);
    bool is_authorized(int64_t user_id) const;
};
