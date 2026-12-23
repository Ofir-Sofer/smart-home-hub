#include <chrono>
#include <iostream>
#include <typeinfo>
#include <set>

#include "common/telegram_bot.hpp"

namespace {
    constexpr std::chrono::seconds k_initial_backoff{1};
    constexpr int k_max_retries = 5;
    constexpr int k_backoff_multiplier = 2;
    const std::set<int> k_permanent_error_codes = {400, 401, 403, 404};
}

TelegramBot::TelegramBot(const std::string& tg_token,
                         ShutdownSignal& shutdown_signal, const std::int32_t limit,
                         const std::int32_t timeout_seconds): m_bot(tg_token), m_shutdown_signal(shutdown_signal), m_long_poll(m_bot, limit, timeout_seconds) {}

void TelegramBot::on_any_message(
    const TgBot::EventBroadcaster::MessageListener& msg_listener) {
        m_bot.getEvents().onAnyMessage(msg_listener);
    }


TelegramBot::SendStatus TelegramBot::send_message(int64_t user_id, const std::string& msg) {
    std::chrono::seconds wait_time = k_initial_backoff;
    for (int i = 0; i <= k_max_retries; i++) {
        std::string last_error;
        std::string last_error_type;
        try {
            m_bot.getApi().sendMessage(user_id, msg);
            if (i > 0) {
                std::cout << "Telegram sender recovered after " << i << " failed attempts.\n";
            }
            return SendStatus::SUCCESS;
        } catch (const TgBot::TgException& tg_except) {
            if (k_permanent_error_codes.find(static_cast<int>(tg_except.errorCode)) == k_permanent_error_codes.end()) {
                last_error = tg_except.what();
                last_error_type = typeid(tg_except).name();
            } else {
                std::cerr << "Telegram sender: message rejected, not retrying: " << tg_except.what() << '\n';
                return SendStatus::FAILED;
            }
        } catch (const std::exception& e) {
            last_error = e.what();
            last_error_type = typeid(e).name();
        }
        if (i == k_max_retries) {
            std::cerr << "Telegram sender: giving up after " << i << " retries. Last error: " << last_error
            << " (" << last_error_type << "). Requesting shutdown.\n";
            m_shutdown_signal.request(ShutdownReason::TELEGRAM_GAVEUP);
            return SendStatus::FAILED;
        }
        std::cerr << "Telegram sender: send failed: " << last_error << " (" << last_error_type << "). "
        << "Retry " << i + 1 << "/" << k_max_retries << " in " << wait_time.count() << "s.\n";
        if (m_shutdown_signal.wait_for(wait_time)) {
            return SendStatus::FAILED;  // shutdown was requested while waiting
        }
        wait_time *= k_backoff_multiplier;
    }
    return SendStatus::FAILED;
}

std::string TelegramBot::download_file(const std::string& file_id) {
    TgBot::File::Ptr file_info = m_bot.getApi().getFile(file_id);
    return m_bot.getApi().downloadFile(file_info->filePath);
}

void TelegramBot::poll_once() {
    m_long_poll.start();
}
