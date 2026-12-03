// Reads whole numbers, one on each line, and prints them in order. It reads each number
// with C's strtol, and sorts them with C's qsort, so that every version of this program,
// in every language, calls the same two C functions. A line that strtol doesn't take
// whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
// status is then 1. Blank lines are skipped.
#include <cerrno>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

// C++ calls C with nothing in between: <cstdlib> declares strtol and qsort inside
// extern "C" { ... }, which tells the compiler to use C's names and C's calling
// convention for them. Both are also in namespace std.
namespace {

// qsort wants a pointer to a function. Strictly, the function should have C's language
// linkage, extern "C", but GCC, Clang, and MSVC call C++ functions the same way, so a
// plain function, or a lambda that captures nothing, works.
int compare_longs(const void *a, const void *b) {
    long x = *static_cast<const long *>(a), y = *static_cast<const long *>(b);
    return (x > y) - (x < y);
}

}  // namespace

int main() {
    std::vector<long> numbers;
    int status = 0;
    std::string line;
    for (long number = 1; std::getline(std::cin, line); number++) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        // c_str() gives a pointer to the characters followed by a '\0', which is what C
        // means by a string. It lives as long as line does and line doesn't change.
        const char *text = line.c_str();
        char *end = nullptr;
        errno = 0;
        long value = std::strtol(text, &end, 10);
        // A std::string can hold a '\0', which stops strtol early, so end is checked
        // against the string's own length.
        if (end == text || end != text + line.size()) {
            std::cerr << "sortnums: line " << number << ": not a whole number\n";
            status = 1;
            continue;
        }
        if (errno == ERANGE) {
            std::cerr << "sortnums: line " << number << ": out of range\n";
            status = 1;
            continue;
        }
        numbers.push_back(value);
    }
    // A vector's elements are one array, as C's are, and data() points at the first.
    std::qsort(numbers.data(), numbers.size(), sizeof(long), compare_longs);
    for (long value : numbers) std::cout << value << '\n';
    return status;
}
