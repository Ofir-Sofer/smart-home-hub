#pragma once

#include <tgbot/tgbot.h>
#include <cstdint>
#include <string>

#include "common/shutdown_signal.hpp"

class TelegramBot {
public:
    TelegramBot(const std::string& tg_token, ShutdownSignal& shutdown_signal, const std::int32_t limit, const std::int32_t timeout_seconds);
    ~TelegramBot() = default;

    TelegramBot(const TelegramBot&) = delete;
    TelegramBot& operator=(const TelegramBot&) = delete;
    TelegramBot(TelegramBot&&) = delete;
    TelegramBot& operator=(TelegramBot&&) = delete;

    enum class SendStatus { SUCCESS, FAILED };

    void on_any_message(const TgBot::EventBroadcaster::MessageListener& msg_listener);
    SendStatus send_message(int64_t user_id, const std::string& msg);
    std::string download_file(const std::string& file_path);
    void poll_once();

private:
    TgBot::Bot m_bot;
    ShutdownSignal& m_shutdown_signal;
    TgBot::TgLongPoll m_long_poll;
};
