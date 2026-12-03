// Counts the steps that four algorithms take on n numbers, for each n on a line of its
// input: comparisons, which don't depend on the machine or the language. The numbers are
// the same in every language, from the Park-Miller generator, and each row says how much
// each count grew since the row before, which is how the growth shows: x2 for a linear
// algorithm when n doubles, and x4 for a quadratic one.
#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <vector>

constexpr int max_n = 100'000;  // insertion sort takes 2.5 billion comparisons at this size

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

std::int64_t linear_search(std::span<const std::int64_t> a, std::int64_t target) {
    std::int64_t steps = 0;
    for (auto x : a) {
        steps++;
        if (x == target) break;
    }
    return steps;
}

// a must be sorted. Finds where target would go, halving the range each step.
std::int64_t binary_search(std::span<const std::int64_t> a, std::int64_t target) {
    std::int64_t steps = 0;
    std::size_t lo = 0, hi = a.size();
    while (lo < hi) {
        auto mid = lo + (hi - lo) / 2;
        steps++;
        if (a[mid] < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return steps;
}

// Sorts a in place. Each number moves left past every larger one before it.
std::int64_t insertion_sort(std::span<std::int64_t> a) {
    std::int64_t steps = 0;
    for (std::size_t i = 1; i < a.size(); i++) {
        auto key = a[i];
        auto j = i;
        while (j > 0) {
            steps++;
            if (a[j - 1] <= key) break;
            a[j] = a[j - 1];
            j--;
        }
        a[j] = key;
    }
    return steps;
}

// Sorts a in place: sorts each half, then merges the halves.
std::int64_t merge_sort(std::span<std::int64_t> a) {
    if (a.size() < 2) return 0;
    auto mid = a.size() / 2;
    std::vector<std::int64_t> left(a.begin(), a.begin() + mid), right(a.begin() + mid, a.end());
    auto steps = merge_sort(left) + merge_sort(right);
    std::size_t i = 0, j = 0, k = 0;
    while (i < left.size() && j < right.size()) {
        steps++;
        a[k++] = left[i] <= right[j] ? left[i++] : right[j++];
    }
    while (i < left.size()) a[k++] = left[i++];
    while (j < right.size()) a[k++] = right[j++];
    return steps;
}

// now / before, to two decimal places, rounded half up in whole numbers, so that every
// language prints the same: 9 / 8 is 1.13, where a double would give 1.12.
std::string ratio(std::int64_t now, std::int64_t before) {
    auto hundredths = (200 * now + before) / (2 * before);
    return std::format("x{}.{:02}", hundredths / 100, hundredths % 100);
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
    if (n < 2) return std::nullopt;
    return static_cast<int>(n);
}

int main() {
    std::optional<std::array<std::int64_t, 4>> previous;
    int status = 0;
    std::string line;
    for (int number = 1; std::getline(std::cin, line); number++) {
        if (line.ends_with('\r')) line.pop_back();
        if (line.empty()) continue;
        auto n = parse_size(line);
        if (!n) {
            std::cerr << std::format("steps: line {}: not a size from 2 to {}\n", number,
                                     max_n);
            status = 1;
            continue;
        }
        auto a = numbers(*n);
        auto ordered = a;
        std::ranges::sort(ordered);
        auto insertion = a, merge = a;
        std::array<std::int64_t, 4> counts = {
            linear_search(a, 0),                            // 0 is never one of the numbers
            binary_search(ordered, std::int64_t{1} << 31),  // larger than them all
            insertion_sort(insertion),
            merge_sort(merge),
        };
        const std::array<const char*, 4> names = {"linear", "binary", "insertion", "merge"};
        std::cout << "n=" << *n << ": ";
        for (std::size_t i = 0; i < counts.size(); i++) {
            std::cout << (i > 0 ? ", " : "") << names[i] << " " << counts[i];
            if (previous) std::cout << " (" << ratio(counts[i], (*previous)[i]) << ")";
        }
        std::cout << "\n";
        previous = counts;
    }
    return status;
}
