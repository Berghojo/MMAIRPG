#pragma once
// Minimal self-contained test framework (no external dependencies).
#include <cmath>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace mmtest {

struct TestCase {
    const char* name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> r;
    return r;
}

struct Failure {
    std::string message;
};

struct Registrar {
    Registrar(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

}  // namespace mmtest

#define MM_CONCAT2(a, b) a##b
#define MM_CONCAT(a, b) MM_CONCAT2(a, b)
#define TEST(name)                                                                                  \
    static void MM_CONCAT(test_fn_, __LINE__)();                                                    \
    static mmtest::Registrar MM_CONCAT(test_reg_, __LINE__)(name, &MM_CONCAT(test_fn_, __LINE__)); \
    static void MM_CONCAT(test_fn_, __LINE__)()

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::ostringstream os_;                                                       \
            os_ << __FILE__ << ":" << __LINE__ << ": CHECK(" #cond ") fehlgeschlagen";    \
            throw mmtest::Failure{os_.str()};                                             \
        }                                                                                 \
    } while (0)

#define CHECK_EQ(a, b)                                                                                    \
    do {                                                                                                  \
        const auto va_ = (a);                                                                             \
        const auto vb_ = (b);                                                                             \
        if (!(va_ == vb_)) {                                                                              \
            std::ostringstream os_;                                                                       \
            os_ << __FILE__ << ":" << __LINE__ << ": CHECK_EQ(" #a ", " #b ") -> " << va_ << " != " << vb_; \
            throw mmtest::Failure{os_.str()};                                                             \
        }                                                                                                 \
    } while (0)

#define CHECK_NEAR(a, b, eps) CHECK(std::abs(double(a) - double(b)) <= (eps))
