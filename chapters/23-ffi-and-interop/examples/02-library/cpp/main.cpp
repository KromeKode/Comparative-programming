// Counts the words in its input, with the C library tally, and prints how many there
// were, how many were different, and the ten most common, with how often each came.
// tally reads UTF-8, and a line that isn't gets a message on stderr, isn't counted, and
// makes the exit status 1.
#include <array>
#include <cstddef>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// tally.h wraps its declarations in extern "C" when a C++ compiler reads it, so these
// are C functions, called by their C names.
#include <tally.h>

namespace {

// The error from tally_add, with the offset of the first byte that's wrong.
struct TallyError : std::runtime_error {
    std::size_t offset;
    TallyError(int code, std::size_t offset)
        : std::runtime_error(tally_error(code)), offset(offset) {}
};

// A C++ class around the C library, which owns a Tally and frees it in its destructor.
// A unique_ptr with tally_free as its deleter does the owning, so that WordCount can be
// moved, but not copied, which would free the Tally twice.
class WordCount {
  public:
    WordCount() : tally_(tally_new(), tally_free) {
        if (!tally_) throw std::bad_alloc();
    }

    void add(std::string_view text) {
        std::size_t offset = 0;
        int code = tally_add(tally_.get(), text.data(), text.size(), &offset);
        if (code == TALLY_NO_MEMORY) throw std::bad_alloc();
        if (code != TALLY_OK) throw TallyError(code, offset);
    }

    std::uint64_t total() const { return tally_total(tally_.get()); }
    std::size_t distinct() const { return tally_distinct(tally_.get()); }

    // The words in the entries are the Tally's: they're valid as long as this object.
    template <std::size_t N>
    std::vector<TallyEntry> top() const {
        std::array<TallyEntry, N> entries{};
        std::size_t n = tally_top(tally_.get(), entries.data(), N);
        return {entries.begin(), entries.begin() + static_cast<std::ptrdiff_t>(n)};
    }

  private:
    std::unique_ptr<Tally, decltype(&tally_free)> tally_;
};

}  // namespace

int main() {
    WordCount words;
    int status = 0;
    std::string line;
    for (long number = 1; std::getline(std::cin, line); number++) {
        try {
            words.add(line);
        } catch (const TallyError &error) {
            std::cerr << "tally: line " << number << ", byte " << error.offset + 1 << ": "
                      << error.what() << '\n';
            status = 1;
        }
    }
    std::cout << "words: " << words.total() << ", different: " << words.distinct() << '\n';
    for (const TallyEntry &entry : words.top<10>()) {
        std::cout << entry.count << ' ' << entry.word << '\n';
    }
    return status;
}
