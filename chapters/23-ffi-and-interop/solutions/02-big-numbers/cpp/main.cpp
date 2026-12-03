#include <iostream>
#include <memory>
#include <new>
#include <string>
#include <string_view>

#include <big.h>

namespace {

// A Big that frees itself. unique_ptr moves but doesn't copy, so each Big is freed once.
using Number = std::unique_ptr<Big, decltype(&big_free)>;

Number own(Big *big) {
    if (big == nullptr) throw std::bad_alloc();
    return Number(big, big_free);
}

std::string to_string(const Number &n) {
    std::unique_ptr<char, decltype(&big_free_string)> text(big_to_string(n.get()),
                                                           big_free_string);
    if (!text) throw std::bad_alloc();
    return text.get();
}

}  // namespace

int main() {
    int status = 0;
    {
        Number sum = own(big_from_u64(0));
        Number product = own(big_from_u64(1));
        std::string line;
        for (long number = 1; std::getline(std::cin, line); number++) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            Big *parsed = nullptr;
            std::size_t offset = 0;
            int code = big_parse(line.data(), line.size(), &parsed, &offset);
            if (code == BIG_SYNTAX) {
                std::cerr << "bigsum: line " << number << ", column " << offset + 1 << ": "
                          << big_error(code) << '\n';
                status = 1;
                continue;
            }
            Number value = own(code == BIG_OK ? parsed : nullptr);
            // Assigning to a unique_ptr frees what it held before.
            sum = own(big_add(sum.get(), value.get()));
            product = own(big_mul(product.get(), value.get()));
        }
        std::cout << "sum: " << to_string(sum) << '\n';
        std::cout << "product: " << to_string(product) << '\n';
    }  // sum and product are freed here, at the end of their scope
    std::cout << "live: " << big_live() << '\n';
    return status;
}
