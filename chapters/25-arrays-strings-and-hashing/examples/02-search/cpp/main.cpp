// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr std::uint64_t BASE = 256;           // one digit for each value a byte can have
constexpr std::uint64_t PRIME = 2147483647;  // 2^31 - 1, so every product fits in 64 bits

struct Counts {
    long naive = 0;       // bytes compared by the naive search
    long windows = 0;     // windows whose hash Rabin-Karp compared
    long hits = 0;        // windows whose hash was the pattern's
    long false_hits = 0;  // hits whose bytes weren't the pattern's
    long checked = 0;     // bytes compared by Rabin-Karp, to check its hits
};

std::string plural(long n, std::string_view one, std::string_view many) {
    return std::to_string(n) + " " + std::string(n == 1 ? one : many);
}

// A std::string holds bytes, and so does a string_view of one; this reads one of them
// as a number from 0 to 255, where a char may be signed.
unsigned byte(std::string_view s, std::size_t i) { return static_cast<unsigned char>(s[i]); }

// Where pattern starts in text, trying each place from the left.
std::vector<std::size_t> naive(std::string_view text, std::string_view pattern,
                               Counts& counts) {
    std::vector<std::size_t> found;
    for (std::size_t i = 0; i + pattern.size() <= text.size(); i++) {
        std::size_t j = 0;
        while (j < pattern.size()) {
            counts.naive++;
            if (text[i + j] != pattern[j]) {
                break;
            }
            j++;
        }
        if (j == pattern.size()) {
            found.push_back(i);
        }
    }
    return found;
}

// Where pattern starts in text, comparing hashes first.
std::vector<std::size_t> rabin_karp(std::string_view text, std::string_view pattern,
                                    Counts& counts) {
    std::size_t m = pattern.size();
    if (m > text.size()) {
        return {};
    }
    // A window's hash is its bytes read as a number in base 256, modulo PRIME. top is
    // what the first byte of a window is worth: BASE^(m-1), modulo PRIME.
    std::uint64_t top = 1, want = 0, have = 0;
    for (std::size_t k = 0; k < m; k++) {
        if (k > 0) {
            top = top * BASE % PRIME;
        }
        want = (want * BASE + byte(pattern, k)) % PRIME;
        have = (have * BASE + byte(text, k)) % PRIME;
    }
    std::vector<std::size_t> found;
    for (std::size_t i = 0; i + m <= text.size(); i++) {
        if (i > 0) {
            // Roll the window one byte right: take away the byte that leaves, shift the
            // rest up a place, and add the byte that arrives. Adding PRIME first keeps
            // the number from going below 0, which an unsigned number would wrap
            // around.
            have = (have + PRIME - byte(text, i - 1) * top % PRIME) % PRIME;
            have = (have * BASE + byte(text, i + m - 1)) % PRIME;
        }
        counts.windows++;
        if (have != want) {
            continue;
        }
        counts.hits++;
        std::size_t j = 0;
        while (j < m) {
            counts.checked++;
            if (text[i + j] != pattern[j]) {
                break;
            }
            j++;
        }
        if (j == m) {
            found.push_back(i);
        } else {
            counts.false_hits++;
        }
    }
    return found;
}

// How many characters s holds: a byte that doesn't start with the bits 10 starts one.
long characters(std::string_view s) {
    long count = 0;
    for (std::size_t i = 0; i < s.size(); i++) {
        count += (byte(s, i) & 0xC0) != 0x80;
    }
    return count;
}

// Reads a line without its \n or \r\n, and says whether there was one.
bool read_line(std::string& line) {
    if (!std::getline(std::cin, line)) {
        return false;
    }
    if (line.ends_with('\r')) {
        line.pop_back();
    }
    return true;
}

}  // namespace

int main() {
    std::string pattern;
    if (!read_line(pattern) || pattern.empty()) {
        std::cerr << "search: line 1: expected a pattern to search for\n";
        return 1;
    }
    std::cout << "pattern: " << plural(static_cast<long>(pattern.size()), "byte", "bytes")
              << ", " << plural(characters(pattern), "character", "characters") << "\n";

    Counts counts;
    long matches = 0, lines_with = 0, number = 0;
    std::string line;
    while (read_line(line)) {
        number++;
        auto found = naive(line, pattern, counts);
        if (rabin_karp(line, pattern, counts) != found) {
            std::cerr << "search: line " << number + 1 << ": the two searches disagree\n";
            std::abort();
        }
        if (found.empty()) {
            continue;
        }
        // The column of a match is one more than the characters before it.
        std::cout << "line " << number << ": at";
        for (std::size_t k = 0; k < found.size(); k++) {
            std::string_view before = std::string_view(line).substr(0, found[k]);
            std::cout << (k > 0 ? ", " : " ") << characters(before) + 1;
        }
        std::cout << "\n";
        matches += static_cast<long>(found.size());
        lines_with++;
    }

    std::cout << plural(matches, "match", "matches") << " on "
              << plural(lines_with, "line", "lines") << "\n";
    std::cout << "naive: " << plural(counts.naive, "byte", "bytes") << " compared\n";
    std::cout << "Rabin-Karp: " << plural(counts.windows, "window", "windows") << ", "
              << plural(counts.hits, "hash hit", "hash hits") << " (" << counts.false_hits
              << " false), " << plural(counts.checked, "byte", "bytes") << " compared\n";
    return 0;
}
