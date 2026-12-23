#include "assert.hpp"
#include "core/navigator.hpp"

FC_TEST(navigatorVisitBackForward)
{
    fc::Navigator navigator;
    FC_CHECK(!navigator.canBack() && !navigator.canForward());

    navigator.visit(L"C:\\");
    navigator.visit(L"C:\\Users");
    navigator.visit(L"C:\\Users\\x");
    FC_CHECK(navigator.current() == L"C:\\Users\\x");
    FC_CHECK(navigator.canBack() && !navigator.canForward());

    FC_CHECK(navigator.back() == L"C:\\Users");
    FC_CHECK(navigator.back() == L"C:\\");
    FC_CHECK(!navigator.canBack());
    FC_CHECK(navigator.forward() == L"C:\\Users");
    FC_CHECK(navigator.canForward());
}

FC_TEST(navigatorVisitDropsForwardHistory)
{
    fc::Navigator navigator;
    navigator.visit(L"C:\\");
    navigator.visit(L"C:\\Users");
    navigator.back();
    navigator.visit(L"C:\\Windows");
    FC_CHECK(!navigator.canForward());
    FC_CHECK(navigator.current() == L"C:\\Windows");
    FC_CHECK(navigator.back() == L"C:\\");
}

FC_TEST(navigatorParent)
{
    FC_CHECK(fc::Navigator::parent(L"C:\\Users\\x") == fc::Path(L"C:\\Users"));
    FC_CHECK(fc::Navigator::parent(L"C:\\Users\\x\\") == fc::Path(L"C:\\Users"));
    FC_CHECK(fc::Navigator::parent(L"C:\\Users") == fc::Path(L"C:\\"));
    FC_CHECK(!fc::Navigator::parent(L"C:\\").has_value());
    FC_CHECK(fc::Navigator::parent(L"\\\\server\\share\\dir") == fc::Path(L"\\\\server\\share"));
    FC_CHECK(!fc::Navigator::parent(L"\\\\server\\share").has_value());
}
