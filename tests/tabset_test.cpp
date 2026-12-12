#include "assert.hpp"

#include "core/tab.hpp"

FC_TEST(TabSetAddMakesNewTabActive) {
    fc::TabSet tabs;
    tabs.add(L"C:\\Users\\bob");
    tabs.add(L"D:\\");

    FC_CHECK(tabs.count() == 2);
    FC_CHECK(tabs.activeIndex() == 1);
    FC_CHECK(tabs.active().currentPath() == L"D:\\");
    FC_CHECK(tabs.active().title == L"D:\\");
    FC_CHECK(tabs.at(0).title == L"bob");
    FC_CHECK(tabs.at(0).id != tabs.at(1).id);
}

FC_TEST(TabSetCloseActiveKeepsIndexValid) {
    fc::TabSet tabs;
    tabs.add(L"C:\\a");
    tabs.add(L"C:\\b");
    tabs.add(L"C:\\c");

    tabs.setActive(2);
    tabs.close(2);
    FC_CHECK(tabs.count() == 2);
    FC_CHECK(tabs.activeIndex() == 1);
    FC_CHECK(tabs.active().title == L"b");

    tabs.setActive(0);
    tabs.close(0);
    FC_CHECK(tabs.count() == 1);
    FC_CHECK(tabs.activeIndex() == 0);
    FC_CHECK(tabs.active().title == L"b");
}

FC_TEST(TabSetCloseBeforeActiveShiftsActive) {
    fc::TabSet tabs;
    tabs.add(L"C:\\a");
    tabs.add(L"C:\\b");
    tabs.add(L"C:\\c");

    tabs.close(0);
    FC_CHECK(tabs.count() == 2);
    FC_CHECK(tabs.activeIndex() == 1);
    FC_CHECK(tabs.active().title == L"c");
}

FC_TEST(TabSetCloseLastTabIsIgnored) {
    fc::TabSet tabs;
    tabs.add(L"C:\\a");

    tabs.close(0);
    FC_CHECK(tabs.count() == 1);
    FC_CHECK(tabs.active().title == L"a");

    tabs.close(5);
    FC_CHECK(tabs.count() == 1);
}
