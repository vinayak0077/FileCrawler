#include "core/navigator.hpp"

#include <utility>

namespace fc {

namespace {

bool isSeparator(wchar_t c)
{
    return c == L'\\' || c == L'/';
}

bool isDrive(const Path& path)
{
    return path.size() == 2 && path[1] == L':';
}

} // namespace

void Navigator::visit(Path path)
{
    if (!history_.empty()) {
        if (history_[index_] == path) {
            return;
        }
        history_.resize(index_ + 1);
    }
    history_.push_back(std::move(path));
    index_ = history_.size() - 1;
}

bool Navigator::canBack() const
{
    return index_ > 0;
}

bool Navigator::canForward() const
{
    return index_ + 1 < history_.size();
}

Path Navigator::back()
{
    if (canBack()) {
        --index_;
    }
    return current();
}

Path Navigator::forward()
{
    if (canForward()) {
        ++index_;
    }
    return current();
}

Path Navigator::current() const
{
    return history_.empty() ? Path() : history_[index_];
}

std::optional<Path> Navigator::parent(const Path& path)
{
    Path trimmed = path;
    while (trimmed.size() > 1 && isSeparator(trimmed.back())) {
        trimmed.pop_back();
    }
    if (isDrive(trimmed)) {
        return std::nullopt;
    }

    // \\server\share is the root of a UNC path.
    if (trimmed.size() > 2 && isSeparator(trimmed[0]) && isSeparator(trimmed[1])) {
        const size_t server = trimmed.find_first_of(L"\\/", 2);
        if (server == Path::npos || trimmed.find_first_of(L"\\/", server + 1) == Path::npos) {
            return std::nullopt;
        }
    }

    const size_t separator = trimmed.find_last_of(L"\\/");
    if (separator == Path::npos || separator == 0) {
        return std::nullopt;
    }
    Path result = trimmed.substr(0, separator);
    if (isDrive(result)) {
        result += L'\\';
    }
    return result;
}

} // namespace fc
