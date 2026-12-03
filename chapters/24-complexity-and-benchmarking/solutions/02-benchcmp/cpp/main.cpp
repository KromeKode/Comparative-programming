// Compares two files of Go benchmark results: for each benchmark, the median time in
// each, how far the times spread, and whether the change is more than noise.
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <fstream>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

constexpr std::size_t most_runs = 20;
constexpr std::array<std::string_view, 4> units = {"ns", "µs", "ms", "s"};

// A problem with a file, which stops the program.
struct Problem : std::runtime_error {
    using std::runtime_error::runtime_error;
};

bool is_digits(std::string_view field) {
    auto digit = [](char c) { return c >= '0' && c <= '9'; };
    return !field.empty() && std::ranges::all_of(field, digit);
}

// Digits, with or without a "." and more digits. Not std::stod alone, which takes "1e3",
// "inf", and " 5".
bool is_number(std::string_view field) {
    auto dot = field.find('.');
    if (dot == std::string_view::npos) return is_digits(field);
    return is_digits(field.substr(0, dot)) && is_digits(field.substr(dot + 1));
}

// The ns/op of a result's fields after its name, or nothing if they aren't a result.
std::optional<double> time_per_op(std::span<const std::string_view> fields) {
    if (fields.size() < 3 || fields.size() % 2 == 0 || !is_digits(fields[0])) return {};
    std::vector<double> times;
    for (std::size_t i = 1; i < fields.size(); i += 2) {
        if (!is_number(fields[i])) return {};
        if (fields[i + 1] == "ns/op") {
            double time = 0;
            std::from_chars(fields[i].data(), fields[i].data() + fields[i].size(), time);
            times.push_back(time);
        }
    }
    if (times.size() != 1 || times[0] <= 0) return {};
    return times[0];
}

// Each benchmark's times, and the names in the order a file first has them, as an
// unordered_map has no order.
struct Results {
    std::vector<std::string> names;
    std::unordered_map<std::string, std::vector<double>> times;
};

// The fields of a line, separated by spaces and tabs.
std::vector<std::string_view> split(std::string_view line) {
    std::vector<std::string_view> fields;
    for (auto start = line.find_first_not_of(" \t"); start != std::string_view::npos;) {
        auto end = std::min(line.find_first_of(" \t", start), line.size());
        fields.push_back(line.substr(start, end - start));
        start = line.find_first_not_of(" \t", end);
    }
    return fields;
}

Results read(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw Problem(path + ": can't read it");
    Results found;
    std::string line;
    for (int number = 1; std::getline(file, line); number++) {
        if (line.ends_with('\r')) line.pop_back();
        auto fields = split(line);
        // Go prints a name on its own before its result when it runs with -v.
        if (fields.size() < 2 || !fields[0].starts_with("Benchmark")) continue;
        auto time = time_per_op(std::span(fields).subspan(1));
        if (!time) throw Problem(std::format("{}:{}: not a benchmark result", path, number));
        std::string name(fields[0].substr(9));
        auto [entry, added] = found.times.try_emplace(name);
        if (added) found.names.push_back(name);
        if (entry->second.size() == most_runs) {
            throw Problem(
                std::format("{}:{}: more than {} results for {}", path, number, most_runs, name));
        }
        entry->second.push_back(*time);
    }
    if (file.bad()) throw Problem(path + ": can't read it");
    if (found.names.empty()) throw Problem(path + ": no benchmark results");
    return found;
}

double median(std::vector<double> times) {
    std::ranges::sort(times);
    auto middle = times.size() / 2;
    if (times.size() % 2 == 1) return times[middle];
    return (times[middle - 1] + times[middle]) / 2;
}

// ns to three significant digits, in the largest unit that it's at least 1 of.
std::string duration(double ns) {
    auto exponent = static_cast<int>(std::floor(std::log10(ns)));
    // 100 to 999, or 1000 if it rounded up
    auto digits = std::llround(ns / std::pow(10.0, exponent - 2));
    if (digits == 1000) {
        digits = 100;
        exponent++;
    }
    int unit = std::clamp(exponent < 0 ? 0 : exponent / 3, 0, 3);
    int places = 3 * unit + 2 - exponent;  // after the "."
    if (places <= 0) {
        for (int i = 0; i < -places; i++) digits *= 10;
        return std::format("{}{}", digits, units[unit]);
    }
    auto text = std::format("{:0{}}", digits, places + 1);
    auto whole = text.size() - places;
    return std::format("{}.{}{}", text.substr(0, whole), text.substr(whole), units[unit]);
}

std::string summary(const std::vector<double>& times) {
    double middle = median(times);
    auto [least, most] = std::ranges::minmax(times);
    double spread = std::max(middle - least, most - middle) / middle * 100;
    return std::format("{} ± {:.0f}%", duration(middle), spread);
}

// A time's rank among the sorted times, doubled so that the mean of a tie's ranks is a
// whole number.
std::size_t rank(const std::vector<double>& together, double time) {
    // ranks first + 1 to last
    auto first = std::ranges::lower_bound(together, time) - together.begin();
    auto last = std::ranges::upper_bound(together, time) - together.begin();
    return first + 1 + last;
}

// The chance, as ways over all ways, of choosing older.size() of all the times so that
// their ranks add up to at least as far from the middle as the older times' do.
std::pair<std::uint64_t, std::uint64_t> chance(const std::vector<double>& older,
                                               const std::vector<double>& newer) {
    std::vector<double> together(older);
    together.insert(together.end(), newer.begin(), newer.end());
    std::ranges::sort(together);
    std::size_t count = together.size(), picks = older.size();
    auto middle = static_cast<long>(picks * (count + 1));
    long sum = 0;
    for (double time : older) sum += static_cast<long>(rank(together, time));
    long far = std::labs(sum - middle);
    // ways[j][s]: the ways to choose j of the times so far whose ranks add up to s.
    std::size_t most = count * (count + 1);
    std::vector ways(picks + 1, std::vector<std::uint64_t>(most + 1));
    ways[0][0] = 1;
    for (double time : together) {
        std::size_t step = rank(together, time);
        for (std::size_t chosen = picks; chosen > 0; chosen--) {
            for (std::size_t total = most; total >= step; total--) {
                ways[chosen][total] += ways[chosen - 1][total - step];
            }
        }
    }
    std::uint64_t far_enough = 0, all = 0;
    for (std::size_t total = 0; total <= most; total++) {
        all += ways[picks][total];
        if (std::labs(static_cast<long>(total) - middle) >= far) far_enough += ways[picks][total];
    }
    return {far_enough, all};
}

// The delta and the p and n for a benchmark in both files.
std::pair<std::string, std::string> compare(const std::vector<double>& older,
                                            const std::vector<double>& newer) {
    auto [ways, all] = chance(older, newer);
    std::string delta = "~";
    if (20 * ways <= all) {  // p <= 0.05
        double was = median(older), now = median(newer);
        delta = std::format("{:+.2f}%", (now - was) / was * 100);
    }
    auto thousandths = (2000 * ways + all) / (2 * all);  // p, rounded half up
    return {delta, std::format("(p={}.{:03} n={}+{})", thousandths / 1000, thousandths % 1000,
                               older.size(), newer.size())};
}

// The number of characters in UTF-8 text: the bytes that don't continue a character.
// size() counts bytes, and µ and ± are two each. So does std::format's padding in GCC
// 13's library.
std::size_t characters(std::string_view text) {
    return std::ranges::count_if(text, [](char c) { return (c & 0xC0) != 0x80; });
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "usage: benchcmp OLD NEW\n";
        return 2;
    }
    Results older, newer;
    try {
        older = read(argv[1]);
        newer = read(argv[2]);
    } catch (const Problem& problem) {
        std::cerr << "benchcmp: " << problem.what() << '\n';
        return 1;
    }

    std::vector<std::array<std::string, 5>> rows = {
        {"name", "old time/op", "new time/op", "delta", ""}};
    for (const auto& name : older.names) {
        const auto& old_times = older.times.at(name);
        if (auto same = newer.times.find(name); same != newer.times.end()) {
            auto [delta, p] = compare(old_times, same->second);
            rows.push_back({name, summary(old_times), summary(same->second), delta, p});
        } else {
            rows.push_back({name, summary(old_times), "-", "", ""});
        }
    }
    for (const auto& name : newer.names) {
        if (!older.times.contains(name)) {
            rows.push_back({name, "-", summary(newer.times.at(name)), "", ""});
        }
    }
    std::array<std::size_t, 4> widths{};
    for (const auto& row : rows) {
        for (std::size_t column = 0; column < widths.size(); column++) {
            widths[column] = std::max(widths[column], characters(row[column]) + 2);
        }
    }
    for (const auto& row : rows) {
        std::string line;
        for (std::size_t column = 0; column < widths.size(); column++) {
            line += row[column];
            line.append(widths[column] - characters(row[column]), ' ');
        }
        line += row[4];
        line.erase(line.find_last_not_of(' ') + 1);
        std::cout << line << '\n';
    }
}
