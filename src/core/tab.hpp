#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/listing.hpp"
#include "core/navigator.hpp"
#include "core/path.hpp"
#include "core/sort.hpp"

namespace fc {

struct ViewState {
    int topIndex = 0;
    std::wstring selectedName;
};

struct Tab {
    Navigator navigator;
    Listing listing;
    // Sort for ordinary folders, and a separate one for the Downloads folder (newest first, no folder preference).
    SortSpec sort{SortColumn::Name, SortDirection::Asc, true};
    SortSpec downloadsSort{SortColumn::Modified, SortDirection::Desc, false};
    std::wstring title;
    int viewMode = 5; // a ui::ViewMode value; 5 is Details
    uint64_t id = 0;
    // Where the user was in each folder. Kept per path, so Navigator stays unchanged.
    std::map<Path, ViewState> views;

    Path currentPath() const;
    void setTitleFromPath();
};

// Always holds at least one tab once the first add() has been called.
// Tab references stay valid until that tab is closed.
class TabSet {
public:
    Tab& add(Path path);              // appends, visits path, makes the new tab active
    void close(size_t index);         // ignored if out of range or only one tab remains
    void move(size_t from, size_t to);  // ignored if out of range; the active tab follows its tab
    Tab& active();                    // precondition: count() > 0
    const Tab& active() const;
    Tab& at(size_t index);            // precondition: index < count()
    void setActive(size_t index);     // ignored if out of range
    size_t activeIndex() const;
    size_t count() const;

private:
    std::vector<std::unique_ptr<Tab>> tabs_;
    size_t active_ = 0;
    uint64_t nextId_ = 1;
};

}  // namespace fc
