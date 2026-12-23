#include <fstream>
#include <iostream>
#include <memory>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <unordered_map>

#include "device_management/factory/device_factory.hpp"
#include "devices/dummy_device.hpp"
#include "devices/idevice.hpp"
#include "devices/roborock.hpp"
#include "devices/tadiran.hpp"

DeviceFactory::DeviceFactory(const std::string& config_path) {
    m_device_constructors = register_constructors();
    std::ifstream file(config_path);
    if (!file.is_open()) {
        throw std::runtime_error("Could not open: " + config_path);
    }
    nlohmann::json j;
    file >> j;
    for (const auto& [device_id, device_data] : j.at("devices").items()) {
        std::string device_type = device_data.at("device_type");
        auto it = m_device_constructors.find(device_type);
        if (it != m_device_constructors.end()) {
            try {
                DeviceEntry entry;
                entry.device = it->second(device_id);
                entry.description = device_data.at("description");
                entry.commands =
                    device_data.at("commands").get<std::unordered_map<std::string, std::vector<std::string>>>();
                m_device_map[device_id] = std::move(entry);
            } catch (const std::exception& e) {
                std::cerr << "Failed to create " << device_id << " instance. error:" << e.what() << '\n';
                // nothing inserted into m_device_map at all
            }
        } else {
            throw std::runtime_error("Unknown device type: " + device_type);
        }
    }
}

IDevice* DeviceFactory::get_device(const std::string& device_id) const {
    auto it = m_device_map.find(device_id);
    if (it != m_device_map.end()) {
        return it->second.device.get();
    }
    return nullptr;
}

DeviceFactory::ConstructorMap DeviceFactory::register_constructors() {
    DeviceFactory::ConstructorMap device_constructors;                       // the key for the map is device_type
    device_constructors["dummy_device"] = [](const std::string& device_id) { // testing device
        return std::make_unique<DummyDevice>(device_id);
    };
    device_constructors["vacuum_sim_cleaner"] = [](const std::string& device_id) { // testing device
        return std::make_unique<DummyDevice>(device_id);
    };
    device_constructors["tadiran"] = [](const std::string& device_id) { return std::make_unique<Tadiran>(device_id); };
    device_constructors["roborock"] = [](const std::string& device_id) {
        return std::make_unique<Roborock>(device_id);
    };
    return device_constructors;
}

std::vector<std::string> DeviceFactory::get_device_id_list() const {
    std::vector<std::string> device_id_list;
    device_id_list.reserve(m_device_map.size());
    for (const auto& [device_id, entry] : m_device_map) {
        device_id_list.push_back(device_id);
    }
    return device_id_list;
}

std::string DeviceFactory::get_description(const std::string& device_id) const {
    return m_device_map.at(device_id).description;
}

std::vector<std::string> DeviceFactory::get_commands(const std::string& device_id) const {
    std::vector<std::string> commands_list;
    commands_list.reserve(m_device_map.at(device_id).commands.size());
    for (const auto& [command, command_values] : m_device_map.at(device_id).commands) {
        commands_list.push_back(command);
    }
    return commands_list;
}

std::vector<std::string> DeviceFactory::get_command_values(const std::string& device_id,
                                                           const std::string& command) const {
    return m_device_map.at(device_id).commands.at(command);
}
