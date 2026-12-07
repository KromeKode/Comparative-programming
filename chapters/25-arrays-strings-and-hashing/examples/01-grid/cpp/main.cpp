// Reads a grid of whole numbers, then answers questions about it: what do the cells of
// this rectangle add up to? It builds a summed-area table first, in one flat vector, so
// that each answer takes four lookups however big the rectangle is.
#include <charconv>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr long long MAX_CELLS = 1'000'000;
constexpr long long LIMIT = 1'000'000'000;  // the largest a cell can be, either way

// The whole numbers on a line, or nothing if a word isn't one from -LIMIT to LIMIT.
std::optional<std::vector<long long>> numbers(const std::string& line) {
    std::vector<long long> out;
    std::istringstream words(line);
    std::string word;
    while (words >> word) {
        std::string_view digits = word;
        if (digits.starts_with('-')) {
            digits.remove_prefix(1);
        }
        if (digits.empty() || digits.size() > 10 ||
            digits.find_first_not_of("0123456789") != std::string_view::npos) {
            return std::nullopt;
        }
        long long n = 0;
        std::from_chars(word.data(), word.data() + word.size(), n);
        if (n < -LIMIT || n > LIMIT) {
            return std::nullopt;
        }
        out.push_back(n);
    }
    return out;
}

}  // namespace

int main() {
    std::string line;
    std::optional<std::vector<long long>> size;
    if (std::getline(std::cin, line)) {
        size = numbers(line);
    }
    if (!size || size->size() != 2) {
        std::cerr << "grid: line 1: expected ROWS COLUMNS\n";
        return 1;
    }
    long long rows = (*size)[0], cols = (*size)[1];
    if (rows < 1 || cols < 1 || rows * cols > MAX_CELLS) {
        std::cerr << "grid: line 1: expected 1 to " << MAX_CELLS << " cells\n";
        return 1;
    }

    // sums[r * width + c] is the sum of the cells above row r and left of column c,
    // counting from 0, so row 0 and column 0 are all zeros, and no rectangle needs a
    // special case at the edge. One flat vector, row after row, is a two-dimensional
    // array: the cell in row r and column c is r * width + c from the start, which `at`
    // works out.
    long long width = cols + 1;
    std::vector<long long> sums((rows + 1) * width);
    auto at = [&](long long r, long long c) -> long long& { return sums[r * width + c]; };
    for (long long r = 0; r < rows; r++) {
        std::optional<std::vector<long long>> cells;
        if (std::getline(std::cin, line)) {
            cells = numbers(line);
        }
        if (!cells || static_cast<long long>(cells->size()) != cols) {
            std::cerr << "grid: line " << r + 2 << ": expected " << cols << " whole number"
                      << (cols == 1 ? "" : "s") << "\n";
            return 1;
        }
        for (long long c = 0; c < cols; c++) {
            at(r + 1, c + 1) = (*cells)[c] + at(r, c + 1) + at(r + 1, c) - at(r, c);
        }
    }
    std::cout << "grid: " << rows << " rows, " << cols << " columns\n";

    int status = 0;
    long long number = rows + 1;
    while (std::getline(std::cin, line)) {
        number++;
        if (line.find_first_not_of(" \t\r") == std::string::npos) {
            continue;
        }
        auto corners = numbers(line).value_or(std::vector<long long>{});
        if (corners.size() != 4) {
            corners.assign(4, 0);  // which is never inside the grid
        }
        long long r1 = corners[0], c1 = corners[1], r2 = corners[2], c2 = corners[3];
        if (!(1 <= r1 && r1 <= r2 && r2 <= rows && 1 <= c1 && c1 <= c2 && c2 <= cols)) {
            std::cerr << "grid: line " << number
                      << ": expected ROW COLUMN ROW COLUMN, the top left and bottom right "
                         "corners of a rectangle in the grid\n";
            status = 1;
            continue;
        }
        // Everything above and left of the bottom right corner, less what's above the
        // rectangle and what's left of it, plus what's above and left of it, which
        // those two both took away.
        long long total = at(r2, c2) - at(r1 - 1, c2) - at(r2, c1 - 1) + at(r1 - 1, c1 - 1);
        std::cout << "rows " << r1 << " to " << r2 << ", columns " << c1 << " to " << c2
                  << ": " << total << "\n";
    }
    return status;
}
