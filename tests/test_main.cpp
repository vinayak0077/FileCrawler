#include "assert.hpp"

int main()
{
    const auto& tests = fc::test::registry();
    for (const auto& test : tests) {
        const int before = fc::test::failureCount;
        test.fn();
        std::printf("%s %s\n", fc::test::failureCount == before ? "PASS" : "FAIL", test.name);
    }

    if (fc::test::failureCount == 0) {
        std::printf("All %zu tests passed.\n", tests.size());
        return 0;
    }
    std::printf("%d check(s) failed.\n", fc::test::failureCount);
    return 1;
}
