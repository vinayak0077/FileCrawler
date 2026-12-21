#pragma once

#include <windows.h>
#include <ole2.h>
#include <shobjidl.h>

#include <atomic>
#include <functional>
#include <vector>

#include "core/path.hpp"
#include "core/result.hpp"

namespace fc::platform {

// IDropTarget for CF_HDROP. Heap-allocated and reference counted: create() returns
// one reference owned by the caller, RegisterDragDrop takes its own.
class DropTarget final : public IDropTarget {
public:
    static DropTarget* create();

    Result<void> attach(HWND hwnd);   // RegisterDragDrop
    void detach();                    // RevokeDragDrop and drop the callbacks

    // Effect used when no modifier key is held. Shift forces move, Ctrl forces copy.
    void setDefaultEffect(DWORD effect) { defaultEffect_ = effect; }

    // Called with the screen point on enter and over. Return false to refuse a drop there.
    std::function<bool(POINT)> onOver;
    std::function<void()> onLeave;
    std::function<void(std::vector<Path>, DWORD, POINT)> onDrop;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data, DWORD keyState, POINTL point,
                                        DWORD* effect) override;
    HRESULT STDMETHODCALLTYPE DragOver(DWORD keyState, POINTL point, DWORD* effect) override;
    HRESULT STDMETHODCALLTYPE DragLeave() override;
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* data, DWORD keyState, POINTL point,
                                   DWORD* effect) override;

private:
    DropTarget() = default;
    ~DropTarget()
    {
        if (helper_ != nullptr) {
            helper_->Release();
        }
    }

    bool readPaths(IDataObject* data);
    DWORD chooseEffect(DWORD keyState, DWORD allowed) const;
    void update(DWORD keyState, POINTL point, DWORD* effect);

    HWND hwnd_ = nullptr;
    IDropTargetHelper* helper_ = nullptr; // draws the drag image of the source over this window
    bool rightDrag_ = false;
    bool hasFiles_ = false;
    DWORD defaultEffect_ = DROPEFFECT_COPY;
    std::vector<Path> paths_;
    std::atomic<ULONG> refs_{1};
};

} // namespace fc::platform
