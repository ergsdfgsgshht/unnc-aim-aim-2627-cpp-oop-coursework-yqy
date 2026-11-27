#include "dispatch/scheduler.hpp"

#include <cctype>
#include <stdexcept>

namespace dispatch {
namespace {

bool whitespace(char value) {
    return std::isspace(static_cast<unsigned char>(value)) != 0;
}

bool valid_id(const std::string& id) {
    return !id.empty() && !whitespace(id.front()) && !whitespace(id.back());
}

bool valid_order(const warehouse::Order& order) {
    return valid_id(order.id) && valid_id(order.sku) && order.quantity > 0;
}

DispatchDecision reject(const warehouse::Order& order, const std::string& reason) {
    return {false, order.id, "", reason};
}

}  // namespace

Scheduler::Scheduler(warehouse::Inventory& inventory,
                     std::unique_ptr<DispatchPolicy> policy,
                     audit::Trace& trace)
    : inventory_(inventory), policy_(std::move(policy)), trace_(trace) {
    if (!policy_) {
        throw std::invalid_argument("dispatch policy cannot be null");
    }
}

DispatchDecision Scheduler::submit(const warehouse::Order& order) {
    if (!valid_order(order)) {
        return reject(order, "invalid order");
    }

    const auto candidates = inventory_.available_for(order);
    if (candidates.empty()) {
        return reject(order, "no available station");
    }

    const auto station_id = policy_->select(order, candidates);
    if (!station_id) {
        return reject(order, "policy returned no station");
    }

    if (!inventory_.reserve(order, *station_id)) {
        return reject(order, "station reservation failed");
    }

    trace_.append("DISPATCH " + order.id + " " + *station_id);
    return {true, order.id, *station_id, "accepted"};
}

std::vector<DispatchDecision> Scheduler::submit_all(
    const std::vector<warehouse::Order>& orders) {
    std::vector<DispatchDecision> decisions;
    decisions.reserve(orders.size());
    for (const auto& order : orders) {
        decisions.push_back(submit(order));
    }
    return decisions;
}

bool Scheduler::complete(const std::string& station_id,
                         const std::string& order_id,
                         std::string& failure_reason) {
    if (!inventory_.finish(station_id, order_id)) {
        failure_reason = "station or order mismatch";
        return false;
    }

    failure_reason.clear();
    trace_.append("COMPLETE " + order_id + " " + station_id);
    return true;
}

const warehouse::Inventory& Scheduler::inventory() const {
    return inventory_;
}

const audit::Trace& Scheduler::trace() const {
    return trace_;
}

}  // namespace dispatch
