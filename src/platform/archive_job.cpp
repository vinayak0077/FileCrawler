#include "platform/archive_job.hpp"
#include "core/zip_directory.hpp"
#include "platform/conflict_files.hpp"
#include <archive.h>
#include <map>
#include <cstring>
#include <archive_entry.h>
#include <array>
#include <cstdio>
#include <string_view>
#include <ctime>
#include <filesystem>
#include <memory>
#include <vector>
#include <windows.h>
#include <fcntl.h>
#include <io.h>

namespace fc::platform {
namespace {
namespace fs = std::filesystem;
namespace policy = archive_policy;
using Buffer = std::array<char, 65536>;
struct Less {
    bool operator()(const Path& a, const Path& b) const
    {
        return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_LESS_THAN;
    }
};

[[noreturn]] void fail(Path message, DWORD code = 0)
{
    throw Fail(ErrorCode::IoError, std::move(message), code);
}
void check(OpJob& job)
{
    if (!job.proceed()) throw Fail(ErrorCode::Cancelled, L"Archive job cancelled.");
}
void require(bool ok, const wchar_t* reason)
{
    if (!ok) fail(reason);
}

// Only ordinary absolute drive/UNC paths. Reject device namespaces and ambiguous components.
fs::path absolute(Path path)
{
    std::replace(path.begin(), path.end(), L'/', L'\\');
    if (path.starts_with(L"\\\\?\\UNC\\")) path = L"\\\\" + path.substr(8);
    else if (path.starts_with(L"\\\\?\\")) path.erase(0, 4);
    const fs::path parsed(path);
    const bool drive = path.size() >= 3 && path[1] == L':' && path[2] == L'\\' &&
        ((path[0] >= L'A' && path[0] <= L'Z') || (path[0] >= L'a' && path[0] <= L'z'));
    const bool unc = path.starts_with(L"\\\\") && path.size() > 3 && path[2] != L'.' &&
                     path[2] != L'?' && path[2] != L'\\' && !parsed.relative_path().empty();
    require((drive || unc) && path.size() < 32760, L"Choose an absolute drive or network path.");
    for (const auto& part : parsed.relative_path()) {
        if (!part.empty() && names::problem(part.native())) fail(L"Invalid path component: " + part.native());
    }
    while (path.size() > 3 && path.back() == L'\\') path.pop_back();
    return fs::path(unc ? L"\\\\?\\UNC\\" + path.substr(2) : L"\\\\?\\" + path);
}

struct Close { void operator()(void* h) const { CloseHandle(h); } };
using Handle = std::unique_ptr<void, Close>;

// Hold every ancestor without write/delete sharing while using the final path.
// OPEN_REPARSE_POINT inspects the link itself. No archive entry can install a link.
class Chain {
    std::vector<Handle> held_;
public:
    Chain(const fs::path& dir, bool create)
    {
        Path raw = dir.native();
        const bool unc = raw.starts_with(L"\\\\?\\UNC\\");
        size_t end = unc ? raw.find(L'\\', raw.find(L'\\', 8) + 1) : 6;
        if (unc && raw.find(L'\\', 8) == Path::npos) fail(L"Choose a network share.");
        for (;;) {
            Path component = raw.substr(0, end);
            if (held_.empty()) component += L'\\';
            if (create && !held_.empty() && GetFileAttributesW(component.c_str()) == INVALID_FILE_ATTRIBUTES &&
                !CreateDirectoryW(component.c_str(), nullptr)) {
                DWORD err = GetLastError();
                if (err != ERROR_ALREADY_EXISTS) fail(L"Cannot create folder: " + component, err);
            }
            HANDLE h = CreateFileW(component.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ, nullptr,
                OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
            if (h == INVALID_HANDLE_VALUE) fail(L"Cannot access folder: " + component, GetLastError());
            Handle guard(h);
            FILE_ATTRIBUTE_TAG_INFO info{};
            if (!GetFileInformationByHandleEx(h, FileAttributeTagInfo, &info, sizeof(info)) ||
                !(info.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) || (info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                fail(L"Expected an ordinary folder, without links: " + component);
            held_.push_back(std::move(guard));
            if (end == Path::npos || end + 1 >= raw.size()) break;
            end = raw.find(L'\\', end + 1);
        }
    }
};

class File {
    Handle handle_;
    int fd_ = -1;
    bool partial_ = false;
public:
    File(const fs::path& path, bool output)
    {
        HANDLE h = CreateFileW(path.c_str(), output ? GENERIC_WRITE | DELETE : GENERIC_READ,
            output ? 0 : FILE_SHARE_READ, nullptr, output ? CREATE_NEW : OPEN_EXISTING,
            FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            const DWORD code = GetLastError();
            fail((output ? L"Cannot create file without overwriting: " : L"Cannot open: ") + path.native(), code);
        }
        handle_.reset(h);
        partial_ = output;
        FILE_ATTRIBUTE_TAG_INFO info{};
        if (!GetFileInformationByHandleEx(h, FileAttributeTagInfo, &info, sizeof(info)) ||
            (info.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
            discard();
            fail(L"Unsupported file or link: " + path.native());
        }
    }
    void discard()
    {
        if (partial_) {
            FILE_DISPOSITION_INFO disposition{TRUE};
            SetFileInformationByHandle(handle_.get(), FileDispositionInfo, &disposition, sizeof(disposition));
        }
    }
    ~File()
    {
        discard();
        if (fd_ >= 0) _close(fd_);
    }
    int descriptor()
    {
        HANDLE copy{};
        if (!DuplicateHandle(GetCurrentProcess(), handle_.get(), GetCurrentProcess(), &copy,
                             0, FALSE, DUPLICATE_SAME_ACCESS)) fail(L"Cannot open ZIP stream.", GetLastError());
        fd_ = _open_osfhandle(reinterpret_cast<intptr_t>(copy), _O_BINARY | (partial_ ? _O_WRONLY : _O_RDONLY));
        if (fd_ < 0) { CloseHandle(copy); fail(L"Cannot open ZIP descriptor."); }
        return fd_;
    }
    HANDLE get() const { return handle_.get(); }
    uint64_t size() const
    {
        LARGE_INTEGER n{};
        if (!GetFileSizeEx(get(), &n)) fail(L"Cannot read file size.", GetLastError());
        return n.QuadPart;
    }
    void publish(const fs::path& target, const conflicts::Snapshot& expected, OpJob& job)
    {
        // Keep the staging file exclusively open through the same-directory rename.
        // If any step fails the destructor removes only the incomplete staging file.
        if (!FlushFileBuffers(get())) fail(L"Cannot finish the replacement.", GetLastError());
        const auto bytes = target.native().size() * sizeof(wchar_t);
        const auto capacity = sizeof(FILE_RENAME_INFO) + bytes;
        auto storage = std::make_unique<unsigned char[]>(capacity);
        auto* rename = reinterpret_cast<FILE_RENAME_INFO*>(storage.get());
        rename->ReplaceIfExists = TRUE;
        rename->RootDirectory = nullptr;
        rename->FileNameLength = static_cast<DWORD>(bytes);
        std::memcpy(rename->FileName, target.c_str(), bytes);
        check(job);
        if (!conflicts::unchanged(target.native(), expected))
            fail(L"The existing file changed. Review it again: " + target.filename().native());
        if (!SetFileInformationByHandle(get(), FileRenameInfo, rename, static_cast<DWORD>(capacity)))
            fail(L"Cannot replace " + target.filename().native(), GetLastError());
        partial_ = false;
    }
    void commit()
    {
        if (!FlushFileBuffers(get())) fail(L"Cannot finish writing the file.", GetLastError());
        partial_ = false;
    }
};

struct Member { Path name; fs::path source; uint64_t size; bool directory; };

void pack(const FileOp& op, OpJob& job)
{
    check(job);
    const auto dest = absolute(op.destination);
    Chain parent(dest.parent_path(), false);
    policy::Limits<Less> limits;
    std::vector<Member> entries;
    size_t pathChars = 0;
    auto add = [&](const fs::path& path, const Path& relative) {
        check(job);
        const DWORD attrs = GetFileAttributesW(path.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES) fail(L"Cannot read " + relative, GetLastError());
        require(!(attrs & FILE_ATTRIBUTE_REPARSE_POINT), L"ZIP creation does not follow links or junctions.");
        const bool dir = (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
        pathChars += path.native().size();
        require(pathChars <= 8 * 1024 * 1024, L"Too many long paths in one archive.");
        const auto name = policy::normalize(relative, dir);
        const auto size = dir ? 0 : fs::file_size(path);
        require(limits.add(name, size), L"Duplicate, invalid or excessive ZIP input.");
        entries.push_back({name, path, size, dir});
        return dir;
    };
    for (const auto& src : op.sources) {
        const auto root = absolute(src);
        Chain sourceParent(root.parent_path(), false);
        if (add(root, root.filename().native())) {
            for (const auto& e : fs::recursive_directory_iterator(root)) {
                add(e.path(), e.path().lexically_relative(root.parent_path()).native());
            }
        }
    }
    require(!entries.empty(), L"Select at least one item.");
    check(job);
    File output(dest, true);
    auto destroy = [](archive* handle) {
        archive_write_fail(handle); // never pad a cancelled multi-gigabyte entry
        archive_write_free(handle);
    };
    std::unique_ptr<archive, decltype(destroy)> writer(archive_write_new(), destroy);
    auto* w = writer.get();
    const auto level = std::to_string(op.compression);
    require(w && archive_write_set_format_zip(w) == ARCHIVE_OK &&
        archive_write_set_format_option(w, "zip", "hdrcharset", "UTF-8") == ARCHIVE_OK &&
        archive_write_set_format_option(w, "zip", "compression-level", level.c_str()) == ARCHIVE_OK &&
        archive_write_set_bytes_in_last_block(w, 1) == ARCHIVE_OK &&
        archive_write_open_fd(w, output.descriptor()) == ARCHIVE_OK, L"Cannot initialize ZIP compression.");
    Buffer buffer;
    uint64_t done = 0;
    for (auto& part : entries) {
        check(job);
        job.item(part.name);
        std::unique_ptr<archive_entry, decltype(&archive_entry_free)> entry(archive_entry_new(), archive_entry_free);
        require(entry != nullptr, L"Cannot allocate a ZIP entry.");
        if (part.directory) part.name += L'/';
        archive_entry_copy_pathname_w(entry.get(), part.name.c_str());
        archive_entry_set_filetype(entry.get(), part.directory ? AE_IFDIR : AE_IFREG);
        archive_entry_set_perm(entry.get(), part.directory ? 0755 : 0644);
        archive_entry_set_size(entry.get(), part.size);
        WIN32_FILE_ATTRIBUTE_DATA metadata{};
        if (GetFileAttributesExW(part.source.c_str(), GetFileExInfoStandard, &metadata)) {
            const uint64_t ticks = (uint64_t(metadata.ftLastWriteTime.dwHighDateTime) << 32) |
                                   metadata.ftLastWriteTime.dwLowDateTime;
            if (ticks >= 116444736000000000ULL)
                archive_entry_set_mtime(entry.get(), static_cast<time_t>(ticks / 10000000 - 11644473600ULL), 0);
        }
        require(archive_write_header(w, entry.get()) == ARCHIVE_OK, L"Cannot write ZIP header.");
        if (!part.directory) {
            Chain sourceParent(part.source.parent_path(), false);
            File input(part.source, false);
            require(input.size() == part.size, L"An input file changed. Try again.");
            uint64_t remaining = part.size;
            while (remaining) {
                check(job);
                DWORD count{};
                if (!ReadFile(input.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &count, nullptr))
                    fail(L"Cannot read " + part.name, GetLastError());
                require(count && count <= remaining && archive_write_data(w, buffer.data(), count) == count,
                        L"Could not write ZIP data. Check free space.");
                remaining -= count;
                job.advance(done += count, limits.bytes);
            }
        }
        require(archive_write_finish_entry(w) == ARCHIVE_OK, L"Could not finish a ZIP entry.");
    }
    check(job);
    require(archive_write_close(w) == ARCHIVE_OK, L"Could not finish the ZIP.");
    archive_write_free(writer.release());
    check(job);
    output.commit();
    job.created = op.destination;
}

uint64_t archiveTime(archive_entry* entry)
{
    if (!archive_entry_mtime_is_set(entry)) return 0;
    const auto seconds = archive_entry_mtime(entry);
    if (seconds < 0 || seconds > 253402300799LL) return 0;
    return (static_cast<uint64_t>(seconds) + 11644473600ULL) * 10000000;
}

fs::path alternate(const fs::path& path, const Path& name, const std::set<Path, Less>& reserved, OpJob& job)
{
    const auto prefix = name.substr(0, name.find_last_of(L'/') + 1);
    for (size_t n = 2; ; ++n) {
        check(job);
        const auto leaf = names::numbered(path.filename().native(), false, n);
        require(!names::problem(leaf), L"The numbered name is too long.");
        const auto relative = prefix + leaf;
        if (reserved.contains(relative)) continue;
        const Path folder = relative + L"/";
        auto child = reserved.lower_bound(folder);
        if (child != reserved.end() && child->size() >= folder.size() &&
            CompareStringOrdinal(child->data(), static_cast<int>(folder.size()), folder.c_str(), -1, TRUE) == CSTR_EQUAL)
            continue;
        auto candidate = path.parent_path() / leaf;
        require(candidate.native().size() < 32760, L"The numbered path is too long.");
        if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES) continue;
        const auto code = GetLastError();
        if (code == ERROR_FILE_NOT_FOUND) return candidate;
        fail(L"Cannot check " + relative, code);
    }
}

void unpack(const FileOp& op, OpJob& job)
{
    check(job);
    const auto source = absolute(op.sources.at(0)), dest = absolute(op.destination);
    Chain inputParent(source.parent_path(), false);
    File input(source, false);
    const auto length = input.size();
    require(length && length <= policy::maxTotal + policy::GiB, L"Empty or oversized archive.");
    require(policy::directory(length, [&](uint64_t offset, auto& data) {
        LARGE_INTEGER at{};
        at.QuadPart = static_cast<LONGLONG>(offset);
        DWORD got{};
        return SetFilePointerEx(input.get(), at, nullptr, FILE_BEGIN) &&
            ReadFile(input.get(), data.data(), static_cast<DWORD>(data.size()), &got, nullptr) && got == data.size();
    }), L"Unsafe, corrupt or unsupported ZIP directory. Use a single unencrypted ZIP with Store or Deflate.");
    const int fd = input.descriptor();
    Buffer buffer;
    uint64_t done = 0, total = 0;
    auto rows = std::make_shared<ConflictFiles>();
    struct Match { size_t row; conflicts::Snapshot snapshot; };
    std::map<Path, Match, Less> matches;
    std::set<Path, Less> reserved;
    Decision action = Decision::Cancel;
    // First pass checks every member before creating anything. The descriptor stays
    // open without write/delete sharing until the second pass has verified each CRC.
    for (bool write : {false, true}) {
        check(job);
        require(_lseeki64(fd, 0, SEEK_SET) == 0, L"Cannot seek in ZIP.");
        std::unique_ptr<archive, decltype(&archive_read_free)> reader(archive_read_new(), archive_read_free);
        auto* r = reader.get();
        require(r && archive_read_support_format_zip_seekable(r) == ARCHIVE_OK &&
                archive_read_open_fd(r, fd, buffer.size()) == ARCHIVE_OK, L"Invalid or unsupported ZIP.");
        policy::Limits<Less> limits;
        archive_entry* e{};
        int rc;
        while ((rc = archive_read_next_header(r, &e)) == ARCHIVE_OK) {
            check(job);
            const bool dir = archive_entry_filetype(e) == AE_IFDIR;
            require((dir || archive_entry_filetype(e) == AE_IFREG) && !archive_entry_symlink_w(e) &&
                !archive_entry_hardlink_w(e) && !archive_entry_is_encrypted(e) &&
                archive_entry_size_is_set(e) && archive_entry_size(e) >= 0,
                L"Encrypted, linked or unsupported ZIP entry.");
            const auto* raw = archive_entry_pathname_w(e);
            const Path name = policy::normalize(raw ? raw : L"", dir);
            const auto size = static_cast<uint64_t>(archive_entry_size(e));
            require((!dir || !size) && limits.add(name, size) && limits.bytes <= length * 1000 + policy::GiB,
                    L"Unsafe path, duplicate name or ZIP expansion limit exceeded.");
            auto path = dest / fs::path(name).make_preferred();
            require(path.native().size() < 32760, L"Extracted path is too long.");
            if (!write) {
                const DWORD attrs = GetFileAttributesW(path.c_str());
                if (attrs == INVALID_FILE_ATTRIBUTES) {
                    const DWORD code = GetLastError();
                    if (code != ERROR_FILE_NOT_FOUND && code != ERROR_PATH_NOT_FOUND)
                        fail(L"Cannot inspect " + name, code);
                } else {
                    if ((attrs & FILE_ATTRIBUTE_REPARSE_POINT) || dir != bool(attrs & FILE_ATTRIBUTE_DIRECTORY))
                        fail(L"A link or incompatible file type blocks extraction: " + name);
                    if (!dir) {
                        Chain parents(path.parent_path(), false);
                        conflicts::Snapshot info;
                        if (!conflicts::snapshot(path.native(), info)) fail(L"Cannot inspect " + name);
                        matches.emplace(name, Match{rows->size(), info});
                        rows->push_back({name, size, info.size, archiveTime(e), info.modified});
                    }
                }
                require(archive_read_data_skip(r) == ARCHIVE_OK, L"Invalid ZIP entry.");
                continue;
            }
            job.item(name);
            const auto found = matches.find(name);
            const auto decision = found == matches.end() ? Decision::Cancel :
                fileDecision(action, rows->at(found->second.row));
            if (found != matches.end() && decision == Decision::Cancel)
                throw Fail(ErrorCode::Cancelled, L"Extraction cancelled.");
            if (decision == Decision::Skip) {
                require(archive_read_data_skip(r) == ARCHIVE_OK, L"Invalid ZIP entry.");
                ++job.skipped;
                job.advance(done += size, total);
                continue;
            }
            Chain locked(dir ? path : path.parent_path(), true);
            if (dir) continue;
            if (decision == Decision::Both) path = alternate(path, name, reserved, job);
            const bool replace = decision == Decision::Replace;
            fs::path outputPath = path;
            if (replace) {
                LARGE_INTEGER stamp{};
                QueryPerformanceCounter(&stamp);
                outputPath = path.parent_path() / (L".fc-" + std::to_wstring(GetCurrentProcessId()) +
                    L"-" + std::to_wstring(stamp.QuadPart) + L".tmp");
                require(outputPath.native().size() < 32760, L"The replacement path is too long.");
            }
            File output(outputPath, true);
            uint64_t bytes = 0;
            for (;;) {
                check(job);
                const auto n = archive_read_data(r, buffer.data(), buffer.size());
                if (!n) break;
                require(n > 0 && static_cast<uint64_t>(n) <= size - bytes, L"Damaged or unsupported ZIP data.");
                DWORD written{};
                if (!WriteFile(output.get(), buffer.data(), static_cast<DWORD>(n), &written, nullptr) ||
                    written != static_cast<DWORD>(n)) fail(L"Cannot write " + name, GetLastError());
                bytes += n;
                job.advance(done += n, total);
            }
            require(bytes == size, L"Truncated ZIP entry.");
            check(job);
            if (const auto ticks = archiveTime(e)) {
                FILETIME ft{static_cast<DWORD>(ticks), static_cast<DWORD>(ticks >> 32)};
                SetFileTime(output.get(), nullptr, nullptr, &ft);
            }
            if (replace) output.publish(path, found->second.snapshot, job);
            else output.commit();
            ++job.completed;
        }
        require(rc == ARCHIVE_EOF && archive_read_close(r) == ARCHIVE_OK, L"Invalid or corrupt ZIP.");
        total = limits.bytes;
        if (!write && !rows->empty()) {
            check(job);
            action = job.askFiles(op.destination, rows);
            if (action == Decision::Cancel || action == Decision::Merge)
                throw Fail(ErrorCode::Cancelled, L"Extraction cancelled.");
            if (action == Decision::Both) reserved = std::move(limits.seen);
        }
    }
    check(job);
    Chain root(dest, true);
    job.created = op.destination;
}
} // namespace

Result<void> runArchive(const FileOp& op, OpJob& job)
{
    try {
        if (op.kind == FileOpKind::Zip) pack(op, job);
        else unpack(op, job);
        job.percent = 100;
        return Ok();
    } catch (const Error& error) {
        return error;
    } catch (const fs::filesystem_error& error) {
        return Fail(ErrorCode::IoError, L"Cannot read archive inputs.", error.code().value());
    } catch (...) {
        return Fail(ErrorCode::IoError, L"Cannot process the archive.");
    }
}
} // namespace fc::platform
