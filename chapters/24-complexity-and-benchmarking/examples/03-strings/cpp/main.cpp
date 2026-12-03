// Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
// with s = s + piece, and with s += piece. It prints the length on stdout, and how long
// each way took on stderr. Each way runs once: a run that takes milliseconds is far above
// the clock's resolution, and doubling n shows the growth.
#include <chrono>
#include <format>
#include <iostream>
#include <optional>
#include <string>

using Clock = std::chrono::steady_clock;  // never goes back, unlike system_clock

constexpr int max_n = 1'000'000;

// s + piece makes a new string, with a copy of all of s, and then it replaces s.
std::string by_adding(int n) {
    std::string s;
    for (int i = 0; i < n; i++) s = s + std::to_string(i) + ",";
    return s;
}

// s += piece appends to s in place, and s doubles its buffer when it runs out of room.
std::string by_building(int n) {
    std::string s;
    for (int i = 0; i < n; i++) s += std::to_string(i) + ",";
    return s;
}

// What build(n) gives, and how long it took, in milliseconds.
template <typename Build>
std::pair<std::string, double> timed(Build build, int n) {
    auto start = Clock::now();
    auto text = build(n);
    std::chrono::duration<double, std::milli> elapsed = Clock::now() - start;
    return {std::move(text), elapsed.count()};
}

// The line as a size: only ASCII digits, as std::stoi would also take " 12" and "+5".
std::optional<int> parse_size(const std::string& line) {
    if (line.empty()) return std::nullopt;
    long n = 0;
    for (char c : line) {
        if (c < '0' || c > '9') return std::nullopt;
        n = n * 10 + (c - '0');
        if (n > max_n) return std::nullopt;
    }
    if (n < 1) return std::nullopt;
    return static_cast<int>(n);
}

int main() {
    int status = 0;
    std::string line;
    for (int number = 1; std::getline(std::cin, line); number++) {
        if (line.ends_with('\r')) line.pop_back();
        if (line.empty()) continue;
        auto n = parse_size(line);
        if (!n) {
            std::cerr << std::format("strings: line {}: not a size from 1 to {}\n", number,
                                     max_n);
            status = 1;
            continue;
        }
        auto [added, adding_ms] = timed(by_adding, *n);
        auto [built, building_ms] = timed(by_building, *n);
        if (added != built) {
            std::cerr << std::format("strings: n={}: the two ways differ\n", *n);
            return 1;
        }
        std::cout << std::format("n={}: {} characters, the same both ways\n", *n,
                                 added.size());
        std::cerr << std::format("n={}: adding {:.1f} ms, building {:.1f} ms\n", *n,
                                 adding_ms, building_ms);
    }
    return status;
}
