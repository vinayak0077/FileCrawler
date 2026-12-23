#include "platform/drag_source.hpp"

#include <shlobj.h>
#include <shellapi.h>

#include <cstring>
#include <utility>

namespace fc::platform {

namespace {

constexpr CLIPFORMAT kHdrop = static_cast<CLIPFORMAT>(CF_HDROP);

bool isSupported(const FORMATETC* format)
{
    return format != nullptr && format->cfFormat == kHdrop &&
           (format->tymed & TYMED_HGLOBAL) != 0 && format->dwAspect == DVASPECT_CONTENT;
}

// Copies an HGLOBAL medium, the only kind the drag helper stores. CopyStgMedium would pull in urlmon.dll.
HRESULT copyMedium(const STGMEDIUM& from, STGMEDIUM* to)
{
    if (from.tymed != TYMED_HGLOBAL || from.hGlobal == nullptr) {
        return DV_E_TYMED;
    }
    const SIZE_T bytes = GlobalSize(from.hGlobal);
    HGLOBAL copy = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (copy == nullptr) {
        return E_OUTOFMEMORY;
    }
    void* source = GlobalLock(from.hGlobal);
    void* target = GlobalLock(copy);
    if (source == nullptr || target == nullptr) {
        if (source != nullptr) GlobalUnlock(from.hGlobal);
        if (target != nullptr) GlobalUnlock(copy);
        GlobalFree(copy);
        return E_OUTOFMEMORY;
    }
    std::memcpy(target, source, bytes);
    GlobalUnlock(from.hGlobal);
    GlobalUnlock(copy);
    *to = STGMEDIUM{};
    to->tymed = TYMED_HGLOBAL;
    to->hGlobal = copy;
    return S_OK;
}

} // namespace

DragSource::DragSource(std::vector<Path> paths) : paths_(std::move(paths)) {}

DragSource::~DragSource()
{
    for (Extra& extra : extras_) {
        ReleaseStgMedium(&extra.medium);
    }
}

const DragSource::Extra* DragSource::findExtra(const FORMATETC* format) const
{
    if (format == nullptr) {
        return nullptr;
    }
    for (const Extra& extra : extras_) {
        if (extra.format.cfFormat == format->cfFormat && (extra.format.tymed & format->tymed) != 0) {
            return &extra;
        }
    }
    return nullptr;
}

DWORD DragSource::startDrag(const std::vector<Path>& paths, HBITMAP image, SIZE size)
{
    if (paths.empty()) {
        if (image != nullptr) {
            DeleteObject(image);
        }
        return DROPEFFECT_NONE;
    }
    auto* source = new DragSource(paths);
    if (image != nullptr) {
        bool taken = false; // on success the helper owns the bitmap
        IDragSourceHelper* helper = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_DragDropHelper, nullptr, CLSCTX_INPROC_SERVER,
                                       IID_PPV_ARGS(&helper)))) {
            SHDRAGIMAGE drag{size, {size.cx / 2, size.cy / 2}, image, CLR_NONE};
            taken = SUCCEEDED(helper->InitializeFromBitmap(&drag, static_cast<IDataObject*>(source)));
            helper->Release();
        }
        if (!taken) {
            DeleteObject(image);
        }
    }
    DWORD effect = DROPEFFECT_NONE;
    // Not SHDoDragDrop: it builds its own drag image and hides ours.
    const HRESULT hr = DoDragDrop(static_cast<IDataObject*>(source), static_cast<IDropSource*>(source),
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
    if (const Extra* extra = findExtra(format)) {
        return copyMedium(extra->medium, medium);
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
    return findExtra(format) != nullptr || isSupported(format) ? S_OK : DV_E_FORMATETC;
}

HRESULT DragSource::GetCanonicalFormatEtc(FORMATETC*, FORMATETC* out)
{
    if (out != nullptr) {
        out->ptd = nullptr;
    }
    return E_NOTIMPL;
}

HRESULT DragSource::SetData(FORMATETC* format, STGMEDIUM* medium, BOOL release)
{
    if (format == nullptr || medium == nullptr) {
        return E_POINTER;
    }
    Extra extra{*format, {}};
    extra.format.ptd = nullptr;
    if (release) {
        extra.medium = *medium; // we own it now
    } else if (const HRESULT hr = copyMedium(*medium, &extra.medium); FAILED(hr)) {
        return hr;
    }
    for (Extra& old : extras_) {
        if (old.format.cfFormat == format->cfFormat) {
            ReleaseStgMedium(&old.medium);
            old = extra;
            return S_OK;
        }
    }
    extras_.push_back(extra);
    return S_OK;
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
