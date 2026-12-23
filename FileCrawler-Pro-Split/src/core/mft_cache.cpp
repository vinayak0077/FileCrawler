#include "core/mft_cache.hpp"

#ifdef _WIN32
#include <windows.h>
#endif
#include <random>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <utility>

namespace fc {
namespace {

constexpr char kMagic[6] = {'F', 'C', 'M', 'F', 'T', '1'};
constexpr uint32_t kMaxNameLength = 32768;
constexpr uint64_t kMinRecordBytes = 24;   // 8 + 8 + 4 + 4, before the name chars

template <typename T>
void put(std::ofstream& out, T value)
{
    out.write(reinterpret_cast<const char*>(&value), sizeof(T));
}

template <typename T>
bool get(std::ifstream& in, T& value)
{
    in.read(reinterpret_cast<char*>(&value), sizeof(T));
    return static_cast<bool>(in);
}

}  // namespace

Result<void> MftCache::save(const MftIndex& index, Path file, const std::atomic_bool* stop)
{
    const std::filesystem::path target(file);
    auto temp = target;
    temp += L"." + std::to_wstring(std::random_device{}()) + L".tmp";
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code ec; std::filesystem::remove(path, ec); }
    } cleanup{temp};
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    if (!out) {
        return Fail(ErrorCode::IoError, L"Cannot create the index file: " + file);
    }

    out.write(kMagic, sizeof(kMagic));
    put<uint32_t>(out, static_cast<uint32_t>(index.drive()));
    put<uint64_t>(out, static_cast<uint64_t>(index.size()));
    for (size_t i = 0; i < index.size(); ++i) {
        if (stop && stop->load()) return Fail(ErrorCode::Cancelled, L"Index save cancelled");
        const MftRecord& record = index.at(i);
        put<uint64_t>(out, record.ref);
        put<uint64_t>(out, record.parentRef);
        put<uint32_t>(out, record.attributes);
        put<uint32_t>(out, static_cast<uint32_t>(record.name.size()));
        out.write(reinterpret_cast<const char*>(record.name.data()),
                  static_cast<std::streamsize>(record.name.size() * sizeof(wchar_t)));
    }
    const auto length = out.tellp();
    out.close();
    if (length > std::streampos(512ll * 1024 * 1024) || index.size() > 5000000)
        return Fail(ErrorCode::Unsupported, L"Index exceeds the cache budget");
    if (stop && stop->load()) return Fail(ErrorCode::Cancelled, L"Index save cancelled");
    if (!out) {
        return Fail(ErrorCode::IoError, L"Writing the index file failed: " + file);
    }
#ifdef _WIN32
    if (!MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return Fail(ErrorCode::IoError, L"Cannot publish index", GetLastError());
#else
    std::error_code error;
    std::filesystem::rename(temp, target, error);
    if (error) return Fail(ErrorCode::IoError, L"Cannot publish index");
#endif
    return Ok();
}

Result<MftIndex> MftCache::load(Path file, const std::atomic_bool* cancel)
{
    std::ifstream in(std::filesystem::path(file), std::ios::binary);
    if (!in) {
        return Fail(ErrorCode::NotFound, L"Cannot open the index file: " + file);
    }
    in.seekg(0, std::ios::end);
    const uint64_t fileSize = static_cast<uint64_t>(in.tellg());
    in.seekg(0, std::ios::beg);

    char magic[sizeof(kMagic)] = {};
    in.read(magic, sizeof(magic));
    uint32_t drive = 0;
    uint64_t count = 0;
    if (!in || !std::equal(std::begin(magic), std::end(magic), std::begin(kMagic)) ||
        !get(in, drive) || !get(in, count) || drive < L'A' || drive > L'Z' ||
        fileSize > 512ull * 1024 * 1024 || count > 5000000 ||
        count > (fileSize - 18) / kMinRecordBytes) {
        return Fail(ErrorCode::InvalidArgument, L"Not a valid index file: " + file);
    }

    MftIndex index;
    index.setDrive(static_cast<wchar_t>(drive));
    index.reserve(static_cast<size_t>(count));
    for (uint64_t i = 0; i < count; ++i) {
        if (cancel && cancel->load()) return Fail(ErrorCode::Cancelled, L"Search cancelled");
        MftRecord record;
        uint32_t nameLength = 0;
        if (!get(in, record.ref) || !get(in, record.parentRef) || !get(in, record.attributes) ||
            !get(in, nameLength) || !nameLength || nameLength > kMaxNameLength) {
            return Fail(ErrorCode::InvalidArgument, L"The index file is damaged: " + file);
        }
        record.name.resize(nameLength);
        in.read(reinterpret_cast<char*>(record.name.data()),
                static_cast<std::streamsize>(nameLength * sizeof(wchar_t)));
        if (!in) {
            return Fail(ErrorCode::InvalidArgument, L"The index file is truncated: " + file);
        }
        if (std::any_of(record.name.begin(), record.name.end(), [](wchar_t c) {
                return !c || c == L'\\' || c == L'/' || c == L':';
            }) ||
            record.name == L".." || (record.name == L"." && (record.ref & 0xffffffffffffull) != 5))
            return Fail(ErrorCode::InvalidArgument, L"Invalid index component");
        index.add(std::move(record));
    }
    if (in.peek() != std::char_traits<char>::eof())
        return Fail(ErrorCode::InvalidArgument, L"Unexpected index data");
    return Ok(std::move(index));
}

}  // namespace fc
