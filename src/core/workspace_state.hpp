#pragma once
#include "core/path.hpp"
#include <algorithm>
#include <cstdint>
#include <cwctype>
#include <istream>
#include <ostream>
#include <utility>
#include <vector>

namespace fc {
struct PageStyle {
    int view = 5, column = 0, direction = 0, foldersFirst = 1, group = 0, groupDirection = 0;
    bool valid() const {
        return view >= 0 && view <= 5 && column >= 0 && column <= 4 &&
            direction >= 0 && direction <= 1 && foldersFirst >= 0 && foldersFirst <= 1 &&
            group >= 0 && group <= 4 && groupDirection >= 0 && groupDirection <= 1;
    }
};
struct SavedTab {
    Path path;
    int top = 0;
    Path selected;
};

struct WorkspaceState {
    static constexpr size_t maxPages = 2048, maxTabs = 128;
    static constexpr size_t maxPageChars = 4 * 1024 * 1024;
    static constexpr size_t maxTabChars = 2 * 32767 * maxTabs;
    struct Page { Path path; PageStyle style; bool dirty; };
    std::vector<Page> pages;
    std::vector<SavedTab> tabs;
    int active = 0, preview = 0, maximized = 0;
    int left = 0, top = 0, width = 0, height = 0;

    static Path key(Path p) {
        for (auto& c : p) {
            if (c == L'/') c = L'\\';
            else c = static_cast<wchar_t>(std::towupper(c));
        }
        while (p.size() > 3 && p.back() == L'\\') p.pop_back();
        return p;
    }

    PageStyle lookup(const Path& path, PageStyle fallback) const {
        auto id = key(path);
        for (auto i = pages.rbegin(); i != pages.rend(); ++i)
            if (i->path == id) return i->style;
        return fallback;
    }

    void remember(const Path& path, PageStyle style) {
        if (path.empty() || path.size() > 32767 || !style.valid()) return;
        auto id = key(path);
        std::erase_if(pages, [&](const Page& p) { return p.path == id; });
        size_t length = id.size();
        size_t start = pages.size();
        while (start && pages.size() - start + 1 < maxPages &&
               length + pages[start - 1].path.size() <= maxPageChars)
            length += pages[--start].path.size();
        pages.erase(pages.begin(), pages.begin() + start);
        pages.push_back({std::move(id), style, true});
    }

    // Local, versioned binary file. Never deserialize file entries or operations.
    bool write(std::ostream& out) const {
        if (pages.size() > maxPages || tabs.size() > maxTabs) return false;
        auto number = [&](int32_t n) { out.write(reinterpret_cast<const char*>(&n), sizeof(n)); };
        auto text = [&](const Path& s) {
            if (s.size() > 32767) { out.setstate(std::ios::failbit); return; }
            number(static_cast<int>(s.size()));
            out.write(reinterpret_cast<const char*>(s.data()), static_cast<std::streamsize>(s.size()*sizeof(wchar_t)));
        };
        out.write("FCWS01", 6);
        number(static_cast<int>(pages.size()));
        for (const auto& p : pages) {
            text(p.path);
            const auto& s = p.style;
            for (int v : {s.view,s.column,s.direction,s.foldersFirst,s.group,s.groupDirection}) number(v);
        }
        for (int v : {active,preview,maximized,left,top,width,height,static_cast<int>(tabs.size())}) number(v);
        for (const auto& tab : tabs) { text(tab.path); number(tab.top); text(tab.selected); }
        return out.good();
    }

    static WorkspaceState read(std::istream& in) {
        WorkspaceState data;
        char signature[7]{};
        if (!in.read(signature, 6) || std::string(signature) != "FCWS01") return {};
        auto number = [&]() -> int {
            int32_t n{};
            in.read(reinterpret_cast<char*>(&n), sizeof(n));
            return n;
        };
        size_t remaining = maxPageChars;
        auto text = [&](Path& s) {
            int n = number();
            if (!in || n < 0 || n > 32767 || static_cast<size_t>(n) > remaining) return false;
            remaining -= n;
            s.resize(n);
            return in.read(reinterpret_cast<char*>(s.data()), static_cast<std::streamsize>(s.size()*sizeof(wchar_t))) &&
                   s.find(L'\0') == Path::npos;
        };
        int count = number();
        if (count < 0 || count > static_cast<int>(maxPages)) return {};
        for (int i = 0; i < count; ++i) {
            Page page{};
            if (!text(page.path) || page.path.empty()) return {};
            page.style = {number(), number(), number(), number(), number(), number()};
            if (!in || !page.style.valid()) return {};
            data.pages.push_back(std::move(page));
        }
        remaining = maxTabChars;
        data.active = number(); data.preview = number(); data.maximized = number();
        data.left = number(); data.top = number(); data.width = number(); data.height = number();
        count = number();
        if (!in || count < 0 || count > static_cast<int>(maxTabs) || data.active < 0 ||
            data.active >= std::max(count,1) || (data.preview & ~1) || (data.maximized & ~1) ||
            data.width < 0 || data.width > 65536 || data.height < 0 || data.height > 65536 ||
            data.left < -100000 || data.left > 100000 || data.top < -100000 || data.top > 100000) return {};
        for (int i = 0; i < count; ++i) {
            SavedTab t;
            if (!text(t.path)) return {};
            const auto& s = t.path;
            const bool extended = s.starts_with(L"\\\\?\\") &&
                ((s.size() >= 7 && std::iswalpha(s[4]) && s[5] == L':' && s[6] == L'\\') ||
                 s.starts_with(L"\\\\?\\UNC\\"));
            const bool drive = s.size() >= 3 && std::iswalpha(s[0]) && s[1] == L':' &&
                               (s[2] == L'\\' || s[2] == L'/');
            const bool network = s.size() > 3 && s.starts_with(L"\\\\") && s[2] != L'.' && s[2] != L'?';
            if (!drive && !network && !extended && !isThisPc(s) && !isRecycleBin(s)) return {};
            t.top = number();
            if (t.top < 0 || !text(t.selected)) return {};
            data.tabs.push_back(std::move(t));
        }
        if (!in || in.peek() != std::char_traits<char>::eof()) return {};
        return data;
    }
};
}
