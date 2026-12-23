#include "platform/drop_target.hpp"
#include "platform/messages.hpp"

#include <shellapi.h>
#include <shlobj.h>

#include <string>
#include <utility>

namespace fc::platform {
    namespace {

// Right-button drop: Copy here / Move here / Cancel, as in Explorer. NONE if cancelled.
DWORD askDropEffect(HWND owner, POINTL point, DWORD allowed)
{
    HMENU menu = CreatePopupMenu();
    if (menu == nullptr) {
        return DROPEFFECT_NONE;
    }
    AppendMenuW(menu, MF_STRING | ((allowed & DROPEFFECT_COPY) != 0 ? 0u : MF_GRAYED), 1, L"Copy here");
    AppendMenuW(menu, MF_STRING | ((allowed & DROPEFFECT_MOVE) != 0 ? 0u : MF_GRAYED), 2, L"Move here");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 3, L"Cancel");
    SetForegroundWindow(GetAncestor(owner, GA_ROOT)); // so a click elsewhere closes the menu
    DropMenu popup{menu, {point.x, point.y}};
    const int id = static_cast<int>(SendMessageW(GetAncestor(owner, GA_ROOT), WM_FC_DROP_MENU, 0,
                                                  reinterpret_cast<LPARAM>(&popup)));
    if (!popup.handled) { DestroyMenu(menu); return DROPEFFECT_NONE; }
    return id == 1 ? DROPEFFECT_COPY : id == 2 ? DROPEFFECT_MOVE : DROPEFFECT_NONE;
}

} // namespace

DropTarget* DropTarget::create()
{
    return new DropTarget();
}

Result<void> DropTarget::attach(HWND hwnd)
{
    const HRESULT hr = RegisterDragDrop(hwnd, this);
    if (FAILED(hr)) {
        return Fail(ErrorCode::IoError, L"RegisterDragDrop failed", static_cast<unsigned long>(hr));
    }
    hwnd_ = hwnd;
    return Ok();
}

void DropTarget::detach()
{
    if (hwnd_ != nullptr) {
        RevokeDragDrop(hwnd_);
        hwnd_ = nullptr;
    }
    onOver = nullptr;
    onLeave = nullptr;
    onDrop = nullptr;
}

HRESULT DropTarget::QueryInterface(REFIID riid, void** object)
{
    if (object == nullptr) {
        return E_POINTER;
    }
    if (riid == __uuidof(IUnknown) || riid == __uuidof(IDropTarget)) {
        *object = static_cast<IDropTarget*>(this);
        AddRef();
        return S_OK;
    }
    *object = nullptr;
    return E_NOINTERFACE;
}

ULONG DropTarget::AddRef()
{
    return ++refs_;
}

ULONG DropTarget::Release()
{
    const ULONG remaining = --refs_;
    if (remaining == 0) {
        delete this;
    }
    return remaining;
}

bool DropTarget::readPaths(IDataObject* data)
{
    paths_.clear();
    if (data == nullptr) {
        return false;
    }
    FORMATETC format{static_cast<CLIPFORMAT>(CF_HDROP), nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    STGMEDIUM medium{};
    if (FAILED(data->GetData(&format, &medium))) {
        return false;
    }
    if (medium.tymed == TYMED_HGLOBAL) {
        const HDROP drop = reinterpret_cast<HDROP>(medium.hGlobal);
        const UINT count = DragQueryFileW(drop, 0xFFFFFFFFu, nullptr, 0);
        for (UINT i = 0; i < count; ++i) {
            const UINT length = DragQueryFileW(drop, i, nullptr, 0);
            std::wstring path(length, L'\0');
            DragQueryFileW(drop, i, path.data(), length + 1);
            paths_.push_back(std::move(path));
        }
    }
    ReleaseStgMedium(&medium);
    return !paths_.empty();
}

DWORD DropTarget::chooseEffect(DWORD keyState, DWORD allowed) const
{
    DWORD wanted = defaultEffect_;
    if ((keyState & MK_SHIFT) != 0) {
        wanted = DROPEFFECT_MOVE;
    } else if ((keyState & MK_CONTROL) != 0) {
        wanted = DROPEFFECT_COPY;
    }
    if ((wanted & allowed) != 0) {
        return wanted;
    }
    if ((allowed & DROPEFFECT_COPY) != 0) {
        return DROPEFFECT_COPY;
    }
    if ((allowed & DROPEFFECT_MOVE) != 0) {
        return DROPEFFECT_MOVE;
    }
    return DROPEFFECT_NONE;
}

void DropTarget::update(DWORD keyState, POINTL point, DWORD* effect)
{
    if (!hasFiles_) {
        *effect = DROPEFFECT_NONE;
        return;
    }
    const bool allowed = !onOver || onOver(POINT{point.x, point.y});
    *effect = allowed ? chooseEffect(keyState, *effect) : DROPEFFECT_NONE;
}

HRESULT DropTarget::DragEnter(IDataObject* data, DWORD keyState, POINTL point, DWORD* effect)
{
    rightDrag_ = (keyState & MK_RBUTTON) != 0;
    hasFiles_ = readPaths(data);
    update(keyState, point, effect);
    if (helper_ == nullptr && data != nullptr) { // only while a drag is over us; without it just no image
        CoCreateInstance(CLSID_DragDropHelper, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&helper_));
    }
    if (helper_ != nullptr && data != nullptr) {
        POINT screen{point.x, point.y};
        helper_->DragEnter(hwnd_, data, &screen, *effect);
    }
    return S_OK;
}

HRESULT DropTarget::DragOver(DWORD keyState, POINTL point, DWORD* effect)
{
    rightDrag_ = rightDrag_ || (keyState & MK_RBUTTON) != 0;
    update(keyState, point, effect);
    if (helper_ != nullptr) {
        POINT screen{point.x, point.y};
        helper_->DragOver(&screen, *effect);
    }
    return S_OK;
}

HRESULT DropTarget::DragLeave()
{
    if (helper_ != nullptr) {
        helper_->DragLeave();
        helper_->Release();
        helper_ = nullptr;
    }
    hasFiles_ = false;
    paths_.clear();
    if (onLeave) {
        onLeave();
    }
    return S_OK;
}

HRESULT DropTarget::Drop(IDataObject* data, DWORD keyState, POINTL point, DWORD* effect)
{
    const DWORD allowed = *effect;
    if (!hasFiles_) {
        hasFiles_ = readPaths(data);
    }
    update(keyState, point, effect);
    DWORD chosen = *effect;
    if (helper_ != nullptr && data != nullptr) { // before onDrop, so the image is gone before any dialog
        POINT screen{point.x, point.y};
        helper_->Drop(data, &screen, *effect);
    }
    if (helper_ != nullptr) {
        helper_->Release();
        helper_ = nullptr;
    }

    std::vector<Path> paths = std::move(paths_);
    paths_.clear();
    hasFiles_ = false;
    if (onLeave) {
        onLeave();
    }
    if (chosen != DROPEFFECT_NONE && (rightDrag_ || (keyState & MK_RBUTTON) != 0)) {
        chosen = askDropEffect(hwnd_, point, allowed);
    }
    rightDrag_ = false;
    if (chosen != DROPEFFECT_NONE && !paths.empty() && onDrop) {
        onDrop(std::move(paths), chosen, POINT{point.x, point.y});
    }
    // We perform moves ourselves, so report Copy: a source that sees Move would delete the originals.
    *effect = chosen == DROPEFFECT_MOVE ? DROPEFFECT_COPY : chosen;
    return S_OK;
}

} // namespace fc::platform
