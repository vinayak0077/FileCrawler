#include "core/tab.hpp"

#include <algorithm>
#include <utility>

namespace fc {

namespace {

bool isSeparator(wchar_t c) {
    return c == L'\\' || c == L'/';
}

}  // namespace

Path Tab::currentPath() const {
    return navigator.current();
}

void Tab::setTitleFromPath() {
    const Path p = currentPath();

    size_t end = p.size();
    while (end > 0 && isSeparator(p[end - 1])) {
        --end;
    }
    if (end == 0) {
        title = p;
        return;
    }

    const size_t sep = p.find_last_of(L"\\/", end - 1);
    const size_t start = (sep == Path::npos) ? 0 : sep + 1;

    std::wstring segment = p.substr(start, end - start);
    if (segment.size() == 2 && segment[1] == L':') {
        segment += L'\\';   // drive root: "C:" -> "C:\"
    }
    title = std::move(segment);
}

Tab& TabSet::add(Path path) {
    auto tab = std::make_unique<Tab>();
    tab->id = nextId_++;
    tab->listing.folder = path;
    tab->navigator.visit(std::move(path));
    tab->setTitleFromPath();

    tabs_.push_back(std::move(tab));
    active_ = tabs_.size() - 1;
    return *tabs_.back();
}

void TabSet::close(size_t index) {
    if (index >= tabs_.size() || tabs_.size() <= 1) {
        return;
    }
    tabs_.erase(tabs_.begin() + static_cast<std::ptrdiff_t>(index));

    if (index < active_) {
        --active_;
    } else if (active_ >= tabs_.size()) {
        active_ = tabs_.size() - 1;
    }
}

void TabSet::move(size_t from, size_t to) {
    if (from >= tabs_.size() || to >= tabs_.size() || from == to) {
        return;
    }
    const auto at = [this](size_t i) { return tabs_.begin() + static_cast<std::ptrdiff_t>(i); };
    if (from < to) {
        std::rotate(at(from), at(from + 1), at(to + 1));
    } else {
        std::rotate(at(to), at(from), at(from + 1));
    }
    // The active tab stays the same tab.
    if (active_ == from) {
        active_ = to;
    } else if (from < active_ && active_ <= to) {
        --active_;
    } else if (to <= active_ && active_ < from) {
        ++active_;
    }
}

Tab& TabSet::active() {
    return *tabs_[active_];
}

const Tab& TabSet::active() const {
    return *tabs_[active_];
}

Tab& TabSet::at(size_t index) {
    return *tabs_[index];
}

void TabSet::setActive(size_t index) {
    if (index < tabs_.size()) {
        active_ = index;
    }
}

size_t TabSet::activeIndex() const {
    return active_;
}

size_t TabSet::count() const {
    return tabs_.size();
}

}  // namespace fc
