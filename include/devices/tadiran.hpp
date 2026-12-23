#pragma once

#include <string>
#include <sys/types.h>
#include <vector>

#include "common/device_result.hpp"
#include "common/message.hpp"
#include "devices/idevice.hpp"

// Note: TadiranDevice is tested via integration only.
// Unit testing requires a live AC connection and Python bridge.
// Verified manually end-to-end via Telegram commands.

class Tadiran : public IDevice {
public:
    Tadiran(const std::string& device_id);

    ~Tadiran();
    Tadiran(const Tadiran&) = delete;
    Tadiran& operator=(const Tadiran&) = delete;
    Tadiran(Tadiran&&) = delete;
    Tadiran& operator=(Tadiran&&) = delete;

private:
    std::string m_bridge_ip;
    int m_bridge_port;
    pid_t m_bridge_pid;

protected:
    DeviceResult process_command(const Message& input_msg) override;
};
