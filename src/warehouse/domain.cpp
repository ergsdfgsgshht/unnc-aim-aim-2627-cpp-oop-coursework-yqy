#include "warehouse/domain.hpp"

#include <cctype>
#include <stdexcept>

namespace warehouse {
namespace {

bool whitespace(char value) {
    return std::isspace(static_cast<unsigned char>(value)) != 0;
}

bool valid_id(const std::string& id) {
    return !id.empty() && !whitespace(id.front()) && !whitespace(id.back());
}

bool valid_order(const Order& order) {
    return valid_id(order.id) && valid_id(order.sku) && order.quantity > 0;
}

}  // namespace

void Inventory::add_station(const std::string& station_id, int stock) {
    if (!valid_id(station_id)) {
        throw std::invalid_argument("station id cannot be empty or bordered by whitespace");
    }
    if (stock < 0) {
        throw std::invalid_argument("station stock cannot be negative");
    }

    const auto inserted = stations_.emplace(
        station_id, PickStation{station_id, stock, RobotState::idle, ""});
    if (!inserted.second) {
        throw std::invalid_argument("station id already exists");
    }
}

std::optional<PickStation> Inventory::station(
    const std::string& station_id) const {
    const auto found = stations_.find(station_id);
    if (found == stations_.end()) {
        return std::nullopt;
    }
    return found->second;
}

std::vector<PickStation> Inventory::stations() const {
    std::vector<PickStation> result;
    result.reserve(stations_.size());
    for (const auto& item : stations_) {
        result.push_back(item.second);
    }
    return result;
}

std::vector<PickStation> Inventory::available_for(const Order& order) const {
    std::vector<PickStation> result;
    if (order.quantity <= 0) {
        return result;
    }
    for (const auto& item : stations_) {
        const PickStation& candidate = item.second;
        if (candidate.robot_state == RobotState::idle &&
            candidate.stock >= order.quantity) {
            result.push_back(candidate);
        }
    }
    return result;
}

bool Inventory::reserve(const Order& order, const std::string& station_id) {
    if (!valid_order(order)) {
        return false;
    }

    const auto found = stations_.find(station_id);
    if (found == stations_.end() ||
        found->second.robot_state != RobotState::idle ||
        found->second.stock < order.quantity) {
        return false;
    }

    found->second.stock -= order.quantity;
    found->second.robot_state = RobotState::busy;
    found->second.current_order_id = order.id;
    return true;
}

bool Inventory::finish(const std::string& station_id,
                       const std::string& order_id) {
    if (!valid_id(station_id) || !valid_id(order_id)) {
        return false;
    }

    const auto found = stations_.find(station_id);
    if (found == stations_.end() ||
        found->second.robot_state != RobotState::busy ||
        found->second.current_order_id != order_id) {
        return false;
    }

    found->second.robot_state = RobotState::idle;
    found->second.current_order_id.clear();
    return true;
}

}  // namespace warehouse
