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

FC_TEST(TabSetMoveKeepsActiveTab) {
    fc::TabSet tabs;
    tabs.add(L"C:\\a");
    tabs.add(L"C:\\b");
    tabs.add(L"C:\\c");
    tabs.add(L"C:\\d");

    tabs.setActive(1);                       // b
    tabs.move(0, 2);                         // b c a d
    FC_CHECK(tabs.at(0).title == L"b" && tabs.at(1).title == L"c");
    FC_CHECK(tabs.at(2).title == L"a" && tabs.at(3).title == L"d");
    FC_CHECK(tabs.activeIndex() == 0);

    tabs.move(3, 1);                         // b d c a
    FC_CHECK(tabs.at(1).title == L"d" && tabs.activeIndex() == 0);

    tabs.setActive(2);                       // c
    tabs.move(0, 3);                         // d c a b
    FC_CHECK(tabs.activeIndex() == 1 && tabs.active().title == L"c");

    tabs.move(1, 3);                         // moving the active tab itself
    FC_CHECK(tabs.activeIndex() == 3 && tabs.active().title == L"c");

    tabs.move(2, 2);
    tabs.move(9, 0);
    FC_CHECK(tabs.count() == 4 && tabs.at(0).title == L"d");
}
