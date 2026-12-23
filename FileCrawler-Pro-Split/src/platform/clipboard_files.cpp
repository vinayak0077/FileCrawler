#include "platform/clipboard_files.hpp"

#include <shellapi.h>
#include <shlobj.h>

#include <cwchar>
#include <utility>

namespace fc::platform {

namespace {

UINT dropEffectFormat()
{
    static const UINT format = RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT);
    return format;
}

} // namespace

bool setClipboardFiles(HWND owner, const std::vector<Path>& paths, bool cut)
{
    if (paths.empty()) {
        return false;
    }
    size_t chars = 1; // the final extra null
    for (const Path& path : paths) {
        chars += path.size() + 1;
    }
    HGLOBAL list = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DROPFILES) + chars * sizeof(wchar_t));
    HGLOBAL effect = GlobalAlloc(GMEM_MOVEABLE, sizeof(DWORD));
    auto* header = list != nullptr ? static_cast<DROPFILES*>(GlobalLock(list)) : nullptr;
    auto* value = effect != nullptr ? static_cast<DWORD*>(GlobalLock(effect)) : nullptr;
    const bool built = header != nullptr && value != nullptr;
    if (built) {
        header->pFiles = sizeof(DROPFILES);
        header->fWide = TRUE;
        auto* out = reinterpret_cast<wchar_t*>(reinterpret_cast<BYTE*>(header) + sizeof(DROPFILES));
        for (const Path& path : paths) {
            wmemcpy(out, path.c_str(), path.size());
            out += path.size() + 1; // the block is zero-filled, so each name ends with a null
        }
        *value = cut ? DROPEFFECT_MOVE : DROPEFFECT_COPY;
    }
    if (header != nullptr) {
        GlobalUnlock(list);
    }
    if (value != nullptr) {
        GlobalUnlock(effect);
    }

    bool done = false;
    if (built && OpenClipboard(owner)) {
        EmptyClipboard();
        if (SetClipboardData(CF_HDROP, list) != nullptr) { // the clipboard owns a block it accepted
            list = nullptr;
            done = true;
            if (SetClipboardData(dropEffectFormat(), effect) != nullptr) {
                effect = nullptr;
            }
        }
        CloseClipboard();
    }
    if (list != nullptr) {
        GlobalFree(list);
    }
    if (effect != nullptr) {
        GlobalFree(effect);
    }
    return done;
}

bool getClipboardFiles(HWND owner, std::vector<Path>& paths, bool& cut)
{
    paths.clear();
    cut = false;
    if (!IsClipboardFormatAvailable(CF_HDROP) || !OpenClipboard(owner)) {
        return false;
    }
    if (const HANDLE data = GetClipboardData(CF_HDROP)) {
        const HDROP drop = static_cast<HDROP>(data);
        const UINT count = DragQueryFileW(drop, 0xFFFFFFFFu, nullptr, 0);
        for (UINT i = 0; i < count; ++i) {
            const UINT length = DragQueryFileW(drop, i, nullptr, 0);
            Path path(length, L'\0');
            DragQueryFileW(drop, i, path.data(), length + 1);
            paths.push_back(std::move(path));
        }
    }
    if (const HANDLE effect = GetClipboardData(dropEffectFormat())) {
        if (const auto* value = static_cast<const DWORD*>(GlobalLock(effect))) {
            cut = (*value & DROPEFFECT_MOVE) != 0;
            GlobalUnlock(effect);
        }
    }
    CloseClipboard();
    return !paths.empty();
}

void clearClipboardFiles(HWND owner, DWORD expectedSequence)
{
    if (IsClipboardFormatAvailable(CF_HDROP) && OpenClipboard(owner)) {
        if (!expectedSequence || GetClipboardSequenceNumber() == expectedSequence) EmptyClipboard();
        CloseClipboard();
    }
}

} // namespace fc::platform