#include "ui/file_list.hpp"

#include <shellapi.h>
#include <uxtheme.h>
#include <windowsx.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cassert>
#include <cwchar>
#include <cwctype>
#include <iterator>
#include <string>
#include <unordered_set>
#include <utility>

#include "core/log.hpp"
#include "core/item_name.hpp"
#include "ui/icon_pack.hpp"
#include <vector>
#include "platform/drag_source.hpp"
#include "platform/image_size.hpp"

#pragma comment(lib, "uxtheme.lib")

#ifdef _MSC_VER
#pragma comment(lib, "msimg32.lib")
#endif

namespace fc::ui {

namespace {

struct ColumnInfo {
    const wchar_t* title;
    int width;
    int format;
};

constexpr ColumnInfo kColumns[] = {
    {L"Name", 300, LVCFMT_LEFT},
    {L"Size", 90, LVCFMT_RIGHT},
    {L"Modified", 150, LVCFMT_LEFT},
    {L"Type", 100, LVCFMT_LEFT},
    {L"Created", 150, LVCFMT_LEFT},
    {L"Dimensions", 110, LVCFMT_LEFT},
};
constexpr int kColumnCount = static_cast<int>(std::size(kColumns));
// A column id is its index in kColumns (and its SortColumn value, where it has one); the header shows kOrder.
constexpr int kDimensionsColumn = 5;
constexpr int kOrder[] = {0, 1, 2, 4, 3, 5};
constexpr size_t kDimsCacheMax = 1024;

// A This PC row with real numbers behind it (not a disc, not a drive we skipped).
bool hasSpace(const FileEntry& entry)
{
    return entry.driveType != 0 && entry.driveType != DRIVE_CDROM && entry.size > 0;
}

const wchar_t* columnTitle(int column, const Path& folder)
{
    if (isRecycleBin(folder) && column == 2) return L"Date deleted";
    if (isRecycleBin(folder) && column == 3) return L"Original location";
    if (isThisPc(folder) && column == 2) return L"Free space";
    return kColumns[column].title;
}

// Image list slots: a transparent one (a thumbnail is drawn over it), then two placeholders.
constexpr int kImageBlank = 0;
constexpr int kImageFolder = 1;
constexpr int kImageFile = 2; // any type not listed below

// One bitmap per distinct design. Matching rules can share any slot.
constexpr const wchar_t* kArtwork[] = {
    nullptr, L"folder_a", L"file", L"code", L"database", L"pdf",
    L"document", L"image", L"audio", L"video", L"archive"
};

constexpr int artworkSlot(std::wstring_view name)
{
    for (int i = kImageFile; i < static_cast<int>(std::size(kArtwork)); ++i) {
        if (name == kArtwork[i]) return i;
    }
    return -1;
}

// Each list holds extensions or whole file names, lower case, with a space on both sides.
struct TypeIcon {
    int slot;
    const wchar_t* matches;
};

constexpr TypeIcon kTypeIcons[] = {
    {artworkSlot(L"code"), L" py pyw pyi "},
    {artworkSlot(L"code"), L" c h "},
    {artworkSlot(L"code"), L" cpp cc cxx hpp hh hxx ixx inl "},
    {artworkSlot(L"code"), L" cs "},
    {artworkSlot(L"code"), L" java jar class "},
    {artworkSlot(L"code"), L" js mjs cjs "},
    {artworkSlot(L"code"), L" ts mts cts "},
    {artworkSlot(L"code"), L" html htm xhtml "},
    {artworkSlot(L"code"), L" css scss sass less "},
    {artworkSlot(L"code"), L" jsx tsx "},
    {artworkSlot(L"code"), L" php "},
    {artworkSlot(L"code"), L" rs "},
    {artworkSlot(L"code"), L" go "},
    {artworkSlot(L"code"), L" rb gemfile "},
    {artworkSlot(L"code"), L" swift "},
    {artworkSlot(L"code"), L" kt kts "},
    {artworkSlot(L"code"), L" dart "},
    {artworkSlot(L"code"), L" lua "},
    {artworkSlot(L"code"), L" r rmd "},
    {artworkSlot(L"code"), L" sh bash zsh bat cmd "},
    {artworkSlot(L"code"), L" ps1 psm1 psd1 "},
    {artworkSlot(L"database"), L" sql "},
    {artworkSlot(L"code"), L" ipynb "},
    {artworkSlot(L"code"), L" json jsonc "},
    {artworkSlot(L"code"), L" env "},
    {artworkSlot(L"code"), L" gitignore gitattributes gitmodules .git "},
    {artworkSlot(L"code"), L" dockerfile dockerignore docker-compose.yml compose.yaml "},
    {artworkSlot(L"code"), L" makefile cmakelists.txt cmake mk ninja gradle sln vcxproj "},
    {artworkSlot(L"pdf"), L" pdf "},
    {artworkSlot(L"document"), L" doc docx odt rtf "},
    {artworkSlot(L"document"), L" xls xlsx xlsm ods csv tsv "},
    {artworkSlot(L"document"), L" ppt pptx odp "},
    {artworkSlot(L"document"), L" txt log "},
    {artworkSlot(L"document"), L" md markdown "},
    {artworkSlot(L"image"), L" png jpg jpeg gif bmp tif tiff webp ico heic "},
    {artworkSlot(L"image"), L" svg "},
    {artworkSlot(L"audio"), L" mp3 wav flac aac ogg m4a wma "},
    {artworkSlot(L"video"), L" mp4 mkv avi mov wmv webm flv "},
    {artworkSlot(L"archive"), L" zip rar 7z tar gz bz2 xz iso cab "},
    {artworkSlot(L"file"), L" exe msi "},
    {artworkSlot(L"file"), L" dll lib so "},
    {artworkSlot(L"database"), L" db sqlite sqlite3 mdb accdb "},
    {artworkSlot(L"file"), L" ttf otf woff woff2 fon "},
};

static_assert([] {
    for (const auto& type : kTypeIcons) {
        if (type.slot < kImageFile) return false;
    }
    return true;
}());

// Whole name first (Dockerfile, CMakeLists.txt, .git), then the extension.
int typeImage(const FileEntry& entry)
{
    std::wstring name = entry.name;
    for (wchar_t& c : name) {
        c = static_cast<wchar_t>(std::towlower(c));
    }
    const size_t dot = name.find_last_of(L'.');
    const std::wstring whole = L" " + name + L" ";
    const std::wstring ext = dot == std::wstring::npos ? std::wstring() : L" " + name.substr(dot + 1) + L" ";
    for (const std::wstring* key : {&whole, &ext}) {
        if (key->empty() || (entry.isDirectory && name != L".git")) {
            continue;
        }
        for (size_t i = 0; i < std::size(kTypeIcons); ++i) {
            if (std::wstring_view(kTypeIcons[i].matches).find(*key) != std::wstring_view::npos) {
                return kTypeIcons[i].slot;
            }
        }
    }
    return entry.isDirectory ? kImageFolder : kImageFile;
}
// Name of the icon file for an image list index from typeImage().
const wchar_t* packName(int image)
{
    return kArtwork[image];
}

// Composites an icon into dest (premultiplied ARGB, side x side) at (x0, y0). DrawIconEx does not write
// alpha into a DIB, so the icon is drawn on black and on white and alpha is recovered from the
// difference. That works for any icon format.
void blendIcon(uint32_t* dest, int side, HICON icon, int px, int x0, int y0)
{
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = px;
    info.bmiHeader.biHeight = -px;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    HDC dc = CreateCompatibleDC(nullptr);
    void* blackBits = nullptr;
    void* whiteBits = nullptr;
    HBITMAP black = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &blackBits, nullptr, 0);
    HBITMAP white = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &whiteBits, nullptr, 0);
    if (black != nullptr && white != nullptr) {
        const size_t pixels = static_cast<size_t>(px) * static_cast<size_t>(px);
        std::memset(whiteBits, 0xFF, pixels * 4);
        HGDIOBJ old = SelectObject(dc, black);
        DrawIconEx(dc, 0, 0, icon, px, px, 0, nullptr, DI_NORMAL);
        SelectObject(dc, white);
        DrawIconEx(dc, 0, 0, icon, px, px, 0, nullptr, DI_NORMAL);
        SelectObject(dc, old);
        const auto* onBlack = static_cast<const uint32_t*>(blackBits);
        const auto* onWhite = static_cast<const uint32_t*>(whiteBits);
        for (int y = 0; y < px; ++y) {
            for (int x = 0; x < px; ++x) {
                const size_t i = static_cast<size_t>(y) * static_cast<size_t>(px) + static_cast<size_t>(x);
                const int dx = x0 + x;
                const int dy = y0 + y;
                if (dx >= side || dy >= side) {
                    continue;
                }
                int gap = 255; // white minus black, smallest over B, G, R: 255 - alpha
                for (int shift = 0; shift <= 16; shift += 8) {
                    gap = std::min(gap, static_cast<int>((onWhite[i] >> shift) & 255u) -
                                            static_cast<int>((onBlack[i] >> shift) & 255u));
                }
                const uint32_t a = static_cast<uint32_t>(std::clamp(255 - gap, 0, 255));
                if (a == 0) {
                    continue;
                }
                uint32_t& d = dest[static_cast<size_t>(dy) * static_cast<size_t>(side) + static_cast<size_t>(dx)];
                uint32_t out = 0;
                for (int shift = 0; shift <= 24; shift += 8) { // the black render is already premultiplied
                    const uint32_t s = shift == 24 ? a : (onBlack[i] >> shift) & 255u;
                    out |= std::min(255u, s + ((d >> shift) & 255u) * (255u - a) / 255u) << shift;
                }
                d = out;
            }
        }
    }
    if (black != nullptr) DeleteObject(black);
    if (white != nullptr) DeleteObject(white);
    DeleteDC(dc);
}

constexpr int kMaxThumbRequests = 256;
constexpr UINT_PTR kRenameTimer = 0xF11;

// Icon size at 96 DPI, in ViewMode order (Details has its own list).
constexpr int kViewIconSize[] = {128, 96, 48, 20, 20};

std::wstring formatSize(uint64_t size)
{
    constexpr uint64_t kKb = 1024;
    constexpr uint64_t kMb = kKb * 1024;
    constexpr uint64_t kGb = kMb * 1024;
    wchar_t buffer[32] = {};
    if (size < kMb) {
        swprintf_s(buffer, L"%llu KB", (size + kKb - 1) / kKb);
    } else if (size < kGb) {
        swprintf_s(buffer, L"%.1f MB", static_cast<double>(size) / static_cast<double>(kMb));
    } else {
        swprintf_s(buffer, L"%.1f GB", static_cast<double>(size) / static_cast<double>(kGb));
    }
    return buffer;
}

std::wstring formatDate(uint64_t ticks)
{
    const FILETIME fileTime{static_cast<DWORD>(ticks & 0xFFFFFFFFu), static_cast<DWORD>(ticks >> 32)};
    SYSTEMTIME utc{};
    SYSTEMTIME local{};
    if (ticks == 0 || !FileTimeToSystemTime(&fileTime, &utc) ||
        !SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local)) {
        return {};
    }
    wchar_t buffer[32] = {};
    swprintf_s(buffer, L"%04d-%02d-%02d %02d:%02d", local.wYear, local.wMonth, local.wDay,
               local.wHour, local.wMinute);
    return buffer;
}

std::wstring typeOf(const FileEntry& entry)
{
    if ((entry.attributes & FILE_ATTRIBUTE_VIRTUAL) != 0) { // Recycle Bin: the Type column shows the original folder
        const size_t slash = entry.path.find_last_of(L'\\');
        std::wstring origin = entry.path.substr(0, slash == std::wstring::npos ? 0 : slash);
        return origin.size() == 2 ? origin + L'\\' : origin;
    }
    if (entry.isDirectory) {
        return L"File folder";
    }
    const size_t dot = entry.name.find_last_of(L'.');
    if (dot == std::wstring::npos || dot == 0 || dot + 1 == entry.name.size()) {
        return L"File";
    }
    std::wstring type = entry.name.substr(dot + 1);
    for (wchar_t& c : type) {
        c = static_cast<wchar_t>(std::towupper(c));
    }
    return type + L" File";
}

constexpr uint64_t kTicksPerDay = 864000000000ULL;

// Days since 1601-01-01 (a Monday) for a local time.
int dayNumber(const SYSTEMTIME& local)
{
    FILETIME time{};
    if (!SystemTimeToFileTime(&local, &time)) {
        return 0;
    }
    const uint64_t ticks = (static_cast<uint64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
    return static_cast<int>(ticks / kTicksPerDay);
}

struct Today {
    SYSTEMTIME local{};
    int day = 0;
    int weekStart = 0;
};

Today readToday()
{
    Today today;
    GetLocalTime(&today.local);
    today.day = dayNumber(today.local);
    DWORD first = 0; // 0 = Monday
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IFIRSTDAYOFWEEK | LOCALE_RETURN_NUMBER,
                    reinterpret_cast<LPWSTR>(&first), sizeof(first) / sizeof(wchar_t));
    today.weekStart = today.day - (today.day % 7 - static_cast<int>(first) + 7) % 7;
    return today;
}

// Groups are ordered by rank, then by label.
struct GroupKey {
    int rank = 0;
    std::wstring label;
};

GroupKey dateGroup(uint64_t ticks, const Today& today)
{
    const FILETIME fileTime{static_cast<DWORD>(ticks & 0xFFFFFFFFu), static_cast<DWORD>(ticks >> 32)};
    SYSTEMTIME utc{};
    SYSTEMTIME local{};
    if (ticks == 0 || !FileTimeToSystemTime(&fileTime, &utc) ||
        !SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local)) {
        return {0, L"Unknown date"};
    }
    const int day = dayNumber(local);
    const int monthsAgo = (today.local.wYear - local.wYear) * 12 + today.local.wMonth - local.wMonth;
    if (day > today.day) return {9, L"In the future"};
    if (day == today.day) return {8, L"Today"};
    if (day == today.day - 1) return {7, L"Yesterday"};
    if (day >= today.weekStart) return {6, L"Earlier this week"};
    if (day >= today.weekStart - 7) return {5, L"Last week"};
    if (monthsAgo == 0) return {4, L"Earlier this month"};
    if (monthsAgo == 1) return {3, L"Last month"};
    if (local.wYear == today.local.wYear) return {2, L"Earlier this year"};
    return {1, L"A long time ago"};
}

GroupKey sizeGroup(const FileEntry& entry)
{
    constexpr uint64_t kKb = 1024;
    constexpr uint64_t kMb = kKb * 1024;
    constexpr uint64_t kGb = kMb * 1024;
    if (entry.isDirectory) return {0, L"Folders"}; // folder sizes are not known
    if (entry.size == 0) return {1, L"Empty"};
    if (entry.size < 16 * kKb) return {2, L"Tiny (under 16 KB)"};
    if (entry.size < kMb) return {3, L"Small (16 KB - 1 MB)"};
    if (entry.size < 128 * kMb) return {4, L"Medium (1 - 128 MB)"};
    if (entry.size < kGb) return {5, L"Large (128 MB - 1 GB)"};
    if (entry.size < 4 * kGb) return {6, L"Huge (1 - 4 GB)"};
    return {7, L"Gigantic (over 4 GB)"};
}

GroupKey groupKey(const FileEntry& entry, GroupBy by, const Today& today)
{
    switch (by) {
    case GroupBy::Name: {
        const wchar_t first = entry.name.empty() ? L' ' : entry.name.front();
        if (std::iswdigit(first)) return {1, L"0 - 9"};
        if (std::iswalpha(first)) return {2, std::wstring(1, static_cast<wchar_t>(std::towupper(first)))};
        return {0, L"Other"};
    }
    case GroupBy::Modified:
        return dateGroup(entry.modified, today);
    case GroupBy::Type:
        return {entry.isDirectory ? 0 : 1, typeOf(entry)};
    case GroupBy::Size:
        return sizeGroup(entry);
    case GroupBy::None:
        break;
    }
    return {};
}

// Reorders already sorted entries by group and puts a header row (empty path) before each group.
void groupRows(std::vector<FileEntry>& entries, GroupBy by, SortDirection direction)
{
    const Today today = readToday();
    std::vector<std::pair<GroupKey, size_t>> keys;
    keys.reserve(entries.size());
    for (size_t i = 0; i < entries.size(); ++i) {
        keys.emplace_back(groupKey(entries[i], by, today), i);
    }
    const auto compare = [](const GroupKey& a, const GroupKey& b) {
        return a.rank != b.rank ? a.rank - b.rank : _wcsicmp(a.label.c_str(), b.label.c_str());
    };
    // Stable, so the column sort still orders the rows inside each group.
    std::stable_sort(keys.begin(), keys.end(), [&](const auto& a, const auto& b) {
        const int order = compare(a.first, b.first);
        return direction == SortDirection::Asc ? order < 0 : order > 0;
    });

    std::vector<FileEntry> rows;
    rows.reserve(entries.size());
    for (size_t begin = 0; begin < keys.size();) {
        size_t end = begin + 1;
        while (end < keys.size() && compare(keys[begin].first, keys[end].first) == 0) {
            ++end;
        }
        FileEntry header{};
        header.name = keys[begin].first.label + L" (" + std::to_wstring(end - begin) + L")";
        rows.push_back(std::move(header));
        for (; begin < end; ++begin) {
            rows.push_back(std::move(entries[keys[begin].second]));
        }
    }
    entries = std::move(rows);
}

bool wantsThumbnail(const FileEntry& entry)
{
    if ((entry.attributes & FILE_ATTRIBUTE_VIRTUAL) != 0) { // Recycle Bin item: its path is not a real file
        return false;
    }
    if (entry.isDirectory) {
        return false;
    }
    const size_t dot = entry.name.find_last_of(L'.');
    if (dot == std::wstring::npos) {
        return false;
    }
    std::wstring ext = entry.name.substr(dot + 1);
    for (wchar_t& c : ext) {
        c = static_cast<wchar_t>(std::towlower(c));
    }
    return ext == L"png" || ext == L"jpg" || ext == L"jpeg" || ext == L"bmp" || ext == L"gif" ||
           ext == L"tif" || ext == L"tiff";
}

void addShellIcon(HIMAGELIST list, const wchar_t* name, DWORD attributes)
{
    SHFILEINFOW info{};
    if (SHGetFileInfoW(name, attributes, &info, sizeof(info),
                       SHGFI_ICON | SHGFI_LARGEICON | SHGFI_USEFILEATTRIBUTES) != 0 &&
        info.hIcon != nullptr) {
        ImageList_AddIcon(list, info.hIcon);
        DestroyIcon(info.hIcon);
    }
}

void addPackIcon(HIMAGELIST list, const wchar_t* packName, int size, const wchar_t* shellName, DWORD attributes)
{
    if (HICON icon = IconPack::load(packName, size)) {
        ImageList_AddIcon(list, icon);
        DestroyIcon(icon);
    } else {
        addShellIcon(list, shellName, attributes); // icon files missing: keep the Windows icon
    }
}

HIMAGELIST makeImageList(int size)
{
    HIMAGELIST list = ImageList_Create(size, size, ILC_COLOR32, static_cast<int>(std::size(kArtwork)), 1);
    if (list == nullptr) {
        return nullptr;
    }
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = size;
    info.bmiHeader.biHeight = -size;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP blank = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (blank && bits) std::memset(bits, 0, static_cast<size_t>(size) * size * 4);
    const int firstSlot = blank && bits ? ImageList_Add(list, blank, nullptr) : -1;
    if (blank) DeleteObject(blank);
    if (firstSlot != kImageBlank) {
        ImageList_Destroy(list);
        return nullptr;
    }
    for (int slot = kImageFolder; slot < static_cast<int>(std::size(kArtwork)); ++slot) {
        const bool folder = slot == kImageFolder;
        addPackIcon(list, packName(slot), size, folder ? L"folder" : L"file",
                    folder ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL);
        // Never allow a missing icon to shift subsequent file types.
        if (ImageList_GetImageCount(list) != slot + 1 &&
            !ImageList_SetImageCount(list, static_cast<UINT>(slot + 1))) {
            ImageList_Destroy(list);
            return nullptr;
        }
    }
    return list;
}

std::wstring cellText(const FileEntry& entry, int column)
{
    if (entry.driveType != 0) { // a This PC row: Size = total, Modified column = free space
        switch (column) {
        case 0: return entry.name;
        case 1: return entry.size > 0 ? formatSize(entry.size) : std::wstring();
        case 2: return hasSpace(entry) ? formatSize(entry.freeBytes) + L" free" : std::wstring();
        case 3: return driveTypeName(entry.driveType);
        default: return {};
        }
    }
    switch (column) {
    case 0: return entry.name;
    case 1: return entry.isDirectory ? std::wstring() : formatSize(entry.size);
    case 2: return formatDate(entry.modified);
    case 3: return typeOf(entry);
    case 4: return formatDate(entry.created);
    default: return {};
    }
}

void fillRect(HDC dc, const RECT& rect, COLORREF color)
{
    SetDCBrushColor(dc, color);
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void roundRect(HDC dc, const RECT& rect, int radius, COLORREF fill, COLORREF outline, int width)
{
    const HPEN pen = CreatePen(PS_INSIDEFRAME, width, outline);
    const HGDIOBJ oldPen = SelectObject(dc, pen);
    const HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, fill);
    RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, radius * 2, radius * 2);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
}

// First entry at or after start (wrapping) whose name begins with prefix, ignoring case; -1 if none.
int findByPrefix(const std::vector<FileEntry>& entries, const std::wstring& prefix, int start,
                 bool skipHeaders = false)
{
    const int count = static_cast<int>(entries.size());
    const int length = static_cast<int>(prefix.size());
    for (int step = 0; step < count && length > 0; ++step) {
        const int i = (std::max(start, 0) + step) % count;
        if (skipHeaders && entries[static_cast<size_t>(i)].path.empty()) {
            continue;
        }
        const std::wstring& name = entries[static_cast<size_t>(i)].name;
        if (static_cast<int>(name.size()) >= length &&
            CompareStringOrdinal(name.c_str(), length, prefix.c_str(), length, TRUE) == CSTR_EQUAL) {
            return i;
        }
    }
    return -1;
}

} // namespace

Result<void> FileList::create(HWND parent, HINSTANCE instance)
{
#ifndef NDEBUG
    std::vector<FileEntry> check(2);
    check[0].name = L"apple";
    check[1].name = L"Project";
    assert(findByPrefix(check, L"pro", 0) == 1 && findByPrefix(check, L"a", 1) == 0);
    assert(findByPrefix(check, L"x", 0) == -1);
    groupRows(check, GroupBy::Name, SortDirection::Desc);
    assert(check.size() == 4 && check[0].name == L"P (1)" && check[3].name == L"apple");
#endif
    hwnd_ = CreateWindowExW(0, WC_LISTVIEWW, L"",
                            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_TABSTOP |
                                LVS_REPORT | LVS_OWNERDATA | LVS_SHOWSELALWAYS |
                                LVS_AUTOARRANGE | LVS_SHAREIMAGELISTS, // we destroy the image lists
                            0, 0, 0, 0, parent, nullptr, instance, nullptr);
    if (hwnd_ == nullptr) {
        return Fail(ErrorCode::IoError, L"Creating the file list failed", GetLastError());
    }

    ListView_SetExtendedListViewStyle(hwnd_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);

    dpi_ = static_cast<int>(GetDpiForWindow(hwnd_));
    const Metrics metrics = scaledMetrics(dpi_);
    uiFont_ = createUiFont(dpi_);
    chevronFont_ = createIconFont(MulDiv(dpi_, 5, 8)); // 10 px glyphs instead of 16
    SendMessageW(hwnd_, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont_), FALSE);

    thumbSize_ = scale(24);
    icons_ = makeImageList(thumbSize_);
    // Row height: an empty image list as tall as the row (minus the 1 px the control adds) sets it.
    spacer_ = ImageList_Create(thumbSize_, metrics.listRowHeight - 1, ILC_COLOR32, 0, 1);
    ListView_SetImageList(hwnd_, spacer_, LVSIL_SMALL);
    wideSpacer_ = ImageList_Create(scale(190), metrics.listRowHeight, ILC_COLOR32, 0, 1);
    // Thumbnails are made once at the largest view's size and scaled down for the others.
    worker_.start(parent, std::min(scale(kViewIconSize[0]), 256));

    applyColumns();

    SetWindowSubclass(hwnd_, &FileList::subclassProc, 1, reinterpret_cast<DWORD_PTR>(this));
    SetWindowSubclass(ListView_GetHeader(hwnd_), &FileList::headerProc, 2,
                      reinterpret_cast<DWORD_PTR>(this));
    updateHeaderArrows();
    setTheme(theme_);

    dropTarget_ = platform::DropTarget::create();
    dropTarget_->onOver = [this](POINT screen) {
        const int row = folderRowAt(screen);
        setDropRow(row);
        // Internal drags onto a folder move; everything else defaults to copy.
        dropTarget_->setDefaultEffect(dragging_ && row >= 0 ? DROPEFFECT_MOVE : DROPEFFECT_COPY);
        return true;
    };
    dropTarget_->onLeave = [this] { setDropRow(-1); };
    dropTarget_->onDrop = [this](std::vector<Path> paths, DWORD effect, POINT screen) {
        if (loadState_ != LoadState::Idle) {
            return; // the rows on screen are not the folder the user is going to
        }
        const int row = folderRowAt(screen);
        const Path destination = row >= 0 ? entries_[static_cast<size_t>(row)].path : folder_;
        std::erase_if(paths, [&destination](const Path& source) { return source == destination; });
        if (!paths.empty() && !destination.empty() && onDropFiles) {
            onDropFiles(std::move(paths), effect, destination);
        }
    };
    if (auto attached = dropTarget_->attach(hwnd_); !attached.ok()) {
        Log::warn(L"Drag and drop is unavailable: " + attached.error().message);
        releaseDropTarget();
    }
    return Ok();
}

void FileList::setBounds(const RECT& bounds)
{
    if (hwnd_ != nullptr) {
        MoveWindow(hwnd_, bounds.left, bounds.top, bounds.right - bounds.left,
                   bounds.bottom - bounds.top, TRUE);
    }
    positionEdit();
}

void FileList::setTheme(const Theme& theme)
{
    theme_ = theme;
    if (edit_) {
        DeleteObject(editBrush_);
        editBrush_ = CreateSolidBrush(theme.bg);
        InvalidateRect(edit_, nullptr, TRUE);
    }
    if (hwnd_ != nullptr) {
        SetWindowTheme(hwnd_, theme_.isDark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
        theme_.applyToListView(hwnd_);
        InvalidateRect(ListView_GetHeader(hwnd_), nullptr, FALSE);
    }
}

void FileList::setSearchResults(const Listing& listing)
{
    // Different folders can contain the same leaf. Preserve selections by full path.
    auto selected = selectedPaths();
    const int top = topIndex();
    const int focused = ListView_GetNextItem(hwnd_, -1, LVNI_FOCUSED);
    const Path focus = focused >= 0 && static_cast<size_t>(focused) < entries_.size()
        ? entries_[static_cast<size_t>(focused)].path : Path{};
    setListing(listing);
    if (top > 0) restoreView(top, {});
    if (selected.empty() && focus.empty()) return;
    std::unordered_set<Path> paths(selected.begin(), selected.end());
    for (size_t i = 0; i < entries_.size(); ++i) {
        const auto& path = entries_[i].path;
        if (path.empty()) continue;
        UINT state = paths.contains(path) ? LVIS_SELECTED : 0;
        if (path == focus) {
            state |= LVIS_FOCUSED;
            ListView_SetSelectionMark(hwnd_, static_cast<int>(i));
        }
        if (state) ListView_SetItemState(hwnd_, static_cast<int>(i), state, LVIS_SELECTED | LVIS_FOCUSED);
    }
}

void FileList::setListing(const Listing& listing)
{
    KillTimer(hwnd_, kRenameTimer);
    slowRow_ = -1;
    worker_.reset();
    thumbFirst_ = -1;
    if (listing.folder != folder_) {
        backdrop_.enter();
        cancelEdit();
        cache_.clear(); // Retain previews across refreshes of the same folder only.
    }
    const bool wasBin = isRecycleBin(folder_);
    loadState_ = LoadState::Idle; // new rows replace whatever was pending
    entries_ = listing.entries;
    if (!showHidden_ && !isRecycleBin(listing.folder)) {
        std::erase_if(entries_, [](const FileEntry& entry) {
            return (entry.attributes & FILE_ATTRIBUTE_HIDDEN) != 0;
        });
    }
    hasHeaders_ = false;
    folder_ = listing.folder;
    if (isRecycleBin(folder_) != wasBin) { // Type holds the original location there, which needs room
        const int width = scale(wasBin ? kColumns[3].width : 320);
        if (const int position = positionOf(3); position >= 0) {
            ListView_SetColumnWidth(hwnd_, position, width);
        } else {
            colWidth_[3] = width; // applied when Type is shown again
        }
        InvalidateRect(ListView_GetHeader(hwnd_), nullptr, FALSE);
    }
    dropRow_ = -1;
    hotRow_ = -1;
    arrange();
    ListView_SetItemState(hwnd_, -1, 0, LVIS_SELECTED);
    // LVSICF_NOSCROLL is only valid in Details and List.
    ListView_SetItemCountEx(hwnd_, static_cast<int>(entries_.size()),
                            mode_ == ViewMode::Details || mode_ == ViewMode::List ? LVSICF_NOSCROLL : 0);
    InvalidateRect(hwnd_, nullptr, FALSE);
    requestVisible();
    positionEdit();
}

void FileList::setViewMode(ViewMode mode)
{
    if (hwnd_ == nullptr || mode == mode_) {
        return;
    }
    backdrop_.enter();
    endRename(false, false);
    const bool wasDetails = mode_ == ViewMode::Details;
    if (wasDetails) {
        nameWidth_ = ListView_GetColumnWidth(hwnd_, 0);
    }
    mode_ = mode;
    hotRow_ = -1;

    const HIMAGELIST old = modeIcons_;
    modeIcons_ = nullptr;
    if (mode != ViewMode::Details) {
        iconPx_ = scale(kViewIconSize[static_cast<int>(mode)]);
        modeIcons_ = makeImageList(iconPx_);
    }
    const bool big = mode <= ViewMode::Medium;
    const bool smallIcons = mode == ViewMode::Small || mode == ViewMode::List;
    ListView_SetImageList(hwnd_, big ? modeIcons_ : nullptr, LVSIL_NORMAL);
    ListView_SetImageList(hwnd_, smallIcons ? wideSpacer_ : spacer_, LVSIL_SMALL);

    constexpr DWORD kViews[] = {LV_VIEW_ICON, LV_VIEW_ICON,  LV_VIEW_ICON,
                                LV_VIEW_SMALLICON, LV_VIEW_LIST, LV_VIEW_DETAILS};
    ListView_SetView(hwnd_, kViews[static_cast<int>(mode)]);
    if (big) {
        ListView_SetIconSpacing(hwnd_, iconPx_ + scale(64), iconPx_ + scale(48));
    } else if (mode == ViewMode::List) {
        ListView_SetColumnWidth(hwnd_, 0, scale(240));
    } else if (mode == ViewMode::Details) {
        ListView_SetColumnWidth(hwnd_, 0, nameWidth_);
    }
    if (old != nullptr) {
        ImageList_Destroy(old);
    }
    if (group_ != GroupBy::None && (wasDetails || mode == ViewMode::Details)) {
        regroup(); // add or remove the header rows
    }
    InvalidateRect(hwnd_, nullptr, TRUE);
    requestVisible();
}

void FileList::setLoadState(LoadState state)
{
    if (hwnd_ == nullptr || state == loadState_) {
        return;
    }
    const bool wasIdle = loadState_ == LoadState::Idle;
    const bool wasMessage = loadState_ == LoadState::Loading;
    loadState_ = state;
    if (state != LoadState::Idle) {
        cancelEdit();
        setDropRow(-1);
    }
    if (wasMessage || state == LoadState::Loading) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
    if (state == LoadState::Idle) {
        updateHotRow();
    }
    if (wasIdle || state == LoadState::Idle) {
        notifySelection(); // the selection is hidden while not Idle
    }
}

void FileList::setSortSpec(SortSpec spec)
{
    sortSpec_ = spec;
    if (hwnd_ != nullptr) {
        updateHeaderArrows();
    }
}

std::vector<int> FileList::selectedIndices() const
{
    std::vector<int> indices;
    if (loadState_ != LoadState::Idle) {
        return indices;
    }
    for (int index = ListView_GetNextItem(hwnd_, -1, LVNI_SELECTED); index >= 0;
         index = ListView_GetNextItem(hwnd_, index, LVNI_SELECTED)) {
        if (!isHeader(index)) {
            indices.push_back(index);
        }
    }
    return indices;
}

std::vector<Path> FileList::selectedPaths() const
{
    std::vector<Path> paths;
    for (const int index : selectedIndices()) {
        paths.push_back(entries_[static_cast<size_t>(index)].path);
    }
    return paths;
}

std::vector<FileEntry> FileList::selectedEntries() const
{
    std::vector<FileEntry> selected;
    for (int row : selectedIndices()) selected.push_back(entries_[static_cast<size_t>(row)]);
    return selected;
}

std::wstring FileList::selectedName() const
{
    int index = ListView_GetNextItem(hwnd_, -1, LVNI_FOCUSED | LVNI_SELECTED);
    if (index < 0) {
        index = ListView_GetNextItem(hwnd_, -1, LVNI_SELECTED);
    }
    return index >= 0 && static_cast<size_t>(index) < entries_.size() && !isHeader(index)
        ? entries_[static_cast<size_t>(index)].name : std::wstring();
}

int FileList::topIndex() const
{
    if (mode_ == ViewMode::Details || mode_ == ViewMode::List)
        return static_cast<int>(ListView_GetTopIndex(hwnd_));
    const int first = ListView_GetNextItem(hwnd_, -1, LVNI_VISIBLEONLY);
    return std::max(0, first);
}

void FileList::restoreView(int topIndex, std::wstring_view selectedName)
{
    typed_.clear();
    const int count = static_cast<int>(entries_.size());

    // Freeze painting while the scroll position is rebuilt. Scrolling with redraw on makes
    // the list shift the pixels it already shows (the previous folder's rows), which is the
    // visible "jump down, blank top, then new files" flash. Repaint once at the end instead.
    // App::showListing already freezes the list while swapping folders.
    // WM_SETREDRAW is a toggle, so only the outer owner may turn it on.
    const bool ownsRedraw = !redrawSuspended_ && (GetWindowLongPtrW(hwnd_,GWL_STYLE) & WS_VISIBLE);
    if (ownsRedraw) SendMessageW(hwnd_, WM_SETREDRAW, FALSE, 0);
    ListView_SetItemState(hwnd_, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    if (count > 0) {
        // Scrolling shifts the old folder's pixels, so skip it when already on the wanted row (usually row 0).
        // Going to the end first makes the second call put topIndex on the first visible row.
        // Not needed when every row fits on one page, because nothing can scroll.
        if (this->topIndex() != std::clamp(topIndex, 0, count - 1)) {
            if (mode_ != ViewMode::Details || count > ListView_GetCountPerPage(hwnd_)) {
                ListView_EnsureVisible(hwnd_, count - 1, FALSE);
            }
            ListView_EnsureVisible(hwnd_, std::clamp(topIndex, 0, count - 1), FALSE);
        }

        std::wstring name(selectedName);
        for (int i = 0; i < count && !name.empty(); ++i) {
            if (!isHeader(i) && _wcsicmp(entries_[static_cast<size_t>(i)].name.c_str(), name.c_str()) == 0) {
                ListView_SetItemState(hwnd_, i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
                ListView_SetSelectionMark(hwnd_, i);
                ListView_EnsureVisible(hwnd_, i, FALSE);
                break;
            }
        }
    }
    if (ownsRedraw) SendMessageW(hwnd_, WM_SETREDRAW, TRUE, 0);
    if (count > 0) requestVisible();
}

bool FileList::nameRect(int row, RECT& text) const
{
    RECT bounds{};
    if (!itemCell(row, bounds)) {
        return false;
    }
    const int pad = scaledMetrics(dpi_).padding;
    if (mode_ == ViewMode::Details) {
        RECT cell{};
        if (!Header_GetItemRect(ListView_GetHeader(hwnd_), 0, &cell)) {
            return false;
        }
        text = {bounds.left + scale(10) + thumbSize_ + pad, bounds.top, bounds.left + cell.right - pad,
                bounds.bottom};
    } else if (mode_ <= ViewMode::Medium) {
        RECT label{};
        if (!ListView_GetItemRect(hwnd_, row, &label, LVIR_LABEL)) {
            return false;
        }
        text = {bounds.left + pad, label.top, bounds.right - pad, label.bottom};
    } else {
        text = {bounds.left + pad + iconPx_ + pad, bounds.top, bounds.right - pad, bounds.bottom};
    }
    return true;
}

bool FileList::editBox(int row, RECT& box) const
{
    if (row == -1) {
        RECT client{}, header{};
        if (!GetClientRect(hwnd_, &client)) return false;
        HWND columns = ListView_GetHeader(hwnd_);
        if (columns && IsWindowVisible(columns)) {
            GetWindowRect(columns, &header);
            MapWindowPoints(nullptr, hwnd_, reinterpret_cast<POINT*>(&header), 2);
        }
        const int top = header.bottom + scale(6);
        box = {scale(8), top, std::min<int>(client.right - scale(8), scale(360)),
               top + editLine_ + scale(10)};
        return box.right - box.left >= scale(80) && box.bottom <= client.bottom;
    }
    RECT text{};
    if (!nameRect(row, text)) {
        return false;
    }
    if (mode_ <= ViewMode::Medium) { // multi-line, centered under the icon, up to 3 lines
        box = {text.left, text.top, text.right, text.top + 3 * editLine_ + scale(6)};
        return true;
    }
    const int height = editLine_ + scale(6);
    const int left = text.left - scale(4);
    box = {left, text.top + (text.bottom - text.top - height) / 2, std::max<int>(text.right, left + scale(120)),
           0};
    box.bottom = box.top + height;
    return true;
}

// True if the point is on the name text itself (not the icon or the empty part of the cell).
bool FileList::onNameText(int row, POINT client) const
{
    RECT text{};
    if (!nameRect(row, text)) {
        return false;
    }
    const std::wstring name = displayName(entries_[static_cast<size_t>(row)]);
    const HDC dc = GetDC(hwnd_);
    const HGDIOBJ old = SelectObject(dc, uiFont_);
    SIZE size{};
    GetTextExtentPoint32W(dc, name.c_str(), static_cast<int>(name.size()), &size);
    SelectObject(dc, old);
    ReleaseDC(hwnd_, dc);
    const int width = std::min<int>(size.cx, text.right - text.left);
    if (mode_ <= ViewMode::Medium) {
        text.left += (text.right - text.left - width) / 2;
    }
    text.right = text.left + width;
    return PtInRect(&text, client) != FALSE;
}

// Files lose the part after the last dot; folders, group headers and ".gitignore" keep their name.
std::wstring FileList::displayName(const FileEntry& entry) const
{
    if (showExtensions_ || entry.isDirectory || entry.path.empty()) {
        return entry.name;
    }
    const size_t dot = entry.name.find_last_of(L'.');
    return dot == std::wstring::npos || dot == 0 ? entry.name : entry.name.substr(0, dot);
}

bool FileList::beginRename()
{
    if (isRecycleBin(folder_) || isThisPc(folder_)) {
        return false;
    }
    if (hwnd_ == nullptr || edit_ != nullptr || loadState_ != LoadState::Idle || selectedCount() != 1) {
        return false;
    }
    const int row = ListView_GetNextItem(hwnd_, -1, LVNI_SELECTED);
    if (row < 0 || static_cast<size_t>(row) >= entries_.size() || isHeader(row)) {
        return false;
    }
    ListView_EnsureVisible(hwnd_, row, FALSE);
    return beginEdit(row, entries_[static_cast<size_t>(row)]);
}

bool FileList::beginCreate(const Path& folder, const std::wstring& initial, bool directory)
{
    if (!hwnd_ || edit_ || loadState_ != LoadState::Idle || folder != folder_ ||
        isRecycleBin(folder) || isThisPc(folder) || !onCreate) return false;
    FileEntry draft;
    draft.name = initial;
    draft.path = folder;
    draft.isDirectory = directory;
    return beginEdit(-1, draft);
}

bool FileList::beginEdit(int row, const FileEntry& entry)
{
    if (canEdit && !canEdit()) return false;
    KillTimer(hwnd_, kRenameTimer);
    slowRow_ = -1;
    const HDC dc = GetDC(hwnd_);
    if (!dc) return false;
    const HGDIOBJ old = SelectObject(dc, uiFont_);
    TEXTMETRICW metric{};
    const BOOL measured = GetTextMetricsW(dc, &metric);
    SelectObject(dc, old);
    ReleaseDC(hwnd_, dc);
    if (!measured) return false;
    editLine_ = metric.tmHeight;

    RECT box{};
    if (!editBox(row, box)) {
        return false;
    }
    const bool multiline = row >= 0 && mode_ <= ViewMode::Medium;
    const DWORD style = WS_CHILD | WS_VISIBLE | WS_BORDER |
        (multiline ? ES_MULTILINE | ES_AUTOVSCROLL | ES_CENTER : ES_AUTOHSCROLL | ES_LEFT);
    edit_ = CreateWindowExW(0, L"EDIT", entry.name.c_str(), style, box.left, box.top, box.right - box.left,
                            box.bottom - box.top, hwnd_, nullptr,
                            reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(hwnd_, GWLP_HINSTANCE)), nullptr);
    if (edit_ == nullptr) {
        return false;
    }
    creating_ = row < 0;
    editDirectory_ = entry.isDirectory;
    editRow_ = row;
    editPath_ = entry.path;
    editOld_ = entry.name;
    editBrush_ = CreateSolidBrush(theme_.bg);
    SendMessageW(edit_, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont_), FALSE);
    // Permit a too-long paste to reach validation instead of silently truncating it.
    SendMessageW(edit_, EM_LIMITTEXT, 32767, 0);
    if (!editBrush_ || !SetWindowSubclass(edit_, &FileList::editProc, 3, reinterpret_cast<DWORD_PTR>(this))) {
        endRename(false, false);
        return false;
    }
    SetFocus(edit_);
    if (!edit_ || GetFocus() != edit_) {
        cancelEdit();
        return false;
    }
    SendMessageW(edit_, EM_SETSEL, 0, static_cast<LPARAM>(names::stemLength(entry.name, entry.isDirectory)));
    return true;
}

void FileList::endRename(bool commit, bool restoreFocus)
{
    if (edit_ == nullptr) {
        return;
    }
    const HWND edit = std::exchange(edit_, nullptr); // also stops re-entry from WM_KILLFOCUS
    const bool create = std::exchange(creating_, false);
    const bool directory = editDirectory_;
    const Path path = std::move(editPath_);
    const auto original = std::move(editOld_);
    std::wstring name;
    if (commit) {
        const int length = GetWindowTextLengthW(edit);
        name.resize(static_cast<size_t>(length) + 1);
        commit = GetWindowTextW(edit, name.data(), length + 1) == length;
        name.resize(length);
    }
    DestroyWindow(edit);
    DeleteObject(editBrush_);
    editBrush_ = nullptr;
    if (restoreFocus) SetFocus(hwnd_);
    if (commit && create && onCreate) {
        onCreate(path, name, directory);
    } else if (commit && !create && name != original && onRename) {
        onRename(path, name);
    }
    if (onRenameEnded) {
        onRenameEnded();
    }
}

void FileList::positionEdit()
{
    if (edit_ == nullptr) {
        return;
    }
    // A refresh can move or remove the row; find the file again by path.
    if (creating_) {
        RECT draft{};
        if (editPath_ != folder_) cancelEdit();
        else if (editBox(-1, draft))
            SetWindowPos(edit_, HWND_TOP, draft.left, draft.top, draft.right - draft.left,
                         draft.bottom - draft.top, SWP_NOACTIVATE);
        return;
    }
    if (editRow_ < 0 || static_cast<size_t>(editRow_) >= entries_.size() ||
        entries_[static_cast<size_t>(editRow_)].path != editPath_) {
        editRow_ = -1;
        for (size_t i = 0; i < entries_.size(); ++i) {
            if (entries_[i].path == editPath_) {
                editRow_ = static_cast<int>(i);
                break;
            }
        }
    }
    RECT box{};
    if (editRow_ < 0 || !editBox(editRow_, box)) {
        endRename(false, GetFocus() == edit_); // the file is gone
        return;
    }
    SetWindowPos(edit_, nullptr, box.left, box.top, box.right - box.left, box.bottom - box.top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
}

// Slow-click detection and edit colors. Returns true if the message is fully handled.
bool FileList::handleRenameMessage(UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
{
    switch (message) {
    case WM_LBUTTONDOWN: {
        KillTimer(hwnd_, kRenameTimer);
        const POINT at{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        const int row = rowAtClient(at);
        slowRow_ = -1;
        if (row >= 0 && edit_ == nullptr && loadState_ == LoadState::Idle && GetFocus() == hwnd_ &&
            (wParam & (MK_CONTROL | MK_SHIFT)) == 0 && selectedCount() == 1 &&
            (ListView_GetItemState(hwnd_, row, LVIS_SELECTED) & LVIS_SELECTED) != 0 && onNameText(row, at)) {
            slowRow_ = row; // the click is on the name of the only selected row
        }
        return false;
    }
    case WM_LBUTTONUP:
        if (slowRow_ >= 0 && rowAtClient({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)}) == slowRow_) {
            SetTimer(hwnd_, kRenameTimer, GetDoubleClickTime(), nullptr); // one shot
        }
        return false;
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_KEYDOWN:
    case WM_KILLFOCUS:
    case WM_CANCELMODE:
        slowRow_ = -1;
        KillTimer(hwnd_, kRenameTimer);
        return false;
    case WM_TIMER:
        if (wParam != kRenameTimer) {
            return false;
        }
        KillTimer(hwnd_, kRenameTimer);
        if (slowRow_ >= 0 && GetFocus() == hwnd_ && selectedCount() == 1 && ListView_GetNextItem(hwnd_, -1, LVNI_SELECTED) == slowRow_) {
            beginRename();
        }
        slowRow_ = -1;
        result = 0;
        return true;
    case WM_CTLCOLOREDIT:
        if (edit_ != nullptr && reinterpret_cast<HWND>(lParam) == edit_) {
            SetTextColor(reinterpret_cast<HDC>(wParam), theme_.text);
            SetBkColor(reinterpret_cast<HDC>(wParam), theme_.bg);
            result = reinterpret_cast<LRESULT>(editBrush_);
            return true;
        }
        return false;
    }
    return false;
}

LRESULT CALLBACK FileList::editProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                    UINT_PTR subclassId, DWORD_PTR refData)
{
    auto* self = reinterpret_cast<FileList*>(refData);
    switch (message) {
    case WM_KEYDOWN:
        if (wParam == VK_RETURN || wParam == VK_ESCAPE) {
            self->endRename(wParam == VK_RETURN, true);
            return 0;
        }
        break;
    case WM_CHAR:
        if (wParam == 1) {
            SendMessageW(hwnd, EM_SETSEL, 0, -1);
            return 0;
        }
        if (wParam == L'\r' || wParam == 0x1b) {
            return 0; // no beep, and no newline in the multi-line box
        }
        break;
    case WM_KILLFOCUS:
        if (self->edit_ == hwnd) {
            // Click-away commits a rename only inside this window. Drafts require Enter.
            const HWND next = reinterpret_cast<HWND>(wParam);
            const bool local = next && GetAncestor(next, GA_ROOT) == GetAncestor(hwnd, GA_ROOT);
            self->endRename(local && !self->creating_, false);
            return 0;
        }
        break;
    case WM_NCDESTROY:
        RemoveWindowSubclass(hwnd, &FileList::editProc, subclassId);
        break;
    }
    return DefSubclassProc(hwnd, message, wParam, lParam);
}

bool FileList::handleNotify(NMHDR* header, LRESULT& result)
{
    result = 0;
    switch (header->code) {
    case LVN_GETDISPINFOW:
        fillDispInfo(*reinterpret_cast<NMLVDISPINFOW*>(header));
        return true;
    case LVN_COLUMNCLICK:
        sortBy(reinterpret_cast<NMLISTVIEW*>(header)->iSubItem);
        return true;
    case NM_DBLCLK:
        activateAt(reinterpret_cast<NMITEMACTIVATE*>(header)->ptAction);
        return true;
    case NM_CLICK:
        // Some common-control versions consume the button-up in their tracking loop.
        if (slowRow_ >= 0 && reinterpret_cast<NMITEMACTIVATE*>(header)->iItem == slowRow_)
            SetTimer(hwnd_, kRenameTimer, GetDoubleClickTime(), nullptr);
        return false;
    case LVN_BEGINDRAG:
        slowRow_ = -1;
        KillTimer(hwnd_, kRenameTimer);
        beginDrag(reinterpret_cast<NMLISTVIEW*>(header)->iItem);
        return true;
    case LVN_ODCACHEHINT: {
        const auto* hint = reinterpret_cast<NMLVCACHEHINT*>(header);
        if (mode_ == ViewMode::Details) requestVisible();
        else requestThumbnails(hint->iFrom, hint->iTo);
        return true;
    }
    case LVN_ITEMCHANGED: {
        const auto* change = reinterpret_cast<NMLISTVIEW*>(header);
        if (hasHeaders_ && (change->uNewState & LVIS_SELECTED) != 0) {
            // iItem -1 means every row (Ctrl+A).
            deselectHeaders(change->iItem < 0 ? 0 : change->iItem,
                            change->iItem < 0 ? static_cast<int>(entries_.size()) - 1 : change->iItem);
        }
        if ((change->uChanged & LVIF_STATE) != 0 &&
            ((change->uOldState ^ change->uNewState) & LVIS_SELECTED) != 0) {
            notifySelection();
        }
        return true;
    }
    case LVN_ODFINDITEMW: {
        const auto* find = reinterpret_cast<NMLVFINDITEMW*>(header);
        if ((find->lvfi.flags & LVFI_STRING) == 0) {
            return false;
        }
        // Our own buffer, not lvfi.psz: it resets after exactly 1 second.
        std::wstring prefix = typed_;
        // One letter repeated ("ppp") cycles through the matches, as in Explorer.
        if (!prefix.empty() && prefix.find_first_not_of(prefix.front()) == std::wstring::npos) {
            prefix.resize(1);
        }
        const int focused = ListView_GetNextItem(hwnd_, -1, LVNI_FOCUSED);
        result = findByPrefix(entries_, prefix, prefix.size() == 1 ? focused + 1 : focused, hasHeaders_);
        return true;
    }
    case LVN_ODSTATECHANGED: {
        const auto* range = reinterpret_cast<NMLVODSTATECHANGE*>(header);
        if (hasHeaders_ && (range->uNewState & LVIS_SELECTED) != 0) {
            deselectHeaders(range->iFrom, range->iTo); // Shift+click and Shift+arrows
        }
        notifySelection();
        return true;
    }
    case LVN_ENDSCROLL:
        positionEdit();
        return false;
    case NM_CUSTOMDRAW: {
        auto* draw = reinterpret_cast<NMLVCUSTOMDRAW*>(header);
        switch (draw->nmcd.dwDrawStage) {
        case CDDS_PREPAINT:
            if (backdrop_.active()) {
                backdrop_.prepare(hwnd_, draw->nmcd.hdc, dpi_, theme_,
                                  mode_ == ViewMode::Details ? scaledMetrics(dpi_).listHeaderHeight : 0);
                // A native hot-item redraw can supply an unclipped DC and then
                // request just one item. Never wipe the other rows in PREPAINT.
                if (mode_ != ViewMode::Details && loadState_ != LoadState::Loading)
                    paintTileGaps(draw->nmcd.hdc);
            }
            if (loadState_ == LoadState::Loading) {
                drawMessage(draw->nmcd.hdc, L"Loading...", true); // no old rows underneath
                result = CDRF_SKIPDEFAULT;
            } else {
                result = CDRF_NOTIFYITEMDRAW | CDRF_NOTIFYPOSTPAINT;
            }
            break;
        case CDDS_ITEMPREPAINT:
            drawItem(draw->nmcd);
            result = CDRF_SKIPDEFAULT;
            break;
        case CDDS_POSTPAINT: {
            // The blank space under the last row shows faint column lines; paint it over with the background.
            RECT blank{};
            GetClientRect(hwnd_, &blank);
            blank.top = scaledMetrics(dpi_).listHeaderHeight;
            if (mode_ != ViewMode::Details) {
                blank.top = blank.bottom; // no column lines to hide
            } else if (!entries_.empty()) {
                RECT last{};
                if (ListView_GetItemRect(hwnd_, static_cast<int>(entries_.size()) - 1, &last, LVIR_BOUNDS)) {
                    blank.top = std::max(blank.top, last.bottom);
                } else {
                    blank.top = blank.bottom; // cannot tell where the rows end, so leave it alone
                }
            }
            if (blank.top < blank.bottom && !backdrop_.paint(draw->nmcd.hdc, blank)) {
                fillRect(draw->nmcd.hdc, blank, theme_.bg);
            }
            if (entries_.empty() && !folder_.empty()) {
                drawMessage(draw->nmcd.hdc, emptyMessage_, false);
            }
            break;
        }
        default:
            break;
        }
        return true;
    }
    default:
        return false;
    }
}

void FileList::onThumbnailsReady()
{
    worker_.acknowledge();
    if (hwnd_ == nullptr) {
        return;
    }
    if (mode_ != ViewMode::Details) {
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    // Repaint only the visible image icons, not the whole list.
    const int top = std::max(ListView_GetTopIndex(hwnd_), 0);
    const int last = std::min(top + ListView_GetCountPerPage(hwnd_), static_cast<int>(entries_.size()) - 1);
    for (int i = top; i <= last; ++i) {
        RECT row{};
        if (wantsThumbnail(entries_[static_cast<size_t>(i)]) &&
            ListView_GetItemRect(hwnd_, i, &row, LVIR_BOUNDS)) {
            row.left += scale(10); // same position drawRow uses
            row.right = row.left + thumbSize_;
            InvalidateRect(hwnd_, &row, FALSE);
        }
    }
}

void FileList::fillDispInfo(NMLVDISPINFOW& info)
{
    LVITEMW& item = info.item;
    if (item.iItem < 0 || static_cast<size_t>(item.iItem) >= entries_.size()) {
        return;
    }
    const FileEntry& entry = entries_[static_cast<size_t>(item.iItem)];
    const bool groupHeader = isHeader(item.iItem);

    if ((item.mask & LVIF_IMAGE) != 0 && item.iSubItem == 0) {
        const bool hasThumbnail = wantsThumbnail(entry) && cache_.find(entry.path, entry.modified) != nullptr;
        item.iImage = hasThumbnail || groupHeader ? kImageBlank : typeImage(entry);
    }

    if ((item.mask & LVIF_TEXT) == 0 || item.cchTextMax <= 0) {
        return;
    }
    const int id = item.iSubItem >= 0 && item.iSubItem < colCount_ ? cols_[item.iSubItem] : -1;
    const std::wstring text = groupHeader && item.iSubItem != 0 ? std::wstring()
                              : item.iSubItem == 0              ? displayName(entry)
                              : id == kDimensionsColumn         ? dimensionsText(entry, false)
                                                                : cellText(entry, id);
    wcsncpy_s(item.pszText, static_cast<size_t>(item.cchTextMax), text.c_str(), _TRUNCATE);
}

void FileList::requestThumbnails(int from, int to)
{
    const int first = std::max(from, 0);
    if (first != thumbFirst_) {
        worker_.reset();
        thumbFirst_ = first;
    }
    // Keep even a viewport of opaque square thumbnails within the cache.
    const int side = std::clamp(worker_.pixelSize(), 1, 256);
    const int capacity = std::min(kMaxThumbRequests, (16 * 1024 * 1024) / (4 * side * side));
    const int last = std::min({to, first + capacity - 1, static_cast<int>(entries_.size()) - 1});
    // Queue missing visible rows in display order. Cached rows consume no queue slots.
    for (int i = first; i <= last; ++i) {
        const FileEntry& entry = entries_[static_cast<size_t>(i)];
        if (wantsThumbnail(entry) && !cache_.find(entry.path, entry.modified) &&
            !worker_.request(entry.path, entry.modified)) break;
    }
}

void FileList::requestVisible()
{
    if (hwnd_ == nullptr) {
        return;
    }
    const int top = ListView_GetTopIndex(hwnd_);
    requestThumbnails(top, top + ListView_GetCountPerPage(hwnd_));
}

void FileList::drawThumbnail(const NMCUSTOMDRAW& draw, const RECT& icon)
{
    const auto index = static_cast<size_t>(draw.dwItemSpec);
    if (index >= entries_.size()) {
        return;
    }
    const FileEntry& entry = entries_[index];
    if (!wantsThumbnail(entry)) {
        return;
    }
    const auto image = cache_.find(entry.path, entry.modified);
    if (!image || image->width <= 0 || image->height <= 0 ||
        image->pixels.size() < static_cast<size_t>(image->width) * static_cast<size_t>(image->height) * 4) {
        return;
    }

    const int box = static_cast<int>(std::min(icon.right - icon.left, icon.bottom - icon.top));
    int width = image->width;
    int height = image->height;
    const int longest = std::max(width, height);
    if (longest > box && box > 0) {
        width = width * box / longest;
        height = height * box / longest;
    }
    if (width <= 0 || height <= 0) {
        return;
    }

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = image->width;
    info.bmiHeader.biHeight = -image->height; // top-down
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    const int dstX = icon.left + (static_cast<int>(icon.right - icon.left) - width) / 2;
    const int dstY = icon.top + (static_cast<int>(icon.bottom - icon.top) - height) / 2;
    if (image->hasAlpha) { // transparent PNGs: blend over the tile background instead of copying
        void* bits = nullptr;
        HBITMAP dib = CreateDIBSection(draw.hdc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (dib != nullptr && bits != nullptr) {
            std::memcpy(bits, image->pixels.data(),
                        static_cast<size_t>(image->width) * static_cast<size_t>(image->height) * 4);
            HDC memory = CreateCompatibleDC(draw.hdc);
            HGDIOBJ old = SelectObject(memory, dib);
            BLENDFUNCTION alphaBlend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            const BOOL ok = AlphaBlend(draw.hdc, dstX, dstY, width, height, memory, 0, 0, image->width,
                                       image->height, alphaBlend);
            SelectObject(memory, old);
            DeleteDC(memory);
            DeleteObject(dib);
            if (ok) {
                return;
            }
        } else if (dib != nullptr) {
            DeleteObject(dib);
        }
    }
    SetStretchBltMode(draw.hdc, HALFTONE);
    StretchDIBits(draw.hdc, icon.left + (static_cast<int>(icon.right - icon.left) - width) / 2,
                  icon.top + (static_cast<int>(icon.bottom - icon.top) - height) / 2, width, height,
                  0, 0, image->width, image->height, image->pixels.data(), &info, DIB_RGB_COLORS,
                  SRCCOPY);
}

// Keep normal WM_PAINT and native hit testing for input, scrolling and layout.
// Animation is independent. Never deliver a background-only intermediate frame.
void FileList::animateFrame()
{
    if (composing_ || redrawSuspended_ || !backdrop_.active()) return;
    if (loadState_ != LoadState::Idle || edit_ || GetCapture() ||
        GetUpdateRect(hwnd_, nullptr, FALSE) || !IsWindowEnabled(hwnd_)) return;
    RECT client{};
    GetClientRect(hwnd_, &client);
    const bool details = mode_ == ViewMode::Details;
    const int top = details ? scaledMetrics(dpi_).listHeaderHeight : 0;
    if (client.right <= 0 || client.bottom <= top) return;
    const int count = static_cast<int>(entries_.size());
    if (ListView_GetItemCount(hwnd_) != count || !backdrop_.tick(hwnd_)) return;
    composing_ = true;
    HDC screen = GetDC(hwnd_);
    if (screen) {
        HDC frame = backdrop_.startFrame(hwnd_, screen, dpi_, theme_, top);
        if (frame) {
            const int saved = SaveDC(frame);
            if (saved) {
                SelectObject(frame, uiFont_);
                IntersectClipRect(frame, 0, top, client.right, client.bottom);
                NMCUSTOMDRAW item{};
                item.hdc = frame;
                item.dwDrawStage = CDDS_ITEMPREPAINT;
                bool ready = true;
                int drawn = 0;
                if (!count && !folder_.empty()) drawMessage(frame, emptyMessage_, false);
                // Report and List arrange consecutive items vertically and by
                // column respectively. The other views use auto-arranged rows.
                int first = count ? topIndex() : 0;
                // Include clipped items at the viewport edge if the control
                // reported the first fully visible item instead.
                while (first > 0) {
                    RECT before{};
                    if (!itemCell(first-1,before)) break;
                    if (mode_ == ViewMode::List ? before.right<=0 : before.bottom<=top) break;
                    --first;
                }
                for (int i=first; i>=0 && i<count; ++i) {
                    RECT cell{};
                    if (!itemCell(i,cell)) { ready=false; break; }
                    if (mode_ == ViewMode::List ? cell.left>=client.right : cell.top>=client.bottom) break;
                    if (cell.bottom<=top || cell.right<=0 || cell.left>=client.right) {
                        if (!drawn && i-first>1024) { ready=false; break; }
                        continue;
                    }
                    item.dwItemSpec = static_cast<DWORD_PTR>(i);
                    if (details) drawRow(item);
                    else drawTile(item);
                    ++drawn;
                }
                RestoreDC(frame,saved);
                if (ready && (drawn || !count) && !GetUpdateRect(hwnd_,nullptr,FALSE))
                    backdrop_.present(screen);
            }
        }
        ReleaseDC(hwnd_,screen);
    }
    composing_ = false;
}

void FileList::paintTileGaps(HDC dc)
{
    if (!paintRegion_) return;
    const int saved = SaveDC(dc);
    if (!saved) return;
    // The list may use a memory DC with a translated origin. Convert the
    // update region from client to device coordinates without changing it.
    POINT origin{};
    HRGN clip = CreateRectRgn(0, 0, 0, 0);
    if (clip && LPtoDP(dc, &origin, 1) &&
        CombineRgn(clip, paintRegion_, nullptr, RGN_COPY) != ERROR &&
        OffsetRgn(clip, origin.x, origin.y) != ERROR &&
        ExtSelectClipRgn(dc, clip, RGN_AND) != ERROR) {
        RECT box{};
        if (GetClipBox(dc, &box) > NULLREGION) backdrop_.paint(dc, box);
    }
    if (clip) DeleteObject(clip);
    RestoreDC(dc, saved);
}

void FileList::drawItem(const NMCUSTOMDRAW& draw)
{
    auto render = [this](const NMCUSTOMDRAW& item) {
        if (mode_ == ViewMode::Details) drawRow(item);
        else drawTile(item);
    };
    // LVS_EX_DOUBLEBUFFER normally handles this. Some hot/focus changes
    // draw straight to the window DC. Present those cells in one operation.
    if (GetObjectType(draw.hdc) != OBJ_DC) {
        render(draw);
        return;
    }
    RECT cell{}, client{}, visible{};
    GetClientRect(hwnd_, &client);
    if (!itemCell(static_cast<int>(draw.dwItemSpec), cell)) return;
    if (mode_ == ViewMode::Details && backdrop_.active()) {
        cell.left = 0;
        cell.right = client.right;
    }
    if (!IntersectRect(&visible, &client, &cell)) return;
    const int width = visible.right - visible.left;
    const int height = visible.bottom - visible.top;
    HDC memory = CreateCompatibleDC(draw.hdc);
    HBITMAP bitmap = memory ? CreateCompatibleBitmap(draw.hdc, width, height) : nullptr;
    HGDIOBJ old = bitmap ? SelectObject(memory, bitmap) : nullptr;
    bool presented = false;
    if (old && SetWindowOrgEx(memory, visible.left, visible.top, nullptr)) {
        NMCUSTOMDRAW item = draw;
        item.hdc = memory;
        SelectObject(memory, uiFont_);
        fillRect(memory, visible, theme_.bg);
        render(item);
        presented = BitBlt(draw.hdc, visible.left, visible.top, width, height,
                           memory, visible.left, visible.top, SRCCOPY) != FALSE;
    }
    if (old) SelectObject(memory, old);
    if (bitmap) DeleteObject(bitmap);
    if (memory) DeleteDC(memory);
    if (!presented) render(draw);
}

void FileList::drawRow(const NMCUSTOMDRAW& draw)
{
    const int index = static_cast<int>(draw.dwItemSpec);
    RECT row{};
    RECT icon{};
    if (index < 0 || static_cast<size_t>(index) >= entries_.size() ||
        !ListView_GetItemRect(hwnd_, index, &row, LVIR_BOUNDS) ||
        !ListView_GetItemRect(hwnd_, index, &icon, LVIR_ICON)) {
        return;
    }
    const FileEntry& entry = entries_[static_cast<size_t>(index)];
    const Metrics metrics = scaledMetrics(dpi_);
    const HDC dc = draw.hdc;
    const int saved = SaveDC(dc);
    // Native hover DCs and animation buffers can inherit different fonts.
    // Keep glyph metrics and baseline identical on every paint path.
    SelectObject(dc, uiFont_);
    SetTextAlign(dc, TA_LEFT | TA_TOP | TA_NOUPDATECP);
    SetTextCharacterExtra(dc, 0);

    // Cover the unused width beside the last column, on this row alone.
    if (backdrop_.active()) {
        RECT band{};
        GetClientRect(hwnd_, &band);
        band.top = row.top;
        band.bottom = row.bottom;
        if (!backdrop_.paint(dc, band)) fillRect(dc, band, theme_.bg);
    }
    if (isHeader(index)) {
        fillRect(dc, row, theme_.bg);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, theme_.accent);
        RECT text{row.left + scale(10), row.top, row.right - metrics.padding, row.bottom};
        DrawTextW(dc, entry.name.c_str(), static_cast<int>(entry.name.size()), &text,
                  DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        const RECT line{row.left + scale(10), row.bottom - metrics.focusRingWidth, row.right, row.bottom};
        fillRect(dc, line, theme_.border);
        RestoreDC(dc, saved);
        return;
    }

    // Ask the control: CDIS_SELECTED in uItemState is unreliable with LVS_SHOWSELALWAYS.
    const UINT state = ListView_GetItemState(hwnd_, index, LVIS_SELECTED | LVIS_FOCUSED | LVIS_DROPHILITED);
    const bool selected = (state & LVIS_SELECTED) != 0;
    const bool dropTarget = (state & LVIS_DROPHILITED) != 0;
    const bool listFocused = GetFocus() == hwnd_;
    const bool ring = dropTarget || (listFocused && (state & LVIS_FOCUSED) != 0);

    if (!backdrop_.active()) fillRect(dc, row, theme_.bg);
    RECT pill = row;
    InflateRect(&pill, -scale(2), -scale(2));
    COLORREF fill = theme_.bg;
    if (selected) {
        fill = blend(theme_.bg, theme_.accent, listFocused ? 7 : 4);
    } else if (dropTarget) {
        fill = blend(theme_.bg, theme_.accent, 12);
    } else if (!backdrop_.pro() && index == hotRow_) {
        fill = theme_.hover;
    }
    if (fill != theme_.bg || ring) {
        const int tint = dropTarget ? 65 : (ring ? 38 : (listFocused ? 22 : 15));
        const COLORREF edge = (ring || selected) ? blend(theme_.bg, theme_.accent, tint) : fill;
        roundRect(dc, pill, metrics.cornerRadius, fill, edge, metrics.focusRingWidth);
    }
    if (selected) {
        const RECT bar{pill.left, pill.top + scale(4), pill.left + metrics.accentBarWidth,
                       pill.bottom - scale(4)};
        fillRect(dc, bar, blend(theme_.bg, theme_.accent, 58));
    }

    SetBkMode(dc, TRANSPARENT);
    const HWND header = ListView_GetHeader(hwnd_);
    for (int column = 0; column < colCount_; ++column) {
        const int id = cols_[column];
        RECT cell{};
        if (!Header_GetItemRect(header, column, &cell)) {
            continue;
        }
        RECT text{row.left + cell.left + metrics.padding, row.top,
                  row.left + cell.right - metrics.padding, row.bottom};
        const int cellState = SaveDC(dc);
        IntersectClipRect(dc, row.left + cell.left, row.top, row.left + cell.right, row.bottom);
        if (column == 0) {
            const int iconLeft = row.left + scale(10); // clear of the accent bar
            text.left = iconLeft + thumbSize_ + metrics.padding;
            const int image = wantsThumbnail(entry) && cache_.find(entry.path, entry.modified) != nullptr
                ? kImageBlank
                : typeImage(entry);
            ImageList_Draw(icons_, image, dc, iconLeft,
                           row.top + (row.bottom - row.top - thumbSize_) / 2, ILD_TRANSPARENT);
            // drawThumbnail positions itself from LVIR_ICON; shift the origin so it lands on the icon.
            POINT origin{};
            OffsetViewportOrgEx(dc, iconLeft - icon.left, 0, &origin);
            drawThumbnail(draw, icon);
            SetViewportOrgEx(dc, origin.x, origin.y, nullptr);
        }
        const bool usage = id == 2 && hasSpace(entry);
        if (usage) {
            text.bottom -= scale(8); // room for the bar under the text
        }
        const std::wstring value = column == 0              ? displayName(entry)
                                   : id == kDimensionsColumn ? dimensionsText(entry, true)
                                                             : cellText(entry, id);
        // Use a constant surface under the glyphs so moving background
        // characters cannot change the antialiased edges of the label.
        if (backdrop_.active()) {
            SetBkColor(dc, fill);
            SetBkMode(dc, OPAQUE);
        }
        SetTextColor(dc, column == 0 ? theme_.text : theme_.textMuted);
        DrawTextW(dc, value.c_str(), static_cast<int>(value.size()), &text,
                  DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX |
                      (kColumns[id].format == LVCFMT_RIGHT ? DT_RIGHT : DT_LEFT));
        if (usage) {
            const int width = text.right - text.left;
            const int used = static_cast<int>(static_cast<uint64_t>(width) *
                                              (entry.size - std::min(entry.freeBytes, entry.size)) / entry.size);
            const RECT track{text.left, row.bottom - scale(9), text.right, row.bottom - scale(5)};
            fillRect(dc, track, blend(theme_.bg, theme_.textMuted, 35));
            RECT usedBar = track;
            usedBar.right = track.left + used;
            fillRect(dc, usedBar, used * 10 > width * 9 ? RGB(232, 72, 72) : theme_.accent); // red above 90%
        }
        RestoreDC(dc, cellState);
    }
    RestoreDC(dc, saved);
}

void FileList::drawTile(const NMCUSTOMDRAW& draw)
{
    const int index = static_cast<int>(draw.dwItemSpec);
    RECT bounds{};
    RECT icon{};
    RECT label{};
    if (index < 0 || static_cast<size_t>(index) >= entries_.size() || !itemCell(index, bounds) ||
        !ListView_GetItemRect(hwnd_, index, &icon, LVIR_ICON) ||
        !ListView_GetItemRect(hwnd_, index, &label, LVIR_LABEL)) {
        return;
    }
    const FileEntry& entry = entries_[static_cast<size_t>(index)];
    const Metrics metrics = scaledMetrics(dpi_);
    const HDC dc = draw.hdc;
    const int saved = SaveDC(dc);
    // Native hover DCs and animation buffers can inherit different fonts.
    // Keep glyph metrics and baseline identical on every paint path.
    SelectObject(dc, uiFont_);
    SetTextAlign(dc, TA_LEFT | TA_TOP | TA_NOUPDATECP);
    SetTextCharacterExtra(dc, 0);

    const UINT state = ListView_GetItemState(hwnd_, index, LVIS_SELECTED | LVIS_FOCUSED | LVIS_DROPHILITED);
    const bool selected = (state & LVIS_SELECTED) != 0;
    const bool dropTarget = (state & LVIS_DROPHILITED) != 0;
    const bool listFocused = GetFocus() == hwnd_;
    const bool ring = dropTarget || (listFocused && (state & LVIS_FOCUSED) != 0);

    // Hover draws no box; only selection and drag targets do.
    if (!backdrop_.paint(dc, bounds)) fillRect(dc, bounds, theme_.bg);
    COLORREF fill = theme_.bg;
    if (selected) {
        fill = blend(theme_.bg, theme_.accent, listFocused ? 7 : 4);
    } else if (dropTarget) {
        fill = blend(theme_.bg, theme_.accent, 12);
    }
    if (fill != theme_.bg || ring) {
        const int tint = dropTarget ? 65 : (ring ? 38 : (listFocused ? 22 : 15));
        const COLORREF edge = (ring || selected) ? blend(theme_.bg, theme_.accent, tint) : fill;
        roundRect(dc, bounds, metrics.cornerRadius, fill, edge, metrics.focusRingWidth);
    }

    const int image = wantsThumbnail(entry) && cache_.find(entry.path, entry.modified) != nullptr
        ? kImageBlank
        : typeImage(entry);
    const bool below = mode_ <= ViewMode::Medium; // name under the icon, otherwise beside it
    RECT art{};
    art.left = below ? icon.left + (icon.right - icon.left - iconPx_) / 2 : bounds.left + metrics.padding;
    art.top = below ? icon.top + (icon.bottom - icon.top - iconPx_) / 2
                    : bounds.top + (bounds.bottom - bounds.top - iconPx_) / 2;
    art.right = art.left + iconPx_;
    art.bottom = art.top + iconPx_;
    ImageList_Draw(modeIcons_, image, dc, art.left, art.top, ILD_TRANSPARENT);
    drawThumbnail(draw, art);

    const COLORREF faintTeal = blend(theme_.text, theme_.accent, 55);
    RECT text{bounds.left + metrics.padding, label.top, bounds.right - metrics.padding, label.bottom};
    if (!below) {
        text.left = art.right + metrics.padding;
        text.top = bounds.top;
        text.bottom = bounds.bottom;
    }
    if (backdrop_.active()) SetBkColor(dc, fill);
    SetBkMode(dc, backdrop_.active() ? OPAQUE : TRANSPARENT);
    SetTextColor(dc, !backdrop_.pro() && index == hotRow_ ? faintTeal : theme_.text);
    const std::wstring shown = displayName(entry);
    DrawTextW(dc, shown.c_str(), static_cast<int>(shown.size()), &text,
              DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX |
                  (below ? DT_CENTER | DT_TOP : DT_LEFT | DT_VCENTER));
    RestoreDC(dc, saved);
}

void FileList::drawMessage(HDC dc, const wchar_t* text, bool fill)
{
    RECT area{};
    GetClientRect(hwnd_, &area);
    if (mode_ == ViewMode::Details) {
        area.top += scaledMetrics(dpi_).listHeaderHeight;
    }
    const int saved = SaveDC(dc);
    if (fill && !backdrop_.paint(dc, area)) {
        fillRect(dc, area, theme_.bg);
    }
    SelectObject(dc, uiFont_);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, theme_.textMuted);
    DrawTextW(dc, text, -1, &area, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
    RestoreDC(dc, saved);
}

bool FileList::itemCell(int row, RECT& cell) const
{
    if (!ListView_GetItemRect(hwnd_, row, &cell, LVIR_BOUNDS)) {
        return false;
    }
    // Small icons and List report bounds that can be narrower than the column.
    if (mode_ == ViewMode::Small) {
        cell.right = cell.left + LOWORD(ListView_GetItemSpacing(hwnd_, TRUE));
    } else if (mode_ == ViewMode::List) {
        cell.right = cell.left + ListView_GetColumnWidth(hwnd_, 0);
    }
    return true;
}

void FileList::invalidateRow(int row)
{
    RECT rect{};
    if (row >= 0 && row < ListView_GetItemCount(hwnd_) && itemCell(row, rect)) {
        InvalidateRect(hwnd_, &rect, FALSE);
    }
}

void FileList::setHotRow(int row)
{
    if (backdrop_.pro()) return;
    if (row != hotRow_) {
        invalidateRow(hotRow_);
        hotRow_ = row;
        invalidateRow(hotRow_);
    }
}

void FileList::updateHotRow()
{
    if (backdrop_.pro()) return;
    POINT cursor{};
    GetCursorPos(&cursor);
    const bool over = WindowFromPoint(cursor) == hwnd_;
    ScreenToClient(hwnd_, &cursor);
    setHotRow(over ? rowAtClient(cursor) : -1);
}

void FileList::setHeaderHot(HWND header, int item)
{
    if (item == headerHot_) {
        return;
    }
    for (const int changed : {headerHot_, item}) {
        RECT rect{};
        if (changed >= 0 && Header_GetItemRect(header, changed, &rect)) {
            InvalidateRect(header, &rect, FALSE);
        }
    }
    headerHot_ = item;
}

void FileList::paintHeader(HWND header)
{
    PAINTSTRUCT paint{};
    const HDC screen = BeginPaint(header, &paint);
    RECT client{};
    GetClientRect(header, &client);
    const HDC dc = CreateCompatibleDC(screen);
    const HBITMAP buffer = CreateCompatibleBitmap(screen, client.right, client.bottom);
    const int saved = SaveDC(dc);
    SelectObject(dc, buffer);
    SetBkMode(dc, TRANSPARENT);

    const Metrics metrics = scaledMetrics(dpi_);
    const int line = metrics.focusRingWidth; // 1 px, scaled
    fillRect(dc, client, theme_.bg);
    for (int i = 0; i < colCount_; ++i) {
        RECT item{};
        if (!Header_GetItemRect(header, i, &item)) {
            continue;
        }
        // Keep one continuous canvas with the file rows. Only the label reacts.
        const COLORREF labelColor = i == headerPressed_ ? theme_.accent :
                                    i == headerHot_ ? theme_.text : theme_.textMuted;
        const RECT divider{item.right - line, item.top + metrics.padding, item.right,
                           item.bottom - metrics.padding};
        fillRect(dc, divider, blend(theme_.bg, theme_.border, 32));

        RECT text{item.left + (i == 0 ? scale(10) : metrics.padding), item.top,
                  item.right - metrics.padding, item.bottom};
        const bool right = kColumns[cols_[i]].format == LVCFMT_RIGHT;
        SetTextColor(dc, labelColor);
        if (cols_[i] == static_cast<int>(sortSpec_.column)) {
            // Chevron sits on the side opposite the text alignment, so the two never overlap.
            RECT arrow = text;
            if (right) {
                arrow.right = arrow.left + metrics.iconPixelSize;
                text.left = arrow.right;
            } else {
                arrow.left = arrow.right - metrics.iconPixelSize;
                text.right = arrow.left;
            }
            const HGDIOBJ old = SelectObject(dc, chevronFont_);
            SetTextColor(dc, theme_.accent);
            DrawTextW(dc, sortSpec_.direction == SortDirection::Asc ? L"\xE70E" : L"\xE70D", 1, &arrow,
                      DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
            SelectObject(dc, old);
            SetTextColor(dc, labelColor);
        }
        SelectObject(dc, uiFont_);
        DrawTextW(dc, columnTitle(cols_[i], folder_), -1, &text,
                  DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX |
                      (right ? DT_RIGHT : DT_LEFT));
    }
    // Anchor the fade to the viewport even if columns extend off screen.
    RECT visible{};
    GetClientRect(hwnd_, &visible);
    MapWindowPoints(hwnd_, header, reinterpret_cast<POINT*>(&visible), 2);
    const LONG left = (std::max)(client.left, visible.left);
    const LONG right = (std::min)(client.right, visible.right);
    const LONG fade = (std::min<LONG>)(scale(72), (right - left) / 3);
    const LONG y = client.bottom - line;
    fillRect(dc, {client.left, y, client.right, client.bottom}, theme_.bg);
    if (right > left) {
        const COLORREF ink = blend(theme_.bg, theme_.border, 60);
        fillRect(dc, {left + fade, y, right - fade, client.bottom}, ink);
        for (LONG i = 0; i < fade; ++i) {
            const int t = static_cast<int>(100 * i / fade);
            const auto color = blend(theme_.bg, ink, t * t * (300 - 2 * t) / 10000);
            fillRect(dc, {left + i, y, left + i + 1, client.bottom}, color);
            fillRect(dc, {right - i - 1, y, right - i, client.bottom}, color);
        }
    }

    BitBlt(screen, 0, 0, client.right, client.bottom, dc, 0, 0, SRCCOPY);
    RestoreDC(dc, saved);
    DeleteObject(buffer);
    DeleteDC(dc);
    EndPaint(header, &paint);
}

LRESULT CALLBACK FileList::headerProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                      UINT_PTR subclassId, DWORD_PTR refData)
{
    auto* self = reinterpret_cast<FileList*>(refData);
    switch (message) {
    case HDM_LAYOUT: {
        const LRESULT result = DefSubclassProc(hwnd, message, wParam, lParam);
        auto* layout = reinterpret_cast<HDLAYOUT*>(lParam);
        const int height = scaledMetrics(self->dpi_).listHeaderHeight;
        layout->pwpos->cy = height;
        layout->prc->top = height;
        return result;
    }
    case WM_ERASEBKGND:
        return 1; // paintHeader covers everything
    case WM_PAINT:
        self->paintHeader(hwnd);
        return 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN: {
        HDHITTESTINFO hit{};
        hit.pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        SendMessageW(hwnd, HDM_HITTEST, 0, reinterpret_cast<LPARAM>(&hit));
        const int item = hit.flags == HHT_ONHEADER ? hit.iItem : -1; // dividers don't highlight
        self->setHeaderHot(hwnd, item);
        if (message == WM_LBUTTONDOWN) {
            self->headerPressed_ = item;
            InvalidateRect(hwnd, nullptr, FALSE);
        } else {
            TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&track);
        }
        break;
    }
    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
        self->headerPressed_ = -1;
        InvalidateRect(hwnd, nullptr, FALSE);
        break;
    case WM_MOUSELEAVE:
        self->setHeaderHot(hwnd, -1);
        break;
    case WM_CONTEXTMENU: {
        POINT at{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        if (lParam == -1) {
            GetCursorPos(&at); // keyboard-invoked
        }
        self->showColumnMenu(at);
        return 0;
    }
    case WM_NCDESTROY:
        RemoveWindowSubclass(hwnd, &FileList::headerProc, subclassId);
        break;
    default:
        break;
    }
    return DefSubclassProc(hwnd, message, wParam, lParam);
}

void FileList::notifySelection()
{
    if (!onSelectionChanged) {
        return;
    }
    const int first = loadState_ == LoadState::Idle ? ListView_GetNextItem(hwnd_, -1, LVNI_SELECTED) : -1;
    const bool single = first >= 0 && ListView_GetNextItem(hwnd_, first, LVNI_SELECTED) < 0;
    const bool valid = single && static_cast<size_t>(first) < entries_.size();
    onSelectionChanged(valid ? &entries_[static_cast<size_t>(first)] : nullptr);
}

void FileList::setColumns(uint32_t mask)
{
    columnMask_ = (mask | 1u) & ((1u << kColumnCount) - 1); // Name stays
    if (hwnd_ != nullptr) {
        applyColumns();
    }
}

int FileList::positionOf(int id) const
{
    for (int i = 0; i < colCount_; ++i) {
        if (cols_[i] == id) {
            return i;
        }
    }
    return -1;
}

void FileList::applyColumns()
{
    static_assert(kColumnCount == kMaxColumns);
    endRename(false, false);
    for (int i = 0; i < colCount_; ++i) {
        colWidth_[cols_[i]] = ListView_GetColumnWidth(hwnd_, i);
    }
    if (colCount_ > 0 && mode_ != ViewMode::Details) {
        colWidth_[0] = nameWidth_; // Name is not at its Details width in the other views
    }
    while (ListView_DeleteColumn(hwnd_, 0)) {
    }
    colCount_ = 0;
    for (const int id : kOrder) {
        if ((columnMask_ & (1u << id)) == 0) {
            continue;
        }
        LVCOLUMNW column{};
        column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT | LVCF_SUBITEM;
        column.fmt = kColumns[id].format;
        column.cx = colWidth_[id] > 0 ? colWidth_[id] : scale(kColumns[id].width);
        column.pszText = const_cast<wchar_t*>(kColumns[id].title);
        column.iSubItem = colCount_;
        ListView_InsertColumn(hwnd_, colCount_, &column);
        cols_[colCount_++] = id;
    }
    if (mode_ == ViewMode::List) {
        ListView_SetColumnWidth(hwnd_, 0, scale(240));
    }
    headerHot_ = -1;
    headerPressed_ = -1;
    updateHeaderArrows();
    InvalidateRect(ListView_GetHeader(hwnd_), nullptr, FALSE);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void FileList::showColumnMenu(POINT screen)
{
    const HMENU menu = CreatePopupMenu();
    if (menu == nullptr) {
        return;
    }
    for (const int id : kOrder) {
        const UINT flags = MF_STRING | ((columnMask_ >> id) & 1u ? MF_CHECKED : 0) | (id == 0 ? MF_GRAYED : 0);
        AppendMenuW(menu, flags, static_cast<UINT_PTR>(id + 1), columnTitle(id, folder_));
    }
    const int chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screen.x, screen.y, 0, hwnd_, nullptr);
    DestroyMenu(menu);
    if (chosen > 0) {
        setColumns(columnMask_ ^ (1u << (chosen - 1)));
        if (onColumnsChanged) {
            onColumnsChanged(columnMask_);
        }
    }
}

std::wstring FileList::dimensionsText(const FileEntry& entry, bool read)
{
    if (entry.path.empty() || entry.isDirectory || (entry.attributes & FILE_ATTRIBUTE_VIRTUAL) != 0 ||
        !platform::hasImageExtension(entry.name)) {
        return {};
    }
    auto found = dims_.find(entry.path);
    if (found == dims_.end() || found->second.modified != entry.modified) {
        if (!read) {
            return {};
        }
        if (dims_.size() >= kDimsCacheMax) {
            dims_.clear(); // shortcut: flush all when full; use an LRU if big folders re-read too often
        }
        const platform::ImageSize size = platform::readImageSize(entry.path);
        found = dims_.insert_or_assign(entry.path, Dimensions{entry.modified, size.width, size.height}).first;
    }
    if (found->second.width == 0) {
        return {};
    }
    wchar_t buffer[32] = {};
    swprintf_s(buffer, L"%u x %u", found->second.width, found->second.height);
    return buffer;
}

void FileList::sortBy(int column)
{
    if (column < 0 || column >= colCount_ || cols_[column] == kDimensionsColumn) {
        return; // shortcut: no Dimensions sort, it would read every image header; sort by Size or Name instead
    }
    const auto clicked = static_cast<SortColumn>(cols_[column]);
    SortSpec spec{clicked, SortDirection::Asc, sortSpec_.foldersFirst};
    if (clicked == sortSpec_.column && sortSpec_.direction == SortDirection::Asc) {
        spec.direction = SortDirection::Desc;
    }
    applySort(spec);
}

void FileList::applySort(SortSpec spec)
{
    sortSpec_ = spec;
    hotRow_ = -1;
    arrange();
    // shortcut: selection is cleared on sort, since rows move; keep it by path if users miss it.
    ListView_SetItemState(hwnd_, -1, 0, LVIS_SELECTED);
    updateHeaderArrows();
    InvalidateRect(hwnd_, nullptr, FALSE);
    requestVisible();
    notifySelection();
    if (onSortChanged) {
        onSortChanged(sortSpec_);
    }
}

void FileList::arrange()
{
    if (hasHeaders_) {
        std::erase_if(entries_, [](const FileEntry& entry) { return entry.path.empty(); });
        hasHeaders_ = false;
    }
    sortEntries(entries_, sortSpec_);
    if (group_ != GroupBy::None && mode_ == ViewMode::Details && !entries_.empty()) {
        groupRows(entries_, group_, groupDirection_);
        hasHeaders_ = true;
    }
}

void FileList::setGroup(GroupBy by, SortDirection direction)
{
    if (hwnd_ == nullptr || (by == group_ && direction == groupDirection_)) {
        return;
    }
    group_ = by;
    groupDirection_ = direction;
    if (mode_ == ViewMode::Details) {
        regroup();
    }
}

void FileList::regroup()
{
    hotRow_ = -1;
    dropRow_ = -1;
    // Rows move, so the selection is cleared, as on sort.
    ListView_SetItemState(hwnd_, -1, 0, LVIS_SELECTED | LVIS_FOCUSED | LVIS_DROPHILITED);
    arrange();
    ListView_SetItemCountEx(hwnd_, static_cast<int>(entries_.size()), 0);
    InvalidateRect(hwnd_, nullptr, FALSE);
    requestVisible();
    notifySelection();
}

bool FileList::headerAtClient(POINT client) const
{
    if (!hasHeaders_) {
        return false;
    }
    LVHITTESTINFO info{};
    info.pt = client;
    return isHeader(ListView_SubItemHitTest(hwnd_, &info));
}

void FileList::deselectHeaders(int from, int to)
{
    for (int i = from; i <= to; ++i) {
        if (isHeader(i)) {
            ListView_SetItemState(hwnd_, i, 0, LVIS_SELECTED);
        }
    }
}

void FileList::updateHeaderArrows()
{
    const HWND header = ListView_GetHeader(hwnd_);
    const int current = static_cast<int>(sortSpec_.column);
    for (int i = 0; i < colCount_; ++i) {
        HDITEMW item{};
        item.mask = HDI_FORMAT;
        Header_GetItem(header, i, &item);
        item.fmt &= ~(HDF_SORTUP | HDF_SORTDOWN);
        if (cols_[i] == current) {
            item.fmt |= sortSpec_.direction == SortDirection::Asc ? HDF_SORTUP : HDF_SORTDOWN;
        }
        Header_SetItem(header, i, &item);
    }
}

// Up to 3 stacked icons, back to front, so the cursor carries what is being dragged.
HBITMAP FileList::dragImage(SIZE& size) const
{
    int images[3];
    bool dir[3];
    int count = 0;
    int folderImage = 0, fileImage = 0; // first image of each kind, 0 = none
    for (int row : selectedIndices()) {
        if (isHeader(row)) {
            continue;
        }
        const FileEntry& entry = entries_[static_cast<size_t>(row)];
        const int image = typeImage(entry);
        int& first = entry.isDirectory ? folderImage : fileImage;
        if (first == 0) {
            first = image;
        }
        if (count < 3) {
            dir[count] = entry.isDirectory;
            images[count++] = image;
        }
    }
    if (count == 0) {
        return nullptr;
    }
    // A mixed selection must look mixed even when its first three items are the same kind.
    if (folderImage != 0 && fileImage != 0 &&
        std::all_of(dir, dir + count, [&](bool d) { return d == dir[0]; })) {
        images[0] = dir[0] ? fileImage : folderImage;
    }

    const int px = dpi_ > 120 ? 48 : 32; // sizes that exist in assets/icons
    const int step = px / 4;
    const int side = px + (count - 1) * step;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = side;
    info.bmiHeader.biHeight = -side;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0); // starts transparent
    if (bitmap != nullptr) {
        for (int i = 0; i < count; ++i) { // back to front
            if (HICON icon = IconPack::load(packName(images[i]), px)) {
                blendIcon(static_cast<uint32_t*>(bits), side, icon, px, i * step, i * step);
                DestroyIcon(icon);
            }
        }
        size = {side, side};
    }
    return bitmap;
}

void FileList::beginDrag(int item)
{
    if (isRecycleBin(folder_) || isThisPc(folder_)) {
        return;
    }
    if (loadState_ != LoadState::Idle) {
        return;
    }
    // Dragging an unselected row drags just that row, as Explorer does.
    if (item >= 0 && (ListView_GetItemState(hwnd_, item, LVIS_SELECTED) & LVIS_SELECTED) == 0) {
        ListView_SetItemState(hwnd_, -1, 0, LVIS_SELECTED);
        ListView_SetItemState(hwnd_, item, LVIS_SELECTED, LVIS_SELECTED);
    }
    const std::vector<Path> paths = selectedPaths();
    if (paths.empty()) {
        return;
    }
    dragging_ = true;
    SIZE imageSize{};
    HBITMAP image = dragImage(imageSize); // before the call: argument order is unspecified
    const DWORD effect = platform::DragSource::startDrag(paths, image, imageSize);
    dragging_ = false;
    setDropRow(-1);
    if (onDragFinished) {
        onDragFinished(effect);
    }
}

void FileList::releaseDropTarget()
{
    if (dropTarget_ != nullptr) {
        dropTarget_->detach();
        dropTarget_->Release();
        dropTarget_ = nullptr;
    }
}

int FileList::folderRowAt(POINT screen) const
{
    if (loadState_ != LoadState::Idle) {
        return -1;
    }
    POINT client = screen;
    ScreenToClient(hwnd_, &client);
    LVHITTESTINFO info{};
    info.pt = client;
    const int row = ListView_HitTest(hwnd_, &info);
    if (row < 0 || (info.flags & LVHT_ONITEM) == 0 || static_cast<size_t>(row) >= entries_.size()) {
        return -1;
    }
    return entries_[static_cast<size_t>(row)].isDirectory ? row : -1;
}

void FileList::setDropRow(int row)
{
    if (row == dropRow_) {
        return;
    }
    if (dropRow_ >= 0) {
        ListView_SetItemState(hwnd_, dropRow_, 0, LVIS_DROPHILITED);
    }
    dropRow_ = row;
    if (dropRow_ >= 0) {
        ListView_SetItemState(hwnd_, dropRow_, LVIS_DROPHILITED, LVIS_DROPHILITED);
    }
}

int FileList::rowAtClient(POINT client) const
{
    LVHITTESTINFO info{};
    info.pt = client;
    const int row = mode_ == ViewMode::Details ? ListView_SubItemHitTest(hwnd_, &info)
                                               : ListView_HitTest(hwnd_, &info);
    if (row < 0 || (info.flags & LVHT_ONITEM) == 0 || static_cast<size_t>(row) >= entries_.size() ||
        isHeader(row)) {
        return -1;
    }
    return row;
}

void FileList::activateAt(POINT client)
{
    if (loadState_ != LoadState::Idle) {
        return; // these rows are not the folder being opened
    }
    const int row = rowAtClient(client);
    if (row < 0) {
        return; // empty space does nothing
    }
    ListView_SetItemState(hwnd_, -1, 0, LVIS_SELECTED);
    ListView_SetItemState(hwnd_, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    activateSelected(); // the same path Enter uses
}

void FileList::openInNewTabAt(POINT client)
{
    if (loadState_ != LoadState::Idle) {
        return;
    }
    const int row = rowAtClient(client);
    if (row >= 0 && entries_[static_cast<size_t>(row)].isDirectory && onOpenInNewTab) {
        onOpenInNewTab(entries_[static_cast<size_t>(row)]);
    }
}

bool FileList::showContextMenu(POINT screen)
{
    if (loadState_ != LoadState::Idle || !onContextMenu) {
        return true;
    }
    int row = -1;
    if (screen.x == -1 && screen.y == -1) { // Shift+F10 or the Menu key
        row = ListView_GetNextItem(hwnd_, -1, LVNI_FOCUSED | LVNI_SELECTED);
        if (row < 0) {
            row = ListView_GetNextItem(hwnd_, -1, LVNI_SELECTED);
        }
        RECT item{};
        if (row >= 0) {
            ListView_EnsureVisible(hwnd_, row, FALSE);
            ListView_GetItemRect(hwnd_, row, &item, LVIR_LABEL);
        }
        screen = {item.left, item.bottom};
        ClientToScreen(hwnd_, &screen);
    } else {
        POINT client = screen;
        ScreenToClient(hwnd_, &client);
        RECT area;
        GetClientRect(hwnd_, &area);
        if (!PtInRect(&area, client)) {
            return false;
        }
        row = rowAtClient(client);
        if (row < 0) {
            ListView_SetItemState(hwnd_, -1, 0, LVIS_SELECTED);
        } else if (!(ListView_GetItemState(hwnd_, row, LVIS_SELECTED) & LVIS_SELECTED)) {
            ListView_SetItemState(hwnd_, -1, 0, LVIS_SELECTED);
            ListView_SetItemState(hwnd_, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        }
    }
    onContextMenu(screen, row >= 0 ? &entries_[static_cast<size_t>(row)] : nullptr);
    return true;
}

void FileList::activateSelected()
{
    if (loadState_ != LoadState::Idle) {
        return;
    }
    int index = ListView_GetNextItem(hwnd_, -1, LVNI_FOCUSED | LVNI_SELECTED);
    if (index < 0) {
        index = ListView_GetNextItem(hwnd_, -1, LVNI_SELECTED);
    }
    if (index >= 0 && onActivate) {
        onActivate(entries_[static_cast<size_t>(index)]);
    }
}

LRESULT CALLBACK FileList::subclassProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                        UINT_PTR subclassId, DWORD_PTR refData)
{
    auto* self = reinterpret_cast<FileList*>(refData);
    if (LRESULT handled = 0; self->handleRenameMessage(message, wParam, lParam, handled)) {
        return handled;
    }
    switch (message) {
    case WM_ERASEBKGND:
        // Do not flash a solid colour on the screen before the composite.
        // Preserve the native erase path for offscreen buffers and plain lists.
        if (self->backdrop_.active() && GetObjectType(reinterpret_cast<HDC>(wParam)) == OBJ_DC)
            return 1;
        break;
    case WM_PAINT: {
        // Capture before the list's BeginPaint validates the update region.
        HRGN region = self->backdrop_.active() && self->mode_ != ViewMode::Details
            ? CreateRectRgn(0, 0, 0, 0) : nullptr;
        if (region && GetUpdateRgn(hwnd, region, FALSE) <= NULLREGION) {
            DeleteObject(region);
            region = nullptr;
        }
        HRGN outer = self->paintRegion_;
        self->paintRegion_ = region;
        const LRESULT painted = DefSubclassProc(hwnd, message, wParam, lParam);
        self->paintRegion_ = outer;
        if (region) DeleteObject(region);
        return painted;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK:
        // A click on a group header does nothing: no selection change, no drag.
        if (self->headerAtClient({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)})) {
            SetFocus(hwnd);
            return 0;
        }
        break;
    case WM_MOUSEMOVE: {
        // Pro reads the pointer for parallax on its own clock. A passive
        // mouse move must not start either custom or native hot-item drawing.
        // Captured moves and pressed buttons still go to the native list.
        if (self->backdrop_.pro()) {
            constexpr WPARAM buttons=MK_LBUTTON|MK_RBUTTON|MK_MBUTTON|MK_XBUTTON1|MK_XBUTTON2;
            if (!(wParam & buttons) && GetCapture()!=hwnd) return 0;
            break;
        }
        self->setHotRow(self->rowAtClient({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)}));
        TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd, 0};
        TrackMouseEvent(&track);
        break;
    }
    case WM_SETREDRAW: {
        self->redrawSuspended_ = wParam == FALSE;
        const LRESULT result = DefSubclassProc(hwnd, message, wParam, lParam);
        if (wParam != FALSE) {
            self->updateHotRow();
            RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE);
        }
        return result;
    }
    case WM_MOUSELEAVE:
        self->setHotRow(-1);
        break;
    case WM_TIMER:
        if (wParam == Backdrop::timer) {
            self->animateFrame();
            return 0;
        }
        break;
    case WM_MOUSEWHEEL:
    case WM_VSCROLL:
    case WM_HSCROLL: {
        // Scrolling moves rows under a still cursor.
        const LRESULT scrolled = DefSubclassProc(hwnd, message, wParam, lParam);
        if (message == WM_HSCROLL) {
            if (HWND header = ListView_GetHeader(hwnd)) InvalidateRect(header, nullptr, FALSE);
        }
        self->updateHotRow();
        self->positionEdit();
        return scrolled;
    }
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(hwnd, nullptr, FALSE); // selection color depends on focus
        break;
    case WM_KEYDOWN:
        if (wParam == VK_RETURN) {
            self->activateSelected();
            return 0;
        }
        if (wParam == VK_BACK) {
            if (self->onUp) {
                self->onUp();
            }
            return 0;
        }
        if (wParam == VK_F3) {
            if (self->onTogglePreview) {
                self->onTogglePreview();
            }
            return 0;
        }
        if (wParam == 'A' && GetKeyState(VK_CONTROL) < 0) {
            ListView_SetItemState(hwnd, -1, LVIS_SELECTED, LVIS_SELECTED);
            return 0;
        }
        if (self->hasHeaders_ && (wParam == VK_UP || wParam == VK_DOWN || wParam == VK_HOME ||
                                  wParam == VK_PRIOR || wParam == VK_NEXT)) {
            const LRESULT moved = DefSubclassProc(hwnd, message, wParam, lParam);
            const int focused = ListView_GetNextItem(hwnd, -1, LVNI_FOCUSED);
            if (self->isHeader(focused)) {
                // One more step gets past it: groups are never empty. Row 0 can only go down.
                const bool up = (wParam == VK_UP || wParam == VK_PRIOR) && focused > 0;
                DefSubclassProc(hwnd, message, up ? VK_UP : VK_DOWN, lParam);
            }
            return moved;
        }
        break;
    case WM_CONTEXTMENU:
        if (reinterpret_cast<HWND>(wParam) != hwnd) {
            return 0; // the column header
        }
        if (self->showContextMenu({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)})) {
            return 0;
        }
        break; // the scrollbar keeps its own menu
    case WM_MBUTTONUP:
        self->openInNewTabAt({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
        return 0;
    case WM_XBUTTONUP: {
        const WORD button = GET_XBUTTON_WPARAM(wParam);
        if (button == XBUTTON1 && self->onBack) {
            self->onBack();
        } else if (button == XBUTTON2 && self->onForward) {
            self->onForward();
        }
        return TRUE;
    }
    case WM_CHAR:
        // Swallow the characters our keys produce so the list doesn't beep or type-search them.
        if (wParam == L'\r' || wParam == L'\b' || wParam == 0x01) {
            return 0;
        }
        if (wParam >= L' ') {
            const ULONGLONG now = GetTickCount64();
            if (now - self->typedAt_ > 1000) {
                self->typed_.clear();
            }
            self->typedAt_ = now;
            self->typed_ += static_cast<wchar_t>(wParam);
        }
        break;
    case WM_NCDESTROY:
        self->backdrop_.configure(hwnd, {});
        self->releaseDropTarget();
        DeleteObject(self->editBrush_); // the edit child is already gone
        self->editBrush_ = nullptr;
        self->edit_ = nullptr;
        RemoveWindowSubclass(hwnd, &FileList::subclassProc, subclassId);
        self->hwnd_ = nullptr;
        ImageList_Destroy(self->icons_);
        ImageList_Destroy(self->spacer_);
        ImageList_Destroy(self->wideSpacer_);
        self->wideSpacer_ = nullptr;
        if (self->modeIcons_ != nullptr) {
            ImageList_Destroy(self->modeIcons_);
        }
        self->spacer_ = nullptr;
        self->modeIcons_ = nullptr;
        DeleteObject(self->uiFont_);
        DeleteObject(self->chevronFont_);
        self->icons_ = nullptr;
        self->uiFont_ = nullptr;
        self->chevronFont_ = nullptr;
        break;
    default:
        break;
    }
    return DefSubclassProc(hwnd, message, wParam, lParam);
}

} // namespace fc::ui