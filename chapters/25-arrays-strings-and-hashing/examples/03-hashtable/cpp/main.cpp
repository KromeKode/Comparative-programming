// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

constexpr std::size_t FIRST_BUCKETS = 8;
constexpr std::size_t SHOWN = 5;

// The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply. A uint32_t
// keeps the low 32 bits of the product, which is what FNV-1a wants.
std::uint32_t fnv1a(std::string_view key) {
    std::uint32_t h = 2166136261u;
    for (unsigned char b : key) {
        h = (h ^ b) * 16777619u;
    }
    return h;
}

// A poor hash: words with the same letters, in any order, add up the same.
std::uint32_t byte_sum(std::string_view key) {
    std::uint32_t h = 0;
    for (unsigned char b : key) {
        h += b;
    }
    return h;
}

struct Entry {
    std::string key;
    long count;
    long first;  // where the word first appeared, to break ties
};

// A hash table that counts keys. Each bucket is a vector of the entries whose hash
// picks it, and the table doubles its buckets when there are more keys than buckets.
class ChainedTable {
public:
    using Hash = std::uint32_t (*)(std::string_view);

    explicit ChainedTable(Hash hash) : hash_(hash), buckets_(FIRST_BUCKETS) {}

    std::size_t size() const { return size_; }

    void add(std::string_view key, long position) {
        auto& chain = bucket(key);
        for (Entry& entry : chain) {
            if (entry.key == key) {
                entry.count++;
                return;
            }
        }
        chain.push_back({std::string(key), 1, position});
        if (++size_ > buckets_.size()) {
            grow();
        }
    }

    std::vector<Entry> entries() const {
        std::vector<Entry> out;
        for (const auto& chain : buckets_) {
            out.insert(out.end(), chain.begin(), chain.end());
        }
        return out;
    }

    void report(std::string_view name) const {
        std::size_t used = 0, longest = 0, steps = 0;
        for (const auto& chain : buckets_) {
            used += !chain.empty();
            longest = std::max(longest, chain.size());
            // Finding the k-th key of a chain looks at k entries, so finding all the
            // keys in a chain of n takes 1 + 2 + ... + n steps.
            steps += chain.size() * (chain.size() + 1) / 2;
        }
        std::cout << name << ": " << buckets_.size() << " buckets, " << used
                  << " in use, longest chain " << longest << ", " << steps
                  << (steps == 1 ? " step" : " steps") << " to find every word\n";
    }

private:
    // The number of buckets is a power of two, so the hash's low bits pick one:
    // h & (n - 1) is h % n, without a division.
    std::vector<Entry>& bucket(std::string_view key) {
        return buckets_[hash_(key) & (buckets_.size() - 1)];
    }

    // Every key's bucket depends on how many buckets there are, so every entry moves.
    // It's O(n), but it happens each time the size doubles, so it adds O(1) to each add
    // on average, as with a growing vector. Moving the entries moves their strings'
    // buffers too, rather than copying the characters.
    void grow() {
        std::vector<std::vector<Entry>> old(buckets_.size() * 2);
        old.swap(buckets_);
        for (auto& chain : old) {
            for (Entry& entry : chain) {
                bucket(entry.key).push_back(std::move(entry));
            }
        }
    }

    Hash hash_;
    std::vector<std::vector<Entry>> buckets_;
    std::size_t size_ = 0;
};

}  // namespace

int main() {
    // The input is UTF-8, and the tables hash the bytes of each word. >> reads the
    // words between spaces, tabs, and line breaks.
    ChainedTable good(fnv1a), poor(byte_sum);
    long words = 0;
    std::string word;
    while (std::cin >> word) {
        good.add(word, words);
        poor.add(word, words);
        words++;
    }

    std::cout << "words: " << words << ", different: " << good.size() << "\n";
    auto ranked = good.entries();
    // Most common first, and of words as common, the one that appeared first.
    std::ranges::sort(ranked, [](const Entry& a, const Entry& b) {
        return a.count != b.count ? a.count > b.count : a.first < b.first;
    });
    if (!ranked.empty()) {
        std::cout << "most common:";
        for (std::size_t i = 0; i < ranked.size() && i < SHOWN; i++) {
            std::cout << (i > 0 ? ", " : " ") << ranked[i].key << " (" << ranked[i].count
                      << ")";
        }
        std::cout << "\n";
    }
    good.report("FNV-1a");
    poor.report("sum of bytes");
    return 0;
}
