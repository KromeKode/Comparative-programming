#include <charconv>
#include <cstdint>
#include <ctime>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// <ctime> has std::strftime; gmtime_r is POSIX's, which <ctime> declares on Linux and
// macOS as ::gmtime_r. C++20 has std::chrono::format too, but this calls C.
namespace {

struct Request {
    std::int64_t seconds;
    std::string format;
};

std::optional<Request> parse(std::string_view line) {
    std::size_t space = line.find(' ');
    if (space == std::string_view::npos) return std::nullopt;
    std::string_view number = line.substr(0, space);
    // from_chars takes a '-' but not a '+' or spaces, which is what's wanted here.
    std::int64_t seconds = 0;
    auto [end, error] = std::from_chars(number.data(), number.data() + number.size(), seconds);
    if (error != std::errc() || end != number.data() + number.size()) return std::nullopt;
    return Request{seconds, std::string(line.substr(space + 1))};
}

// strftime returns 0 both when the result doesn't fit and when it's empty, so the format
// gets an "x" in front, which makes it never empty, and the result loses it after.
std::string format_time(const std::tm &tm, const std::string &format) {
    std::string marked = "x" + format;
    std::vector<char> buffer(64);
    std::size_t n;
    while ((n = std::strftime(buffer.data(), buffer.size(), marked.c_str(), &tm)) == 0) {
        buffer.resize(buffer.size() * 2);
    }
    return std::string(buffer.data() + 1, n - 1);
}

}  // namespace

int main() {
    int status = 0;
    std::string line;
    for (long number = 1; std::getline(std::cin, line); number++) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::optional<Request> request = parse(line);
        if (!request) {
            std::cerr << "utctime: line " << number << ": expected SECONDS FORMAT\n";
            status = 1;
            continue;
        }
        std::time_t t = static_cast<std::time_t>(request->seconds);
        std::tm tm{};
        if (gmtime_r(&t, &tm) == nullptr) {
            std::cerr << "utctime: line " << number << ": out of range\n";
            status = 1;
            continue;
        }
        std::cout << format_time(tm, request->format) << '\n';
    }
    return status;
}
