#pragma once

#include <string>

#include "common/device_result.hpp"
#include "common/message.hpp"
#include "common/telegram_bot.hpp"

// Reports the result of a device command back to the user through TelegramBot.
// TelegramBot wraps a live Telegram connection, so this class is not unit tested.
// Verified manually end-to-end via Telegram commands.
class FeedbackListener {
public:
    FeedbackListener(TelegramBot& bot) : m_bot(bot){};

    void forward_to_user(const DeviceResult& device_res, int64_t user_id, const std::string& device_id,
                         const Message& msg);

private:
    TelegramBot& m_bot;
};
