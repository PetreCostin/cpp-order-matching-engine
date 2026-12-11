#pragma once
// A tiny dependency-free test framework: TEST, CHECK and CHECK_EQ.

#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace mini_test {

struct TestCase {
    std::string name;
    std::function<void()> body;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

struct Registrar {
    Registrar(std::string name, std::function<void()> body) {
        registry().push_back({std::move(name), std::move(body)});
    }
};

struct Failure {
    std::string message;
};

template <typename T>
std::string show(const T& value) {
    if constexpr (requires(std::ostream& os) { os << value; }) {
        std::ostringstream os;
        os << value;
        return os.str();
    } else {
        return "<value>";
    }
}

inline int runAll() {
    int failed = 0;
    for (const auto& test : registry()) {
        try {
            test.body();
            std::cout << "[ PASS ] " << test.name << '\n';
        } catch (const Failure& f) {
            ++failed;
            std::cout << "[ FAIL ] " << test.name << "\n         " << f.message << '\n';
        }
    }
    const auto total = static_cast<int>(registry().size());
    std::cout << '\n' << (total - failed) << '/' << total << " tests passed\n";
    return failed == 0 ? 0 : 1;
}

}  // namespace mini_test

#define TEST(name)                                                         \
    static void name();                                                    \
    static const mini_test::Registrar name##_registrar{#name, name};       \
    static void name()

#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            throw mini_test::Failure{std::string(__FILE__) + ":" +                     \
                                     std::to_string(__LINE__) + ": CHECK(" #cond ")"}; \
        }                                                                              \
    } while (0)

#define CHECK_EQ(actual, expected)                                                      \
    do {                                                                                \
        /* copies, not references: `actual` may refer into a temporary */              \
        const auto a_ = (actual);                                                       \
        const auto e_ = (expected);                                                     \
        if (!(a_ == e_)) {                                                              \
            throw mini_test::Failure{std::string(__FILE__) + ":" +                      \
                                     std::to_string(__LINE__) + ": " #actual " == " +   \
                                     mini_test::show(a_) + ", expected " +              \
                                     mini_test::show(e_)};                              \
        }                                                                               \
    } while (0)
