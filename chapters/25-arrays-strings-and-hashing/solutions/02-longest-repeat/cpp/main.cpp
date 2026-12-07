// Finds the longest passage that comes more than once in its input: how long it is, how
// many times it comes, and where it first does. It works on characters, not bytes, and
// finds the length with a binary search, testing each length with a rolling hash.
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

constexpr std::uint64_t BASE = 0x110000;      // one more than the largest code point
constexpr std::uint64_t PRIME = 2147483647;  // 2^31 - 1

// The code points of UTF-8 text, and where each starts in the bytes, with the text's
// length at the end; or nothing if it isn't valid UTF-8: a byte that can't start a
// character, a character cut short, one written with more bytes than it needs, or a
// code point above U+10FFFF or from U+D800 to U+DFFF. The standard library's UTF-8
// decoder, std::codecvt_utf8, has been deprecated since C++17, so this decodes by hand.
std::optional<std::pair<std::vector<char32_t>, std::vector<std::size_t>>> decode(
    const std::string& s) {
    std::vector<char32_t> chars;
    std::vector<std::size_t> starts;
    std::size_t i = 0;
    while (i < s.size()) {
        auto b = static_cast<unsigned char>(s[i]);
        // The first byte says how many bytes follow, and holds the code point's top
        // bits; least is the smallest code point that needs that many bytes.
        int extra = b < 0x80 ? 0 : (b & 0xE0) == 0xC0 ? 1 : (b & 0xF0) == 0xE0 ? 2
                                 : (b & 0xF8) == 0xF0 ? 3 : -1;
        if (extra < 0 || s.size() - i <= static_cast<std::size_t>(extra)) {
            return std::nullopt;
        }
        static constexpr char32_t LEAST[] = {0, 0x80, 0x800, 0x10000};
        char32_t c = extra == 0 ? b : b & (0x3F >> extra);
        for (int k = 1; k <= extra; k++) {
            auto next = static_cast<unsigned char>(s[i + k]);
            if ((next & 0xC0) != 0x80) {
                return std::nullopt;
            }
            c = c << 6 | (next & 0x3F);
        }
        if (c < LEAST[extra] || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) {
            return std::nullopt;
        }
        chars.push_back(c);
        starts.push_back(i);
        i += extra + 1;
    }
    starts.push_back(s.size());
    return std::pair{std::move(chars), std::move(starts)};
}

// The rolling hashes of every window of a given length.
std::vector<std::uint32_t> hashes(const std::vector<char32_t>& text, std::size_t length) {
    std::uint64_t top = 1, h = 0;
    for (std::size_t k = 0; k < length; k++) {
        top = k > 0 ? top * BASE % PRIME : 1;
        h = (h * BASE + text[k]) % PRIME;
    }
    std::vector<std::uint32_t> out{static_cast<std::uint32_t>(h)};
    for (std::size_t i = 1; i + length <= text.size(); i++) {
        // Roll the window one character right, as example 02 rolls it one byte.
        h = (h + PRIME - text[i - 1] * top % PRIME) % PRIME;
        h = (h * BASE + text[i + length - 1]) % PRIME;
        out.push_back(static_cast<std::uint32_t>(h));
    }
    return out;
}

// Whether the windows of a length at i and j have the same characters, which equal
// hashes make likely but don't promise.
bool same(const std::vector<char32_t>& text, std::size_t length, std::size_t i,
          std::size_t j) {
    return std::equal(text.begin() + i, text.begin() + i + length, text.begin() + j);
}

// Whether some passage of this length comes twice.
bool repeats(const std::vector<char32_t>& text, std::size_t length) {
    std::unordered_map<std::uint32_t, std::vector<std::size_t>> seen;  // hash -> starts
    auto all = hashes(text, length);
    seen.reserve(all.size());
    for (std::size_t i = 0; i < all.size(); i++) {
        auto& starts = seen[all[i]];
        for (std::size_t j : starts) {
            if (same(text, length, i, j)) {
                return true;
            }
        }
        starts.push_back(i);
    }
    return false;
}

// Of the passages of this length that come more than once, the one that comes first:
// where it starts, and how many times it comes.
std::pair<std::size_t, long> longest(const std::vector<char32_t>& text, std::size_t length) {
    struct Passage {
        std::size_t first;
        long count;
    };
    std::unordered_map<std::uint32_t, std::vector<Passage>> groups;  // hash -> passages
    auto all = hashes(text, length);
    groups.reserve(all.size());
    for (std::size_t i = 0; i < all.size(); i++) {
        auto& group = groups[all[i]];
        auto it = std::ranges::find_if(
            group, [&](const Passage& p) { return same(text, length, i, p.first); });
        if (it != group.end()) {
            it->count++;
        } else {
            group.push_back({i, 1});
        }
    }
    std::pair<std::size_t, long> best{text.size(), 0};
    for (const auto& [hash, group] : groups) {
        for (const Passage& p : group) {
            if (p.count > 1 && p.first < best.first) {
                best = {p.first, p.count};
            }
        }
    }
    return best;
}

std::string escape(const std::string& passage) {
    std::string out;
    for (char c : passage) {
        switch (c) {
            case '\\':
                out += "\\\\";
                break;
            case '"':
                out += "\\\"";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                out += c;
        }
    }
    return out;
}

}  // namespace

int main() {
    std::string input(std::istreambuf_iterator<char>(std::cin), {});
    // A \n or \r\n at the very end isn't part of the text.
    if (input.ends_with('\n')) {
        input.pop_back();
        if (input.ends_with('\r')) {
            input.pop_back();
        }
    }
    auto decoded = decode(input);
    if (!decoded) {
        std::cerr << "longest: the input isn't valid UTF-8\n";
        return 1;
    }
    const auto& [chars, starts] = *decoded;
    std::size_t n = chars.size();
    std::cout << "text: " << n << (n == 1 ? " character\n" : " characters\n");

    // If a passage of length L comes twice, so do its first L - 1 characters, so the
    // lengths that repeat are 0 to some best. A binary search finds the best with about
    // log2(n) tests, each a pass over the text.
    std::size_t low = 0, high = n == 0 ? 0 : n - 1;  // low repeats; longer than high can't
    while (low < high) {
        std::size_t mid = (low + high + 1) / 2;
        if (repeats(chars, mid)) {
            low = mid;
        } else {
            high = mid - 1;
        }
    }
    if (low == 0) {
        std::cout << "longest repeat: none\n";
        return 0;
    }
    auto [first, count] = longest(chars, low);
    std::cout << "longest repeat: " << low << (low == 1 ? " character, " : " characters, ")
              << count << " times, first at " << first + 1 << "\n";
    std::cout << '"'
              << escape(input.substr(starts[first], starts[first + low] - starts[first]))
              << "\"\n";
    return 0;
}
