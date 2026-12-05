// Works out what a growable list does while n items are pushed onto it, one at a time,
// for each policy and n on a line of its input: how many times it grows, how many items
// it copies, and how much room is left over.
#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

constexpr std::int64_t max_value = 1'000'000;
constexpr std::array<std::string_view, 5> policies = {"c++", "rust", "java", "python", "v8"};

// The capacity that a full list of this capacity grows to when one more is pushed.
std::int64_t grown(std::string_view policy, std::int64_t k, std::int64_t capacity) {
    auto needed = capacity + 1;
    if (policy == "c++") return std::max<std::int64_t>(2 * capacity, 1);  // std::vector
    if (policy == "rust") return std::max<std::int64_t>(2 * capacity, 4);  // Vec, 8 bytes
    if (policy == "java") return capacity > 0 ? capacity + capacity / 2 : 10;  // ArrayList
    if (policy == "python") return (needed + (needed >> 3) + 6) & ~std::int64_t{3};  // list
    if (policy == "v8") return needed + (needed >> 1) + 16;  // JavaScript's arrays
    return capacity + k;                                     // add
}

// The field as a whole number from 1 to max_value: only ASCII digits, as std::stoi would
// also take "+5".
std::optional<std::int64_t> whole(const std::string& field) {
    std::int64_t n = 0;
    for (char c : field) {
        if (c < '0' || c > '9') return std::nullopt;
        n = n * 10 + (c - '0');
        if (n > max_value) return std::nullopt;
    }
    if (n < 1) return std::nullopt;
    return n;
}

// The line for one policy and n, or throws std::invalid_argument with what's wrong.
std::string describe(const std::vector<std::string>& fields) {
    std::int64_t k = 0;
    std::string name;
    if (!fields.empty() && fields[0] == "add") {
        if (fields.size() != 3) throw std::invalid_argument("expected POLICY N, or add K N");
        auto size = whole(fields[1]);
        if (!size) throw std::invalid_argument("K must be a whole number from 1 to 1000000");
        k = *size;
        name = std::format("add {}", k);
    } else if (fields.size() == 2) {
        if (std::ranges::find(policies, fields[0]) == policies.end()) {
            throw std::invalid_argument(std::format("unknown policy \"{}\"", fields[0]));
        }
        name = fields[0];
    } else {
        throw std::invalid_argument("expected POLICY N, or add K N");
    }
    auto parsed = whole(fields.back());
    if (!parsed) throw std::invalid_argument("N must be a whole number from 1 to 1000000");
    auto n = *parsed;

    // It grows when a push finds it full, and then copies everything it holds.
    std::int64_t capacity = 0, growths = 0, copies = 0, most = 0;
    while (capacity < n) {
        copies += capacity;
        most = capacity;
        growths++;
        capacity = grown(fields[0], k, capacity);
    }
    auto hundredths = (200 * copies + n) / (2 * n);  // copies / n, rounded half up
    return std::format(
        "{} {}: {} {}, {} {} ({}.{:02} per item, at most {} in one push), {} unused", name, n,
        growths, growths == 1 ? "growth" : "growths", copies, copies == 1 ? "copy" : "copies",
        hundredths / 100, hundredths % 100, most, capacity - n);
}

int main() {
    int status = 0;
    std::string line;
    for (int number = 1; std::getline(std::cin, line); number++) {
        if (line.ends_with('\r')) line.pop_back();
        // Spaces and tabs only: >> would also split at "\v" and "\f".
        std::vector<std::string> fields;
        for (std::size_t at = 0; at < line.size();) {
            auto start = line.find_first_not_of(" \t", at);
            if (start == std::string::npos) break;
            auto end = std::min(line.find_first_of(" \t", start), line.size());
            fields.push_back(line.substr(start, end - start));
            at = end;
        }
        if (fields.empty()) continue;
        try {
            std::cout << describe(fields) << "\n";
        } catch (const std::invalid_argument& err) {
            std::cerr << std::format("grow: line {}: {}\n", number, err.what());
            status = 1;
        }
    }
    return status;
}
