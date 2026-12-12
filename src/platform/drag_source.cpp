#include "platform/drag_source.hpp"

#include <shlobj.h>
#include <shellapi.h>

#include <utility>

namespace fc::platform {

namespace {

constexpr CLIPFORMAT kHdrop = static_cast<CLIPFORMAT>(CF_HDROP);

bool isSupported(const FORMATETC* format)
{
    return format != nullptr && format->cfFormat == kHdrop &&
           (format->tymed & TYMED_HGLOBAL) != 0 && format->dwAspect == DVASPECT_CONTENT;
}

} // namespace

DragSource::DragSource(std::vector<Path> paths) : paths_(std::move(paths)) {}

DWORD DragSource::startDrag(const std::vector<Path>& paths)
{
    if (paths.empty()) {
        return DROPEFFECT_NONE;
    }
    auto* source = new DragSource(paths);
    DWORD effect = DROPEFFECT_NONE;
    const HRESULT hr = SHDoDragDrop(nullptr, static_cast<IDataObject*>(source),
                                    static_cast<IDropSource*>(source),
                                    DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK, &effect);
    source->Release();
    return hr == DRAGDROP_S_DROP ? effect : DROPEFFECT_NONE;
}

HRESULT DragSource::QueryInterface(REFIID riid, void** object)
{
    if (object == nullptr) {
        return E_POINTER;
    }
    if (riid == __uuidof(IUnknown) || riid == __uuidof(IDropSource)) {
        *object = static_cast<IDropSource*>(this);
    } else if (riid == __uuidof(IDataObject)) {
        *object = static_cast<IDataObject*>(this);
    } else {
        *object = nullptr;
        return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
}

ULONG DragSource::AddRef()
{
    return ++refs_;
}

ULONG DragSource::Release()
{
    const ULONG remaining = --refs_;
    if (remaining == 0) {
        delete this;
    }
    return remaining;
}

HRESULT DragSource::QueryContinueDrag(BOOL escapePressed, DWORD keyState)
{
    if (escapePressed) {
        return DRAGDROP_S_CANCEL;
    }
    if ((keyState & MK_LBUTTON) == 0) {
        return DRAGDROP_S_DROP;
    }
    return S_OK;
}

HRESULT DragSource::GiveFeedback(DWORD)
{
    return DRAGDROP_S_USEDEFAULTCURSORS;
}

HGLOBAL DragSource::buildDropFiles() const
{
    size_t chars = 1; // final extra null
    for (const Path& path : paths_) {
        chars += path.size() + 1;
    }
    const SIZE_T bytes = sizeof(DROPFILES) + chars * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes);
    if (memory == nullptr) {
        return nullptr;
    }
    auto* drop = static_cast<DROPFILES*>(GlobalLock(memory));
    if (drop == nullptr) {
        GlobalFree(memory);
        return nullptr;
    }
    drop->pFiles = static_cast<DWORD>(sizeof(DROPFILES));
    drop->fWide = TRUE;
    auto* out = reinterpret_cast<wchar_t*>(reinterpret_cast<BYTE*>(drop) + sizeof(DROPFILES));
    for (const Path& path : paths_) {
        path.copy(out, path.size());
        out[path.size()] = L'\0';
        out += path.size() + 1;
    }
    GlobalUnlock(memory);
    return memory;
}

HRESULT DragSource::GetData(FORMATETC* format, STGMEDIUM* medium)
{
    if (medium == nullptr) {
        return E_POINTER;
    }
    if (!isSupported(format)) {
        return DV_E_FORMATETC;
    }
    HGLOBAL memory = buildDropFiles();
    if (memory == nullptr) {
        return E_OUTOFMEMORY;
    }
    *medium = STGMEDIUM{};
    medium->tymed = TYMED_HGLOBAL;
    medium->hGlobal = memory;
    medium->pUnkForRelease = nullptr;
    return S_OK;
}

HRESULT DragSource::GetDataHere(FORMATETC*, STGMEDIUM*)
{
    return E_NOTIMPL;
}

HRESULT DragSource::QueryGetData(FORMATETC* format)
{
    return isSupported(format) ? S_OK : DV_E_FORMATETC;
}

HRESULT DragSource::GetCanonicalFormatEtc(FORMATETC*, FORMATETC* out)
{
    if (out != nullptr) {
        out->ptd = nullptr;
    }
    return E_NOTIMPL;
}

HRESULT DragSource::SetData(FORMATETC*, STGMEDIUM*, BOOL)
{
    return E_NOTIMPL;
}

HRESULT DragSource::EnumFormatEtc(DWORD direction, IEnumFORMATETC** result)
{
    if (result == nullptr) {
        return E_POINTER;
    }
    if (direction != DATADIR_GET) {
        return E_NOTIMPL;
    }
    FORMATETC format{kHdrop, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    return SHCreateStdEnumFmtEtc(1, &format, result);
}

HRESULT DragSource::DAdvise(FORMATETC*, DWORD, IAdviseSink*, DWORD*)
{
    return OLE_E_ADVISENOTSUPPORTED;
}

HRESULT DragSource::DUnadvise(DWORD)
{
    return OLE_E_ADVISENOTSUPPORTED;
}

HRESULT DragSource::EnumDAdvise(IEnumSTATDATA**)
{
    return OLE_E_ADVISENOTSUPPORTED;
}

} // namespace fc::platform
