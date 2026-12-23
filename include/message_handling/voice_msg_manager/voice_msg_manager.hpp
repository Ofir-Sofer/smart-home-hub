#pragma once

#include <string>

#include "common/message.hpp"
#include "common/telegram_bot.hpp"
#include "queues/message_queue.hpp"

class VoiceMsgManager {
public:
    VoiceMsgManager(MessageQueue<RawMessage>& main_queue, TelegramBot& bot, const std::string& temp_path)
        : m_main_queue(main_queue), m_recording_queue("recordings_path"), m_bot(bot), m_temp_path(temp_path){};

    void process_recordings();

    void push(const RawMessage& raw_msg);
    void shutdown();

private:
    MessageQueue<RawMessage>& m_main_queue;
    MessageQueue<RawMessage> m_recording_queue;
    TelegramBot& m_bot;
    std::string m_temp_path;
};
