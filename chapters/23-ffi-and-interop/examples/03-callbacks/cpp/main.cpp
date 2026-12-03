// Fills in a template. The input starts with values, one name=value on each line, and
// after the first blank line is the template, in which each {{name}} is replaced with
// its value, by the C library template, which calls back into this program for each
// one. A mistake gets a message on stderr, with its line and column, and the exit
// status is then 1.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <template.h>

namespace {

// Renders templates with values from a map. C can't call a member function, or a
// lambda that captures anything, so the callback is a static function, and the object
// travels to it as the void * context.
class Renderer {
  public:
    explicit Renderer(std::map<std::string, std::string, std::less<>> values)
        : values_(std::move(values)) {}

    // The result, or nothing, with the error in error.
    bool render(std::string_view text, std::string &result, TemplateError &error) {
        std::size_t length = 0;
        // The result is C's, from malloc, so a unique_ptr gives it back with template_free.
        std::unique_ptr<char, decltype(&template_free)> rendered(
            template_render(text.data(), text.size(), lookup, this, &length, &error),
            template_free);
        if (!rendered) return false;
        result.assign(rendered.get(), length);
        return true;
    }

    const std::string &missing() const { return missing_; }

  private:
    // An exception mustn't go through C's frames, which can't be unwound, so any is
    // caught here, and turned into a return value. noexcept says that none escapes.
    static int lookup(void *context, const char *name, std::size_t name_length,
                      TemplateOutput *out) noexcept {
        auto *self = static_cast<Renderer *>(context);
        try {
            std::string_view key(name, name_length);
            auto found = self->values_.find(key);
            if (found == self->values_.end()) {
                self->missing_ = key;
                return 1;
            }
            template_write(out, found->second.data(), found->second.size());
            return 0;
        } catch (...) {
            return 1;
        }
    }

    std::map<std::string, std::string, std::less<>> values_;
    std::string missing_;
};

}  // namespace

int main() {
    std::string input{std::istreambuf_iterator<char>(std::cin), {}};
    std::map<std::string, std::string, std::less<>> values;
    std::size_t at = 0;
    std::uint32_t lines = 0;  // the number of lines before the template
    int status = 0;
    while (at < input.size()) {
        std::size_t end = input.find('\n', at);
        std::size_t next = end == std::string::npos ? input.size() : end + 1;
        if (end == std::string::npos) end = input.size();
        lines++;
        std::string_view line(input.data() + at, end - at);
        at = next;
        if (line.ends_with('\r')) line.remove_suffix(1);
        if (line.empty()) break;
        std::size_t equals = line.find('=');
        if (equals == std::string_view::npos) {
            std::cerr << "render: line " << lines << ": expected name=value\n";
            status = 1;
            continue;
        }
        // Later values win.
        values.insert_or_assign(std::string(line.substr(0, equals)),
                                std::string(line.substr(equals + 1)));
    }
    if (status != 0) return status;
    Renderer renderer(std::move(values));
    std::string result;
    TemplateError error{};
    if (renderer.render(std::string_view(input).substr(at), result, error)) {
        std::cout << result;
        return 0;
    }
    std::cerr << "render: line " << lines + error.line << ", column " << error.column << ": ";
    if (error.code == TEMPLATE_LOOKUP_FAILED) {
        std::cerr << "no value for \"" << renderer.missing() << "\"\n";
    } else {
        std::cerr << template_error(error.code) << '\n';
    }
    return 1;
}
