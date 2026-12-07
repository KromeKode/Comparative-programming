// A hash table with open addressing: every key is in the slots array itself, and a key
// whose slot is taken goes in the next free one. It reads commands, one a line, to set,
// get, and delete keys, and to show how full the table is and where each key went.
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

constexpr std::size_t FIRST_CAPACITY = 8;
constexpr std::string_view EXPECTED =
    "expected set KEY VALUE, get KEY, del KEY, stats, or dump";

struct Empty {};
struct Entry {
    std::string key, value;
};
struct Tombstone {};  // what a deleted key leaves in its slot
using Slot = std::variant<Empty, Entry, Tombstone>;

// The 32-bit FNV-1a hash of a key's UTF-8 bytes, as in example 03. Unsigned arithmetic
// wraps around, so a uint32_t keeps the low 32 bits of each product.
std::uint32_t fnv1a(std::string_view key) {
    std::uint32_t h = 2166136261u;
    for (unsigned char b : key) {
        h = (h ^ b) * 16777619u;
    }
    return h;
}

class Table {
   public:
    std::size_t size = 0;  // how many keys are set
    std::size_t tombstones = 0;

    std::size_t capacity() const { return slots_.size(); }
    const std::vector<Slot>& slots() const { return slots_; }

    std::optional<std::string> get(std::string_view key) const {
        if (auto* entry = std::get_if<Entry>(&slots_[find(key).first])) {
            return entry->value;
        }
        return std::nullopt;
    }

    void set(std::string_view key, std::string_view value) {
        auto [s, first] = find(key);
        if (auto* entry = std::get_if<Entry>(&slots_[s])) {
            entry->value = value;  // the key is set: change its value where it is
            return;
        }
        size++;
        if (first) {  // take the first tombstone on the way
            slots_[*first] = Entry{std::string(key), std::string(value)};
            tombstones--;
            return;
        }
        slots_[s] = Entry{std::string(key), std::string(value)};
        // Tombstones count: a table full of them has no empty slot to stop a search.
        if ((size + tombstones) * 4 > capacity() * 3) {
            rebuild(size * 2 > capacity() ? capacity() * 2 : capacity());
        }
    }

    bool del(std::string_view key) {
        Slot& slot = slots_[find(key).first];
        if (!std::holds_alternative<Entry>(slot)) {
            return false;
        }
        slot = Tombstone{};  // an empty slot would cut off the keys after it
        size--;
        tombstones++;
        return true;
    }

    // How many slots a get looks at for the key furthest from its start.
    std::size_t longest_probe() const {
        std::size_t longest = 0;
        for (std::size_t s = 0; s < capacity(); s++) {
            if (auto* entry = std::get_if<Entry>(&slots_[s])) {
                longest =
                    std::max(longest, ((s - start(entry->key)) & (capacity() - 1)) + 1);
            }
        }
        return longest;
    }

   private:
    std::vector<Slot> slots_ = std::vector<Slot>(FIRST_CAPACITY);  // all Empty

    // The slot to look in first. The capacity is a power of two, so the hash's low bits
    // pick it.
    std::size_t start(std::string_view key) const {
        return fnv1a(key) & (capacity() - 1);
    }

    // Looks at the slots from the key's start, one after another, around to slot 0
    // after the last, until the key or an empty slot. Returns where it stopped, and the
    // first tombstone on the way, if there was one.
    std::pair<std::size_t, std::optional<std::size_t>> find(std::string_view key) const {
        std::size_t s = start(key);
        std::optional<std::size_t> first;
        while (!std::holds_alternative<Empty>(slots_[s])) {
            if (std::holds_alternative<Tombstone>(slots_[s])) {
                if (!first) {
                    first = s;
                }
            } else if (std::get<Entry>(slots_[s]).key == key) {
                break;
            }
            s = (s + 1) & (capacity() - 1);
        }
        return {s, first};
    }

    // Puts every key in a new array of slots, in the order of the old slots, and leaves
    // the tombstones behind.
    void rebuild(std::size_t capacity) {
        std::vector<Slot> old = std::exchange(slots_, std::vector<Slot>(capacity));
        tombstones = 0;
        for (Slot& slot : old) {
            if (auto* entry = std::get_if<Entry>(&slot)) {
                std::size_t s = start(entry->key);
                while (!std::holds_alternative<Empty>(slots_[s])) {
                    s = (s + 1) & (capacity - 1);
                }
                slots_[s] = std::move(slot);
            }
        }
    }
};

// The words of a line, split at spaces and tabs.
std::vector<std::string_view> split(std::string_view line) {
    std::vector<std::string_view> words;
    std::size_t i = 0;
    while (true) {
        i = line.find_first_not_of(" \t", i);
        if (i == std::string_view::npos) {
            return words;
        }
        std::size_t end = std::min(line.find_first_of(" \t", i), line.size());
        words.push_back(line.substr(i, end - i));
        i = end;
    }
}

}  // namespace

int main() {
    std::string input(std::istreambuf_iterator<char>(std::cin), {});
    std::string_view rest = input;
    Table table;
    std::string out;
    int status = 0;
    for (long number = 1; !rest.empty(); number++) {
        std::size_t end = std::min(rest.find('\n'), rest.size());
        std::string_view line = rest.substr(0, end);
        rest.remove_prefix(std::min(end + 1, rest.size()));
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }
        auto w = split(line);
        if (w.empty()) {
            continue;  // a blank line
        } else if (w.size() == 3 && w[0] == "set") {
            table.set(w[1], w[2]);
        } else if (w.size() == 2 && w[0] == "get") {
            auto value = table.get(w[1]);
            out.append(w[1]).append(value ? " = " + *value : " is not set") += '\n';
        } else if (w.size() == 2 && w[0] == "del") {
            if (!table.del(w[1])) {
                out.append(w[1]).append(" is not set\n");
            }
        } else if (w.size() == 1 && w[0] == "stats") {
            out += "size " + std::to_string(table.size) + ", capacity " +
                   std::to_string(table.capacity()) + ", tombstones " +
                   std::to_string(table.tombstones) + ", longest probe " +
                   std::to_string(table.longest_probe()) + "\n";
        } else if (w.size() == 1 && w[0] == "dump") {
            for (std::size_t s = 0; s < table.capacity(); s++) {
                if (auto* entry = std::get_if<Entry>(&table.slots()[s])) {
                    out += std::to_string(s) + ": " + entry->key + " = " + entry->value + "\n";
                } else if (std::holds_alternative<Tombstone>(table.slots()[s])) {
                    out += std::to_string(s) + ": (tombstone)\n";
                }
            }
        } else {
            std::cerr << "table: line " << number << ": " << EXPECTED << "\n";
            status = 1;
        }
    }
    std::cout << out;
    return status;
}
