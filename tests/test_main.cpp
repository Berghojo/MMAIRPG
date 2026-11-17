#include <cstring>

#include "tests/test.hpp"

/** mm_tests [filter]: runs every test (or only those whose name contains `filter`). */
int main(int argc, char** argv) {
    int failed = 0;
    size_t run = 0;
    for (const auto& t : mmtest::registry()) {
        if (argc > 1 && !std::strstr(t.name, argv[1])) continue;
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
