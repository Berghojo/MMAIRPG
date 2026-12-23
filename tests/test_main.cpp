#include <cstdio>
#include <cstring>

#include "tests/test.hpp"

/** mm_tests [filter] [--shard i/n]: runs every test (or only those whose name contains `filter`), or every n-th of them. */
int main(int argc, char** argv) {
    int failed = 0;
    size_t run = 0, seen = 0;
    int shard = 0, shards = 1;
    if (argc > 2 && !std::strcmp(argv[argc - 2], "--shard")) {
        if (std::sscanf(argv[argc - 1], "%d/%d", &shard, &shards) != 2 || shards < 1 || shard < 0 || shard >= shards) return 2;
        argc -= 2;
    }
    for (const auto& t : mmtest::registry()) {
        if (argc > 1 && !std::strstr(t.name, argv[1])) continue;
        if (int(seen++ % size_t(shards)) != shard) continue;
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
