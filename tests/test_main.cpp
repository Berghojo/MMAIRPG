#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "tests/test.hpp"

struct Part {
    size_t index = 0, count = 1;
};

/** MM_TEST_PART=k/n runs every n-th test starting with the k-th (0..n-1), so n processes can share the suite. */
Part chosenPart() {
    const char* text = std::getenv("MM_TEST_PART");
    unsigned index = 0, count = 1;
    if (!text || std::sscanf(text, "%u/%u", &index, &count) != 2 || count == 0 || index >= count) return {};
    return {index, count};
}

/** mm_tests [filter]: runs every test (or only those whose name contains `filter`). */
int main(int argc, char** argv) {
    int failed = 0;
    size_t run = 0, position = 0;
    const Part part = chosenPart();
    for (const auto& t : mmtest::registry()) {
        if (argc > 1 && !std::strstr(t.name, argv[1])) continue;
        if (position++ % part.count != part.index) continue;
        ++run;
        try {
            t.fn();
            std::cout << "  ok    " << t.name << "\n";
        } catch (const mmtest::Failure& f) {
            ++failed;
            std::cout << "  FAIL  " << t.name << "\n        " << f.message << "\n";
        } catch (const std::exception& e) {
            ++failed;
            std::cout << "  FAIL  " << t.name << "\n        Exception: " << e.what() << "\n";
        }
    }
    std::cout << (run - size_t(failed)) << "/" << run << " Tests bestanden\n";
    return failed == 0 ? 0 : 1;
}
