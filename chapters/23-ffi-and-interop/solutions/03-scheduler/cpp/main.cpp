#include <charconv>
#include <cstdint>
#include <iostream>
#include <memory>
#include <new>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <agenda.h>

namespace {

struct Job {
    std::string name;
    std::uint64_t start, every, times, done = 0;
};

// The task, for every job. A captureless lambda would do as well; either way, the Job
// travels as the context, since a C function pointer can't carry one.
void tick(Agenda *agenda, std::uint64_t now, void *context) {
    auto *job = static_cast<Job *>(context);
    job->done++;
    std::cout << now << ' ' << job->name << ' ' << job->done << '/' << job->times << '\n';
    if (job->done < job->times && agenda_at(agenda, now + job->every, tick, job) != AGENDA_OK) {
        // An exception can't go through agenda_run's C frames, so this ends the program.
        std::cerr << "ticker: out of memory\n";
        std::exit(1);
    }
}

std::optional<std::uint64_t> number(std::string_view text, std::size_t max_digits) {
    if (text.empty() || text.size() > max_digits) return std::nullopt;
    std::uint64_t value = 0;
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc() || end != text.data() + text.size()) return std::nullopt;
    return value;
}

// "NAME START EVERY TIMES", with one space between each.
std::optional<Job> parse(std::string_view line) {
    std::vector<std::string_view> fields;
    for (std::size_t at = 0;;) {
        std::size_t space = line.find(' ', at);
        fields.push_back(line.substr(at, space - at));
        if (space == std::string_view::npos) break;
        at = space + 1;
    }
    if (fields.size() != 4 || fields[0].empty()) return std::nullopt;
    auto start = number(fields[1], 9), every = number(fields[2], 9), times = number(fields[3], 4);
    if (!start || !every || !times || *times == 0) return std::nullopt;
    return Job{std::string(fields[0]), *start, *every, *times};
}

}  // namespace

int main() {
    // The scheduler keeps pointers to the jobs, so they mustn't move while it runs: the
    // vector is filled first, and not changed after.
    std::vector<Job> jobs;
    int status = 0;
    std::string line;
    for (long number = 1; std::getline(std::cin, line); number++) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        if (auto job = parse(line)) {
            jobs.push_back(std::move(*job));
        } else {
            std::cerr << "ticker: line " << number << ": expected NAME START EVERY TIMES\n";
            status = 1;
        }
    }
    std::unique_ptr<Agenda, decltype(&agenda_free)> agenda(agenda_new(), agenda_free);
    if (!agenda) throw std::bad_alloc();
    for (Job &job : jobs) {
        if (agenda_at(agenda.get(), job.start, tick, &job) != AGENDA_OK) throw std::bad_alloc();
    }
    // Run first, and print after: in one expression, C++17 writes "ran " before it calls
    // agenda_run, whose tasks print too.
    std::uint64_t ran = agenda_run(agenda.get());
    std::cout << "ran " << ran << " tasks\n";
    return status;
}
