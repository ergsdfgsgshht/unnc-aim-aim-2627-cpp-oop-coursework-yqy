#include "app/cli.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <string>

namespace app {
namespace {

bool whitespace(char value) {
    return std::isspace(static_cast<unsigned char>(value)) != 0;
}

bool valid_id(const std::string& id) {
    return !id.empty() && !whitespace(id.front()) && !whitespace(id.back());
}

}  // namespace

std::string normalize_sku(const std::string& sku) {
    std::size_t begin = 0;
    while (begin < sku.size() && whitespace(sku[begin])) {
        ++begin;
    }
    if (begin == sku.size()) {
        return {};
    }

    std::size_t end = sku.size();
    while (end > begin && whitespace(sku[end - 1])) {
        --end;
    }

    std::string normalized = sku.substr(begin, end - begin);
    std::transform(normalized.begin(), normalized.end(), normalized.begin(),
                   [](unsigned char value) {
                       return static_cast<char>(std::toupper(value));
                   });
    return normalized;
}

bool valid_station_id(const std::string& station_id) {
    return valid_id(station_id);
}

bool valid_order_id(const std::string& order_id) {
    return valid_id(order_id);
}

int run() {
    std::cout << "Use the ROS 2 demo package for the end-to-end runtime.\n";
    return 0;
}

int print_trace(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--trace") {
        std::cout << "TRACE command is reserved for grading\n";
        return 0;
    }
    return run();
}

}  // namespace app
