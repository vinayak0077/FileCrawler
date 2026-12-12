#include "platform/drop_target.hpp"

#include <shellapi.h>

#include <string>
#include <utility>

namespace fc::platform {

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
    hasFiles_ = readPaths(data);
    update(keyState, point, effect);
    return S_OK;
}

HRESULT DropTarget::DragOver(DWORD keyState, POINTL point, DWORD* effect)
{
    update(keyState, point, effect);
    return S_OK;
}

HRESULT DropTarget::DragLeave()
{
    hasFiles_ = false;
    paths_.clear();
    if (onLeave) {
        onLeave();
    }
    return S_OK;
}

HRESULT DropTarget::Drop(IDataObject* data, DWORD keyState, POINTL point, DWORD* effect)
{
    if (!hasFiles_) {
        hasFiles_ = readPaths(data);
    }
    update(keyState, point, effect);
    const DWORD chosen = *effect;

    std::vector<Path> paths = std::move(paths_);
    paths_.clear();
    hasFiles_ = false;
    if (onLeave) {
        onLeave();
    }
    if (chosen != DROPEFFECT_NONE && !paths.empty() && onDrop) {
        onDrop(std::move(paths), chosen, POINT{point.x, point.y});
    }
    // We perform moves ourselves, so report Copy: a source that sees Move would delete the originals.
    if (chosen == DROPEFFECT_MOVE) {
        *effect = DROPEFFECT_COPY;
    }
    return S_OK;
}

} // namespace fc::platform
