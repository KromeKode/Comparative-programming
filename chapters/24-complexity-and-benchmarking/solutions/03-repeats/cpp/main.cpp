// For each line of its input, makes a stream of pseudo-random values and finds its
// repeats: how many there are, the longest run with none, the most common value, and
// how many different values there are in each window of the stream.
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

constexpr std::int64_t most_values = 1'000'000;
constexpr std::int64_t modulus = 2'147'483'647;  // 2^31 - 1, a prime

// The values that a Park-Miller generator makes from seed, each modulo m.
std::vector<std::int64_t> stream(std::int64_t n, std::int64_t m, std::int64_t seed) {
    std::vector<std::int64_t> values(n);
    std::int64_t state = seed;
    for (auto& value : values) {
        state = state * 48271 % modulus;
        value = state % m;
    }
    return values;
}

// Where the first of the longest runs with no repeat starts and ends, counting from 0.
// Each value moves the end of a run on by one, and the start past the last time that
// value came, if that's in the run, so it takes one step for each value.
std::pair<std::size_t, std::size_t> longest_run(const std::vector<std::int64_t>& values) {
    std::unordered_map<std::int64_t, std::size_t> last;
    // Room for every value at once, so that the table isn't rebuilt each time it grows.
    last.reserve(values.size());
    std::size_t start = 0, best_start = 0, best_end = 0;
    for (std::size_t end = 0; end < values.size(); end++) {
        // try_emplace leaves the place the value had before, if it had one.
        auto [place, added] = last.try_emplace(values[end], end);
        if (!added) {
            if (place->second >= start) start = place->second + 1;
            place->second = end;
        }
        if (end - start > best_end - best_start) {
            best_start = start;
            best_end = end;
        }
    }
    return {best_start, best_end};
}

// The fewest and the most different values in w values in a row. As the window moves
// on by one, one value comes in and one goes out, so it keeps a count of each.
std::pair<std::size_t, std::size_t> windows(const std::vector<std::int64_t>& values,
                                            std::size_t w) {
    std::unordered_map<std::int64_t, std::size_t> counts;
    std::size_t different = 0, fewest = w, most = 0;
    for (std::size_t i = 0; i < values.size(); i++) {
        if (++counts[values[i]] == 1) different++;
        if (i >= w && --counts[values[i - w]] == 0) different--;
        if (i + 1 >= w) {
            fewest = std::min(fewest, different);
            most = std::max(most, different);
        }
    }
    return {fewest, most};
}

void report(std::int64_t n, std::int64_t m, std::int64_t w, std::int64_t seed) {
    auto values = stream(n, m, seed);
    auto [start, end] = longest_run(values);
    std::unordered_map<std::int64_t, std::size_t> counts;
    counts.reserve(values.size());
    for (auto value : values) counts[value]++;
    // The most times, and then the smallest value.
    auto [common, times] = *std::ranges::max_element(counts, [](auto& a, auto& b) {
        return a.second < b.second || (a.second == b.second && a.first > b.first);
    });
    auto [fewest, most] = windows(values, w);
    std::cout << "n=" << n << " m=" << m << " w=" << w << " seed=" << seed << '\n'
              << "  repeats: " << values.size() - counts.size() << '\n'
              << "  longest run with no repeat: " << end - start + 1 << ", from " << start + 1
              << " to " << end + 1 << '\n'
              << "  most common value: " << common << ", " << times
              << (times == 1 ? " time" : " times") << '\n'
              << "  different values in a window: " << fewest << " to " << most << '\n';
}

// The field as a whole number, or nothing: only ASCII digits, at most 10, as std::stoll
// would also take " 12" and "+5".
std::optional<std::int64_t> whole(std::string_view field) {
    if (field.empty() || field.size() > 10) return {};
    std::int64_t n = 0;
    for (char c : field) {
        if (c < '0' || c > '9') return {};
        n = n * 10 + (c - '0');
    }
    return n;
}

// The fields of a line, separated by spaces and tabs. std::istringstream would also
// split at '\v' and '\f'.
std::vector<std::string_view> split(std::string_view line) {
    std::vector<std::string_view> fields;
    for (auto start = line.find_first_not_of(" \t"); start != std::string_view::npos;) {
        auto end = std::min(line.find_first_of(" \t", start), line.size());
        fields.push_back(line.substr(start, end - start));
        start = line.find_first_not_of(" \t", end);
    }
    return fields;
}

}  // namespace

int main() {
    int status = 0;
    std::string line;
    for (int number = 1; std::getline(std::cin, line); number++) {
        if (line.ends_with('\r')) line.pop_back();
        auto fields = split(line);
        if (fields.empty()) continue;
        std::optional<std::int64_t> n, m, w, seed;
        if (fields.size() == 4) {
            n = whole(fields[0]);
            m = whole(fields[1]);
            w = whole(fields[2]);
            seed = whole(fields[3]);
        }
        if (n && m && w && seed && *n >= 1 && *n <= most_values && *m >= 1 && *m <= modulus &&
            *w >= 1 && *w <= *n && *seed >= 1 && *seed < modulus) {
            report(*n, *m, *w, *seed);
        } else {
            std::cerr << "repeats: line " << number << ": expected N M W SEED\n";
            status = 1;
        }
    }
    return status;
}
