#include "tests/test.hpp"

int main() {
    int failed = 0;
    for (const auto& t : mmtest::registry()) {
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
    std::cout << (mmtest::registry().size() - size_t(failed)) << "/" << mmtest::registry().size() << " Tests bestanden\n";
    return failed == 0 ? 0 : 1;
}
