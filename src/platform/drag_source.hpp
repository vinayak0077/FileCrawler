#pragma once

#include <windows.h>
#include <oleidl.h>

#include <atomic>
#include <vector>

#include "core/path.hpp"

namespace fc::platform {

// IDropSource and IDataObject (CF_HDROP only) for dragging files out of FileCrawler.
class DragSource final : public IDropSource, public IDataObject {
public:
    explicit DragSource(std::vector<Path> paths);

    // Blocks in the OLE drag loop. Returns the effect the target performed.
    // image: optional 32-bit ARGB drag image (ownership passes to the callee).
    static DWORD startDrag(const std::vector<Path>& paths, HBITMAP image = nullptr, SIZE size = {});

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    // IDropSource
    HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escapePressed, DWORD keyState) override;
    HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD effect) override;

    // IDataObject
    HRESULT STDMETHODCALLTYPE GetData(FORMATETC* format, STGMEDIUM* medium) override;
    HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC* format, STGMEDIUM* medium) override;
    HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* format) override;
    HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC* in, FORMATETC* out) override;
    HRESULT STDMETHODCALLTYPE SetData(FORMATETC* format, STGMEDIUM* medium, BOOL release) override;
    HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD direction, IEnumFORMATETC** result) override;
    HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC* format, DWORD flags, IAdviseSink* sink,
                                      DWORD* connection) override;
    HRESULT STDMETHODCALLTYPE DUnadvise(DWORD connection) override;
    HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA** result) override;

private:
    ~DragSource();
    HGLOBAL buildDropFiles() const;

    struct Extra {
        FORMATETC format;
        STGMEDIUM medium;
    };
    const Extra* findExtra(const FORMATETC* format) const;
    std::vector<Extra> extras_; // the drag helper keeps its image bits here via SetData

    std::vector<Path> paths_;
    std::atomic<ULONG> refs_{1};
};

} // namespace fc::platform
