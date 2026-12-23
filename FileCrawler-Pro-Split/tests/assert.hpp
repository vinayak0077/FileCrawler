#pragma once

#include <cstdio>
#include <vector>

namespace fc::test {

using TestFn = void (*)();

struct TestCase {
    const char* name;
    TestFn fn;
};

inline std::vector<TestCase>& registry()
{
    static std::vector<TestCase> tests;
    return tests;
}

inline int failureCount = 0;

struct Registrar {
    Registrar(const char* name, TestFn fn) { registry().push_back({name, fn}); }
};

} // namespace fc::test

#define FC_CHECK(expr)                                                              \
    do {                                                                            \
        if (!(expr)) {                                                              \
            ++fc::test::failureCount;                                               \
            std::printf("%s(%d): FC_CHECK failed: %s\n", __FILE__, __LINE__, #expr); \
        }                                                                           \
    } while (0)

#define FC_TEST(name)                                                  \
    static void name();                                                \
    static const fc::test::Registrar name##Registrar(#name, &name);    \
    static void name()
