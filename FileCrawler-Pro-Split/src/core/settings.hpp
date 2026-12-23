#pragma once

#include <map>
#include <string>

#include "core/path.hpp"
#include "core/result.hpp"

namespace fc {

class Settings {
public:
    std::wstring get(const std::wstring& key, const std::wstring& defaultValue = L"") const;
    void set(const std::wstring& key, const std::wstring& value);

    static Result<Settings> load(Path file);
    Result<void> save(Path file) const;

private:
    std::map<std::wstring, std::wstring> values_;
};

}  // namespace fc
