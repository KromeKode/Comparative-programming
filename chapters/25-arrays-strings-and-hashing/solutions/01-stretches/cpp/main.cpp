// Reads a net change to look for, then a change for each day, and finds the stretches
// of days in a row whose changes add up to it: how many there are, the longest, and the
// shortest. One pass with running totals and a hash table finds them all.
#include <cstdint>
#include <iostream>
#include <optional>
#include <regex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

constexpr std::size_t MAX_DAYS = 1'000'000;
constexpr std::int64_t LIMIT = 1'000'000'000;  // the largest change, either way
constexpr std::int64_t TARGET_LIMIT = 1'000'000'000'000'000;  // the largest target
constexpr std::int64_t MODULUS = 2'147'483'647;  // 2^31 - 1, for Park-Miller

const std::regex WHOLE(R"([ \t]*(-?[0-9]{1,10})[ \t]*)");
const std::regex TARGET(R"([ \t]*(-?[0-9]{1,16})[ \t]*)");
const std::regex RANDOM(R"([ \t]*random[ \t]+([0-9]{1,10})[ \t]+([0-9]{1,10}))"
                        R"([ \t]+([0-9]{1,10})[ \t]*)");

// What the hash table keeps for each running total: how many days so far have had it,
// and the first and the last of them.
struct Seen {
    std::int64_t count;
    std::int64_t first, last;
};

// Adds the days that a line gives to days, and returns nothing, or the error.
std::optional<std::string> add_days(const std::string& line, std::vector<std::int64_t>& days) {
    const std::string expected =
        "expected a change from -1000000000 to 1000000000, or random N SEED SPREAD";
    std::smatch m;
    if (std::regex_match(line, m, WHOLE)) {
        std::int64_t change = std::stoll(m[1]);
        if (change < -LIMIT || change > LIMIT) {
            return expected;
        }
        days.push_back(change);
    } else if (std::regex_match(line, m, RANDOM)) {
        std::int64_t n = std::stoll(m[1]), seed = std::stoll(m[2]), spread = std::stoll(m[3]);
        if (n < 1 || n > static_cast<std::int64_t>(MAX_DAYS) || seed < 1 || seed >= MODULUS ||
            spread > LIMIT) {
            return expected;
        }
        if (days.size() + n > MAX_DAYS) {
            return "more than 1000000 days";
        }
        for (std::int64_t k = 0; k < n; k++) {
            seed = seed * 48271 % MODULUS;
            days.push_back(seed % (2 * spread + 1) - spread);
        }
    } else {
        return expected;
    }
    if (days.size() > MAX_DAYS) {
        return "more than 1000000 days";
    }
    return std::nullopt;
}

std::string stretch(std::optional<std::pair<std::int64_t, std::int64_t>> s) {
    if (!s) {
        return "none";
    }
    auto [start, end] = *s;
    if (start == end) {
        return "day " + std::to_string(start) + ", 1 day";
    }
    return "days " + std::to_string(start) + " to " + std::to_string(end) + ", " +
           std::to_string(end - start + 1) + " days";
}

}  // namespace

int main() {
    std::string line;
    std::smatch m;
    std::int64_t target = TARGET_LIMIT + 1;
    if (std::getline(std::cin, line)) {
        if (line.ends_with('\r')) {
            line.pop_back();
        }
        if (std::regex_match(line, m, TARGET)) {
            target = std::stoll(m[1]);
        }
    }
    if (target < -TARGET_LIMIT || target > TARGET_LIMIT) {
        std::cerr << "stretches: line 1: expected a net change from -1000000000000000 to "
                     "1000000000000000\n";
        return 1;
    }
    std::vector<std::int64_t> days;
    long number = 1;
    while (std::getline(std::cin, line)) {
        number++;
        if (line.ends_with('\r')) {
            line.pop_back();
        }
        if (auto error = add_days(line, days)) {
            std::cerr << "stretches: line " << number << ": " << *error << "\n";
            return 1;
        }
    }

    // The days from i + 1 to j add up to total(j) - total(i), where total(j) is the sum
    // of the first j days. So a stretch that ends on day j and adds up to target starts
    // just after a day i whose total is total(j) - target. The table, keyed by total,
    // says how many days so far have had each total, and the first and the last of
    // them; day 0, before the first, has a total of 0. reserve makes room for every
    // total at the start, so the table never has to grow.
    std::unordered_map<std::int64_t, Seen> seen;
    seen.reserve(days.size() + 1);
    seen[0] = {1, 0, 0};
    std::int64_t total = 0, stretches = 0;
    std::optional<std::pair<std::int64_t, std::int64_t>> longest, shortest;
    for (std::int64_t j = 1; j <= static_cast<std::int64_t>(days.size()); j++) {
        total += days[j - 1];
        if (auto it = seen.find(total - target); it != seen.end()) {
            const Seen& want = it->second;
            stretches += want.count;
            // The longest that ends here starts after the first such day, and the
            // shortest after the last. Only a longer or shorter one replaces the one
            // found before, so of those as long, the first is kept.
            if (!longest || j - want.first > longest->second - longest->first + 1) {
                longest = {want.first + 1, j};
            }
            if (!shortest || j - want.last < shortest->second - shortest->first + 1) {
                shortest = {want.last + 1, j};
            }
        }
        // try_emplace adds the total only if it's new; either way, it finds its entry.
        auto [it, added] = seen.try_emplace(total, Seen{0, j, j});
        it->second.count++;
        it->second.last = j;
    }

    std::cout << "days: " << days.size() << "\n";
    std::cout << "stretches with a net change of " << target << ": " << stretches << "\n";
    std::cout << "longest: " << stretch(longest) << "\n";
    std::cout << "shortest: " << stretch(shortest) << "\n";
    return 0;
}
