// Windows headers first: knownfolders.h and shobjidl.h need windows.h included before them.
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <knownfolders.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>
#include <utility>

#include "platform/recycle_bin_reader.hpp"

namespace fc::platform {

namespace {

using Microsoft::WRL::ComPtr;

// Shell property keys, defined here so no propsys/propkey import library is needed.
// Recycle Bin columns live under FMTID_Displaced.
constexpr PROPERTYKEY kDeletedFrom = {
    {0x9B174B33, 0x40FF, 0x11D2, {0xA2, 0x7E, 0x00, 0xC0, 0x4F, 0xC3, 0x08, 0x71}}, 2};
constexpr PROPERTYKEY kDateDeleted = {
    {0x9B174B33, 0x40FF, 0x11D2, {0xA2, 0x7E, 0x00, 0xC0, 0x4F, 0xC3, 0x08, 0x71}}, 3};
// System.Size
constexpr PROPERTYKEY kSize = {
    {0xB725F130, 0x47EF, 0x101A, {0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC}}, 12};

// Shell strings are allocated with CoTaskMemAlloc.
std::wstring takeString(PWSTR text)
{
    std::wstring result = text != nullptr ? text : L"";
    CoTaskMemFree(text);
    return result;
}

bool readEntry(IShellItem* item, fc::FileEntry& entry)
{
    PWSTR display = nullptr;
    if (FAILED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &display))) {
        return false;
    }
    entry.name = takeString(display);

    SFGAOF flags = 0;
    item->GetAttributes(SFGAO_FOLDER | SFGAO_STREAM, &flags); // S_FALSE only means some bits are clear
    entry.isDirectory = (flags & SFGAO_FOLDER) != 0 && (flags & SFGAO_STREAM) == 0; // a .zip is a file

    std::wstring origin;
    ComPtr<IShellItem2> item2;
    if (SUCCEEDED(item->QueryInterface(IID_PPV_ARGS(&item2)))) {
        PWSTR from = nullptr;
        if (SUCCEEDED(item2->GetString(kDeletedFrom, &from))) {
            origin = takeString(from);
        }
        FILETIME deleted{};
        if (SUCCEEDED(item2->GetFileTime(kDateDeleted, &deleted))) {
            entry.modified = (static_cast<uint64_t>(deleted.dwHighDateTime) << 32) | deleted.dwLowDateTime;
        }
        ULONGLONG size = 0;
        if (!entry.isDirectory && SUCCEEDED(item2->GetUInt64(kSize, &size))) {
            entry.size = size;
        }
    }
    while (!origin.empty() && origin.back() == L'\\') {
        origin.pop_back();
    }
    // The original full path: the list shows its folder in the Type column. It is never opened or passed to file operations.
    entry.path = origin + L'\\' + entry.name;
    // VIRTUAL marks a Recycle Bin item for the list (no thumbnail, no drag, no rename).
    entry.attributes = FILE_ATTRIBUTE_VIRTUAL | (entry.isDirectory ? FILE_ATTRIBUTE_DIRECTORY : 0);
    return true;
}

fc::Result<fc::Listing> enumerate()
{
    ComPtr<IShellItem> bin;
    ComPtr<IEnumShellItems> items;
    HRESULT hr = SHGetKnownFolderItem(FOLDERID_RecycleBinFolder, KF_FLAG_DEFAULT, nullptr, IID_PPV_ARGS(&bin));
    if (SUCCEEDED(hr)) {
        hr = bin->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&items));
    }
    if (FAILED(hr)) {
        return Fail(ErrorCode::IoError, L"Cannot read the Recycle Bin", static_cast<unsigned long>(hr));
    }

    fc::Listing listing;
    listing.folder = kRecycleBinPath;
    ComPtr<IShellItem> item;
    ULONG fetched = 0;
    while (items->Next(1, &item, &fetched) == S_OK) {
        fc::FileEntry entry;
        if (readEntry(item.Get(), entry)) {
            listing.entries.push_back(std::move(entry));
        }
        item.Reset();
    }
    return Ok(std::move(listing));
}

} // namespace

fc::Result<fc::Listing> readRecycleBin()
{
    // Shell folders want an apartment, and the load runs on a fresh thread. S_FALSE still needs its Uninitialize.
    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    auto result = enumerate(); // every COM pointer is released inside enumerate()
    if (SUCCEEDED(init)) {
        CoUninitialize();
    }
    return result;
}

} // namespace fc::platform
