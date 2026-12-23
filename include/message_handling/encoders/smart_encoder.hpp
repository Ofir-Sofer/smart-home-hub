#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "device_management/registry/device_registry.hpp"
#include "message_handling/encoders/iencoder.hpp"

class SmartEncoder : public IEncoder {
public:
    virtual ~SmartEncoder() = default;

protected:
    SmartEncoder(const DeviceRegistry& registry);

    [[nodiscard]] static std::string join_comma_separated(const std::vector<std::string>& items,
                                                          const std::string& separator = ", ");

    const DeviceRegistry& m_registry;
    const std::string m_device_list;

private:
    static std::string create_device_list(const DeviceRegistry& registry);
};
