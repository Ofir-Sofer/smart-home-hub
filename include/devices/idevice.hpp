#pragma once

#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "common/device_result.hpp"
#include "common/message.hpp"

class IDevice {
public:
    virtual ~IDevice() = default;

    DeviceResult safe_execution(const Message& input_msg);

protected:
    IDevice(const std::string& device_id, const std::string& devices_settings = "config/devices.json");

    virtual DeviceResult process_command(const Message& input_msg) = 0;

    // Populated by each derived class's constructor from devices.json.
    std::unordered_map<std::string, std::vector<std::string>> m_commands;
    std::string m_device_id;
    mutable std::mutex m_mutex;
};
