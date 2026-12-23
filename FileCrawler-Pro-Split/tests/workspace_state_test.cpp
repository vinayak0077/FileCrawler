#include "assert.hpp"
#include "core/workspace_state.hpp"
#include <sstream>

namespace {
std::string encoded(const fc::WorkspaceState& data)
{
    std::ostringstream out;
    FC_CHECK(data.write(out));
    return out.str();
}

fc::WorkspaceState decoded(const std::string& bytes)
{
    std::istringstream in(bytes);
    return fc::WorkspaceState::read(in);
}
}

FC_TEST(pageStylesStaySeparate)
{
    fc::WorkspaceState s;
    s.remember(L"C:\\Work\\", {0,4,1,0,2,1});
    s.remember(L"C:/Images", {2,3,1,1,0,0});
    s.remember(fc::kThisPcPath, {4,1,1,1,0,0});
    s.remember(fc::kRecycleBinPath, {5,2,1,0,0,0});
    const auto copy = decoded(encoded(s));
    auto style = copy.lookup(L"c:/work", {});
    FC_CHECK(style.column == 4 && style.view == 0 && style.group == 2 && !style.foldersFirst);
    FC_CHECK(copy.lookup(L"C:\\Images", {}).view == 2);
    FC_CHECK(copy.lookup(L"D:\\Work", {}).view == 5);
    FC_CHECK(copy.lookup(fc::kThisPcPath, {}).view == 4);
    FC_CHECK(copy.lookup(fc::kRecycleBinPath, {}).column == 2);
    s.remember(L"c:/WORK", {3,0,0,1,0,0});
    FC_CHECK(s.pages.size() == 4 && s.lookup(L"C:\\Work", {}).view == 3);
}

FC_TEST(workspaceRestoresOrderedTabs)
{
    fc::WorkspaceState s;
    const fc::Path longPath = L"C:\\Users\\\u65e5\u672c\\" + fc::Path(5000, L'x');
    s.tabs = {{longPath, 78, L"\u00e9.txt"}, {fc::kThisPcPath, 0, {}},
        {longPath, 22, L"different"}, {L"\\\\server\\share", 1, {}}, {fc::kRecycleBinPath, 2, {}}};
    s.active = 2;
    s.preview = s.maximized = 1;
    s.left = -1500; s.top = 30; s.width = 1100; s.height = 780;
    const auto copy = decoded(encoded(s));
    FC_CHECK(copy.tabs.size() == 5 && copy.active == 2 && copy.preview && copy.maximized);
    FC_CHECK(copy.left == -1500 && copy.width == 1100 && copy.height == 780);
    if (copy.tabs.size() != 5) return;
    FC_CHECK(copy.tabs[0].path == longPath && copy.tabs[0].selected == L"\u00e9.txt");
    FC_CHECK(copy.tabs[2].top == 22 && copy.tabs[2].selected == L"different");
    FC_CHECK(copy.tabs[3].path == L"\\\\server\\share");
}

FC_TEST(workspaceRejectsCorruption)
{
    fc::WorkspaceState s;
    s.tabs = {{L"C:\\test", 10, L"file"}};
    s.remember(L"C:\\test", {});
    const auto bytes = encoded(s);
    for (size_t i = 0; i < bytes.size(); ++i) {
        const auto snap = decoded(bytes.substr(0, i));
        FC_CHECK(snap.pages.empty() && snap.tabs.empty());
    }
    FC_CHECK(decoded(bytes + "junk").tabs.empty());
    s.active = 1;
    FC_CHECK(decoded(encoded(s)).tabs.empty());
    s.active = 0;
    s.pages.front().style.column = 100;
    FC_CHECK(decoded(encoded(s)).tabs.empty());
    s.pages.clear();
    s.tabs[0].path = L"relative";
    FC_CHECK(decoded(encoded(s)).tabs.empty());
}

FC_TEST(pageMemoryBound)
{
    fc::WorkspaceState s;
    for (size_t i = 0; i <= fc::WorkspaceState::maxPages; ++i)
        s.remember(L"C:\\" + std::to_wstring(i), {1,0,0,0,0,0});
    FC_CHECK(s.pages.size() == fc::WorkspaceState::maxPages);
    FC_CHECK(s.lookup(L"C:\\0", {}).view == 5);
    FC_CHECK(s.lookup(L"C:\\1", {}).view == 1);
}
