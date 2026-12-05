// Times looking numbers up in a vector and in an unordered_set, for each n on a line of
// its input: n numbers from the Park-Miller generator, and 1,000 lookups, half of them
// for numbers that are there. It prints how many each found on stdout, and the median
// time per lookup on stderr, since the times change from run to run and the counts don't.
//
// measure() is a small benchmark harness: it runs the work for a while before timing
// it, times enough runs at once that the clock's resolution doesn't matter, takes
// several samples, and reports the median.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <iostream>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

using Clock = std::chrono::steady_clock;  // never goes back, unlike system_clock
using namespace std::chrono_literals;

constexpr int max_n = 1'000'000;
constexpr int probes = 1000;
constexpr auto warm_up = 100ms;  // runs first, so that caches settle
constexpr auto sample_time = 10ms;  // each sample at least this, far above the resolution
constexpr int samples_wanted = 7;

// n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
std::vector<std::int64_t> numbers(int n) {
    std::vector<std::int64_t> out;
    std::int64_t state = 1;
    for (int i = 0; i < n; i++) {
        state = state * 48271 % 2147483647;
        out.push_back(state);
    }
    return out;
}

struct Result {
    double median_ns, spread;  // per batch, and as a fraction of the median
    int found;
};

// Times run(), which does one batch of work and returns what it found, and checks what
// it found each time. The empty asm statement tells the compiler that it may have
// changed any memory, so it can't work out the result once and reuse it.
template <typename Run>
Result measure(Run run) {
    const int expected = run();
    auto run_once = [&] {
        int got = run();
        asm volatile("" : : : "memory");
        if (got != expected) {
            std::cerr << std::format("lookup: found {}, then {}\n", expected, got);
            std::exit(1);
        }
    };
    auto start = Clock::now();
    while (Clock::now() - start < warm_up) run_once();
    long reps = 1;
    for (;;) {  // double the runs in a sample until it takes long enough
        start = Clock::now();
        for (long r = 0; r < reps; r++) run_once();
        if (Clock::now() - start >= sample_time) break;
        reps *= 2;
    }
    std::array<double, samples_wanted> samples;
    for (auto& sample : samples) {
        start = Clock::now();
        for (long r = 0; r < reps; r++) run_once();
        std::chrono::duration<double, std::nano> elapsed = Clock::now() - start;
        sample = elapsed.count() / static_cast<double>(reps);
    }
    std::ranges::sort(samples);
    double median = samples[samples_wanted / 2];
    return {median, (samples.back() - samples.front()) / 2 / median, expected};
}

void report(int n) {
    auto items = numbers(n);
    std::unordered_set<std::int64_t> item_set(items.begin(), items.end());
    std::vector<std::int64_t> wanted;  // every other one is in items, and the rest larger
    for (int i = 0; i < probes; i++) {
        wanted.push_back(i % 2 == 0 ? items[std::int64_t{i} * 7919 % n] : (1LL << 31) + i);
    }
    auto in_list = measure([&] {
        int found = 0;
        for (auto x : wanted) found += std::ranges::find(items, x) != items.end();
        return found;
    });
    auto in_set = measure([&] {
        int found = 0;
        for (auto x : wanted) found += item_set.contains(x);
        return found;
    });
    std::cout << std::format("n={}: list found {}, set found {}\n", n, in_list.found,
                             in_set.found);
    std::cerr << std::format("n={}: list {:.1f} ns ±{:.0f}%, set {:.1f} ns ±{:.0f}% per lookup\n",
                             n, in_list.median_ns / probes, in_list.spread * 100,
                             in_set.median_ns / probes, in_set.spread * 100);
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
            std::cerr << std::format("lookup: line {}: not a size from 1 to {}\n", number,
                                     max_n);
            status = 1;
            continue;
        }
        report(*n);
    }
    return status;
}
