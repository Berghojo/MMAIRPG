#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <thread>

#if defined(__unix__)
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "tests/test.hpp"

namespace {

using Clock = std::chrono::steady_clock;
using mmtest::TestCase;

constexpr size_t SLOWEST_SHOWN = 12;
constexpr double UNKNOWN_SECONDS = 1e9;
constexpr const char* TIMES_SUFFIX = ".zeiten";

struct Part {
    size_t index = 0, count = 1;
};

struct Options {
    const char* filter = nullptr;
    Part part;
    unsigned jobs = 1;
};

Part parsePart(const char* text) {
    unsigned index = 0, count = 1;
    if (!text || std::sscanf(text, "%u/%u", &index, &count) != 2 || count == 0 || index >= count) return {};
    return {index, count};
}

unsigned parseJobs(const char* text) {
    const int jobs = std::atoi(text);
    return jobs > 0 ? unsigned(jobs) : std::max(1u, std::thread::hardware_concurrency());
}

Options parseOptions(int argc, char** argv) {
    Options o;
    o.part = parsePart(std::getenv("MM_TEST_PART"));
    for (int i = 1; i < argc; ++i) {
        const bool hasValue = i + 1 < argc;
        if (!std::strcmp(argv[i], "--shard") && hasValue) o.part = parsePart(argv[++i]);
        else if (!std::strcmp(argv[i], "--jobs") && hasValue) o.jobs = parseJobs(argv[++i]);
        else o.filter = argv[i];
    }
    return o;
}

std::vector<const TestCase*> selectTests(const Options& o) {
    std::vector<const TestCase*> chosen;
    size_t position = 0;
    for (const TestCase& t : mmtest::registry()) {
        if (o.filter && !std::strstr(t.name, o.filter)) continue;
        if (position++ % o.part.count == o.part.index) chosen.push_back(&t);
    }
    return chosen;
}

struct Outcome {
    bool passed = false;
    double seconds = 0;
    std::string report;
};

Outcome runTest(const TestCase& t) {
    Outcome outcome;
    std::ostringstream printed;
    std::streambuf* const console = std::cout.rdbuf(printed.rdbuf());
    std::string problem;
    const Clock::time_point start = Clock::now();
    try {
        t.fn();
        outcome.passed = true;
    } catch (const mmtest::Failure& f) {
        problem = f.message;
    } catch (const std::exception& e) {
        problem = std::string("Exception: ") + e.what();
    }
    std::cout.rdbuf(console);
    outcome.seconds = std::chrono::duration<double>(Clock::now() - start).count();
    outcome.report = printed.str() + (outcome.passed ? "  ok    " : "  FAIL  ") + t.name + "\n";
    if (!outcome.passed) outcome.report += "        " + problem + "\n";
    return outcome;
}

using Times = std::map<std::string, double>;

Times readTimes(const std::string& path) {
    Times times;
    std::ifstream in(path);
    double seconds = 0;
    std::string name;
    while (in >> seconds && std::getline(in >> std::ws, name)) times[name] = seconds;
    return times;
}

void writeTimes(const std::string& path, const Times& times) {
    std::ofstream out(path);
    for (const auto& [name, seconds] : times) out << seconds << " " << name << "\n";
}

int summarize(size_t passed, size_t total) {
    std::printf("%zu/%zu Tests bestanden\n", passed, total);
    return passed == total ? 0 : 1;
}

int runInTurn(const std::vector<const TestCase*>& tests) {
    size_t passed = 0;
    for (const TestCase* t : tests) {
        const Outcome outcome = runTest(*t);
        passed += outcome.passed ? 1 : 0;
        std::fputs(outcome.report.c_str(), stdout);
        std::fflush(stdout);
    }
    return summarize(passed, tests.size());
}

#if defined(__unix__)

enum class Verdict : int { Waiting, Running, Passed, Failed };

struct SharedResult {
    std::atomic<Verdict> verdict;
    double seconds;
};

struct SharedBoard {
    std::atomic<size_t> next;
    SharedResult results[1];
};

SharedBoard* shareBoard(size_t tests) {
    const size_t bytes = sizeof(SharedBoard) + tests * sizeof(SharedResult);
    void* memory = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    return memory == MAP_FAILED ? nullptr : static_cast<SharedBoard*>(memory);
}

void printWhole(const std::string& text) {
    size_t sent = 0;
    while (sent < text.size()) {
        const ssize_t n = write(STDOUT_FILENO, text.data() + sent, text.size() - sent);
        if (n <= 0) return;
        sent += size_t(n);
    }
}

void work(SharedBoard& board, const std::vector<const TestCase*>& tests) {
    for (size_t i = board.next++; i < tests.size(); i = board.next++) {
        board.results[i].verdict = Verdict::Running;
        const Outcome outcome = runTest(*tests[i]);
        printWhole(outcome.report);
        board.results[i].seconds = outcome.seconds;
        board.results[i].verdict = outcome.passed ? Verdict::Passed : Verdict::Failed;
    }
}

void startWorker(SharedBoard& board, const std::vector<const TestCase*>& tests) {
    std::fflush(nullptr);
    if (fork() != 0) return;
    work(board, tests);
    std::fflush(nullptr);
    _exit(0);
}

void printSlowest(const Times& times) {
    std::vector<std::pair<double, std::string>> slowest;
    for (const auto& [name, seconds] : times) slowest.push_back({seconds, name});
    std::sort(slowest.rbegin(), slowest.rend());
    slowest.resize(std::min(slowest.size(), SLOWEST_SHOWN));
    std::printf("Langsamste Tests:\n");
    for (const auto& [seconds, name] : slowest) std::printf("  %6.1f s  %s\n", seconds, name.c_str());
}

int runTogether(std::vector<const TestCase*> tests, unsigned jobs, const std::string& timesPath) {
    Times known = readTimes(timesPath);
    auto expected = [&](const TestCase* t) {
        const auto it = known.find(t->name);
        return it == known.end() ? UNKNOWN_SECONDS : it->second;
    };
    std::stable_sort(tests.begin(), tests.end(), [&](const TestCase* a, const TestCase* b) { return expected(a) > expected(b); });

    SharedBoard* board = shareBoard(tests.size());
    if (!board) return runInTurn(tests);
    for (unsigned k = 0; k < jobs; ++k) startWorker(*board, tests);
    int status = 0;
    while (wait(&status) > 0)
        if (!WIFEXITED(status) && board->next < tests.size()) startWorker(*board, tests);

    size_t passed = 0;
    Times measured;
    for (size_t i = 0; i < tests.size(); ++i) {
        const Verdict verdict = board->results[i].verdict;
        if (verdict == Verdict::Passed) ++passed;
        if (verdict == Verdict::Running) std::printf("  FAIL  %s\n        abgestuerzt\n", tests[i]->name);
        if (verdict == Verdict::Passed || verdict == Verdict::Failed) known[tests[i]->name] = measured[tests[i]->name] = board->results[i].seconds;
    }
    writeTimes(timesPath, known);
    printSlowest(measured);
    return summarize(passed, tests.size());
}

#else

int runTogether(const std::vector<const TestCase*>& tests, unsigned, const std::string&) { return runInTurn(tests); }

#endif

}  // namespace

int main(int argc, char** argv) {
    const Options options = parseOptions(argc, argv);
    const std::vector<const TestCase*> tests = selectTests(options);
    if (options.jobs > 1) return runTogether(tests, options.jobs, std::string(argv[0]) + TIMES_SUFFIX);
    return runInTurn(tests);
}
