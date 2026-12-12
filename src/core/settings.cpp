#include "core/settings.hpp"

#include <fstream>
#include <iterator>

#include "platform/utf8.hpp"

namespace fc {

namespace {

constexpr wchar_t kWhitespace[] = L" \t\r\n";

std::wstring trim(const std::wstring& text) {
    const size_t first = text.find_first_not_of(kWhitespace);
    if (first == std::wstring::npos) return {};
    const size_t last = text.find_last_not_of(kWhitespace);
    return text.substr(first, last - first + 1);
}

}  // namespace

std::wstring Settings::get(const std::wstring& key, const std::wstring& defaultValue) const {
    const auto it = values_.find(key);
    return it == values_.end() ? defaultValue : it->second;
}

void Settings::set(const std::wstring& key, const std::wstring& value) {
    values_[key] = value;
}

Result<Settings> Settings::load(Path file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return Fail(ErrorCode::NotFound, L"Cannot open settings file: " + file);

    const std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (in.bad()) return Fail(ErrorCode::IoError, L"Cannot read settings file: " + file);

    std::wstring text = platform::Utf8::fromUtf8(raw);
    if (!text.empty() && text.front() == 0xFEFF) text.erase(0, 1);

    Settings settings;
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t end = text.find(L'\n', pos);
        if (end == std::wstring::npos) end = text.size();
        const std::wstring line = trim(text.substr(pos, end - pos));
        pos = end + 1;

        if (line.empty() || line.front() == L'#') continue;
        const size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        const std::wstring key = trim(line.substr(0, eq));
        if (key.empty()) continue;
        settings.values_[key] = trim(line.substr(eq + 1));
    }
    return Ok(std::move(settings));
}

Result<void> Settings::save(Path file) const {
    std::wstring text;
    for (const auto& [key, value] : values_) {
        text += key;
        text += L'=';
        text += value;
        text += L"\r\n";
    }
    const std::string bytes = platform::Utf8::toUtf8(text);

    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (!out) return Fail(ErrorCode::IoError, L"Cannot write settings file: " + file);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!out) return Fail(ErrorCode::IoError, L"Failed writing settings file: " + file);
    return Ok();
}

}  // namespace fc
