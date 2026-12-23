#include "ui/preview_pane.hpp"

#include "platform/thumbnail_job.hpp"
#include <utility>
#include <wrl/client.h>

#include <shlobj.h>
#include <shlwapi.h>
#include <propsys.h>
#include <shobjidl.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <initializer_list>
#include <iterator>
#include <string>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

namespace fc::ui {

namespace {

constexpr wchar_t kClassName[] = L"FileCrawler.PreviewPane";
constexpr int kMaxImageSide = 1600;
constexpr UINT kReady = WM_APP + 87;
constexpr DWORD kMaxTextBytes = 16 * 1024;
constexpr int kMargin = 12;
constexpr UINT_PTR kSettleTimer = 1;
constexpr UINT kSettleMs = 200;
constexpr uint64_t kMaxHandlerBytes = 50ull * 1024 * 1024;
// Registry key under HKCR\.ext\shellex that names the preview handler CLSID.
constexpr wchar_t kPreviewHandlerKey[] = L"{8895b1c6-b41f-4c1c-a562-0d564250836f}";

std::wstring extensionOf(const std::wstring& name)
{
    const size_t dot = name.find_last_of(L'.');
    if (dot == std::wstring::npos || dot + 1 >= name.size()) {
        return {};
    }
    std::wstring ext = name.substr(dot + 1);
    for (wchar_t& c : ext) {
        c = static_cast<wchar_t>(std::towlower(c));
    }
    return ext;
}

bool isOneOf(const std::wstring& ext, std::initializer_list<const wchar_t*> list)
{
    for (const wchar_t* item : list) {
        if (ext == item) {
            return true;
        }
    }
    return false;
}

std::wstring typeText(const FileEntry& entry)
{
    if (entry.isDirectory) {
        return L"File folder";
    }
    std::wstring ext = extensionOf(entry.name);
    if (ext.empty()) {
        return L"File";
    }
    for (wchar_t& c : ext) {
        c = static_cast<wchar_t>(std::towupper(c));
    }
    return ext + L" File";
}

std::wstring formatSize(uint64_t size)
{
    const wchar_t* units[] = {L"B", L"KB", L"MB", L"GB", L"TB"};
    double value = static_cast<double>(size);
    size_t unit = 0;
    while (value >= 1024.0 && unit + 1 < std::size(units)) {
        value /= 1024.0;
        ++unit;
    }
    wchar_t buffer[48] = {};
    if (unit == 0) {
        swprintf_s(buffer, L"%llu B", size);
    } else {
        swprintf_s(buffer, L"%.1f %ls", value, units[unit]);
    }
    return buffer;
}

bool convertText(UINT codePage, DWORD flags, const char* data, int length, std::wstring& out)
{
    const int wide = MultiByteToWideChar(codePage, flags, data, length, nullptr, 0);
    if (wide <= 0) {
        return false;
    }
    out.assign(static_cast<size_t>(wide), L'\0');
    return MultiByteToWideChar(codePage, flags, data, length, out.data(), wide) > 0;
}

std::wstring decodeText(const std::vector<char>& bytes)
{
    std::wstring text;
    const auto byteAt = [&bytes](size_t i) { return static_cast<unsigned char>(bytes[i]); };
    if (bytes.size() >= 2 && byteAt(0) == 0xFF && byteAt(1) == 0xFE) {
        text.resize((bytes.size() - 2) / 2);
        std::memcpy(text.data(), bytes.data() + 2, text.size() * sizeof(wchar_t));
        return text;
    }
    const size_t begin = bytes.size() >= 3 && byteAt(0) == 0xEF && byteAt(1) == 0xBB &&
                                 byteAt(2) == 0xBF
        ? 3
        : 0;
    const char* data = bytes.data() + begin;
    const int count = static_cast<int>(bytes.size() - begin);
    if (count <= 0) {
        return text;
    }
    // The 16 KB cut can split a UTF-8 sequence, so allow trimming up to three trailing bytes.
    for (int trim = 0; trim < 4 && trim < count; ++trim) {
        if (convertText(CP_UTF8, MB_ERR_INVALID_CHARS, data, count - trim, text)) {
            return text;
        }
    }
    convertText(CP_ACP, 0, data, count, text);
    return text;
}

// The EDIT control needs CR LF line breaks and stops at a NUL.
std::wstring forEditControl(const std::wstring& text)
{
    std::wstring out;
    out.reserve(text.size() + text.size() / 16);
    for (size_t i = 0; i < text.size(); ++i) {
        wchar_t c = text[i];
        if (c == L'\0') {
            c = L' ';
        }
        if (c == L'\n' && (i == 0 || text[i - 1] != L'\r')) {
            out += L'\r';
        }
        out += c;
    }
    return out;
}

// Feeds the file to the handler through the first initialization interface it supports.
// Stream is preferred: it lets the handler run sandboxed without touching the path itself.
bool initHandler(IPreviewHandler* handler, const wchar_t* path)
{
    using Microsoft::WRL::ComPtr;

    ComPtr<IInitializeWithStream> withStream;
    if (SUCCEEDED(handler->QueryInterface(IID_PPV_ARGS(withStream.GetAddressOf())))) {
        ComPtr<IStream> stream;
        return SUCCEEDED(SHCreateStreamOnFileEx(path, STGM_READ | STGM_SHARE_DENY_NONE,
                                                FILE_ATTRIBUTE_NORMAL, FALSE, nullptr,
                                                stream.GetAddressOf())) &&
               SUCCEEDED(withStream->Initialize(stream.Get(), STGM_READ));
    }
    ComPtr<IInitializeWithItem> withItem;
    if (SUCCEEDED(handler->QueryInterface(IID_PPV_ARGS(withItem.GetAddressOf())))) {
        ComPtr<IShellItem> item;
        return SUCCEEDED(SHCreateItemFromParsingName(path, nullptr, IID_PPV_ARGS(item.GetAddressOf()))) &&
               SUCCEEDED(withItem->Initialize(item.Get(), STGM_READ));
    }
    ComPtr<IInitializeWithFile> withFile;
    if (SUCCEEDED(handler->QueryInterface(IID_PPV_ARGS(withFile.GetAddressOf())))) {
        return SUCCEEDED(withFile->Initialize(path, STGM_READ));
    }
    return false;
}

} // namespace

PreviewPane::~PreviewPane()
{
    if (worker_.joinable()) {
        worker_.request_stop();
        CancelSynchronousIo(worker_.native_handle());
        worker_.join();
    }
    unloadHandler();
    releaseBitmap();
}

Result<void> PreviewPane::create(HWND parent, HINSTANCE instance)
{
    static const ATOM classAtom = [instance] {
        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = &PreviewPane::windowProc;
        windowClass.hInstance = instance;
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.lpszClassName = kClassName;
        return RegisterClassExW(&windowClass);
    }();
    if (classAtom == 0) {
        return Fail(ErrorCode::IoError, L"Registering the preview pane failed", GetLastError());
    }

    CreateWindowExW(0, kClassName, L"", WS_CHILD | WS_CLIPCHILDREN, 0, 0, 0, 0, parent, nullptr,
                    instance, this);
    if (hwnd_ == nullptr) {
        return Fail(ErrorCode::IoError, L"Creating the preview pane failed", GetLastError());
    }
    edit_ = CreateWindowExW(0, L"EDIT", L"",
                            WS_CHILD | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
                            0, 0, 0, 0, hwnd_, nullptr, instance, nullptr);
    if (edit_ == nullptr) {
        return Fail(ErrorCode::IoError, L"Creating the preview text box failed", GetLastError());
    }
    // Host for preview handlers; created once, shown only while a handler preview is active.
    host_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_CLIPCHILDREN, 0, 0, 0, 0, hwnd_,
                            nullptr, instance, nullptr);
    if (host_ == nullptr) {
        return Fail(ErrorCode::IoError, L"Creating the preview host failed", GetLastError());
    }
    return Ok();
}

void PreviewPane::setBounds(const RECT& bounds)
{
    if (hwnd_ != nullptr) {
        MoveWindow(hwnd_, bounds.left, bounds.top, bounds.right - bounds.left,
                   bounds.bottom - bounds.top, TRUE);
    }
}

void PreviewPane::setVisible(bool visible)
{
    visible_ = visible;
    if (hwnd_ != nullptr) {
        ShowWindow(hwnd_, visible ? SW_SHOWNA : SW_HIDE);
    }
    refresh();
}

void PreviewPane::setSelection(const FileEntry* entry)
{
    hasEntry_ = entry != nullptr;
    if (entry != nullptr) {
        entry_ = *entry;
    }
    refresh();
}

void PreviewPane::refresh()
{
    if (hwnd_ == nullptr) {
        return;
    }
    {
        std::lock_guard guard(mutex_);
        ++generation_;
        pending_.reset();
        ready_.reset();
    }
    releaseBitmap();
    KillTimer(hwnd_, kSettleTimer); // restarting below is what debounces rapid selection changes
    unloadHandler();
    ShowWindow(edit_, SW_HIDE);
    mode_ = Mode::Empty;

    if (hasEntry_ && visible_) {
        const std::wstring ext = entry_.isDirectory ? std::wstring() : extensionOf(entry_.name);
        mode_ = Mode::Info;
        const bool image = isOneOf(ext, {L"png", L"jpg", L"jpeg", L"bmp", L"gif", L"tif", L"tiff"});
        if (image || isOneOf(ext, {L"txt", L"md", L"cpp", L"h", L"log", L"ini", L"json"})) {
            std::lock_guard guard(mutex_);
            pending_ = Work{entry_.path, image, generation_, hwnd_};
            if (!worker_.joinable())
                worker_ = std::jthread([this](std::stop_token stop) { run(stop); });
            wake_.notify_one();
        } else if (!ext.empty() && !entry_.driveType && entry_.size && entry_.size <= kMaxHandlerBytes) {
            SetTimer(hwnd_, kSettleTimer, kSettleMs, nullptr);
        }
    }
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void PreviewPane::onSettled()
{
    KillTimer(hwnd_, kSettleTimer);
    if (!hasEntry_ || !visible_ || mode_ != Mode::Info) {
        return;
    }
    const auto ext = extensionOf(entry_.name);
    if (isOneOf(ext, {L"png", L"jpg", L"jpeg", L"bmp", L"gif", L"tif", L"tiff",
                      L"txt", L"md", L"cpp", L"h", L"log", L"ini", L"json"})) return;
    const bool measure = GetEnvironmentVariableW(L"FC_TRACE_PREVIEW", nullptr, 0) != 0;
    LARGE_INTEGER start{}, end{}, frequency{};
    if (measure) QueryPerformanceCounter(&start);
    const bool loaded = loadHandler();
    if (measure) {
        QueryPerformanceCounter(&end);
        QueryPerformanceFrequency(&frequency);
        const double ms = (end.QuadPart - start.QuadPart) * 1000.0 / frequency.QuadPart;
        OutputDebugStringW((std::wstring(L"FileCrawler Shell preview ms ") + std::to_wstring(ms) +
                            (loaded ? L" loaded\n" : L" fallback\n")).c_str());
    }
    if (loaded) {
        mode_ = Mode::Handler;
        InvalidateRect(hwnd_, nullptr, TRUE);
    }
}

bool PreviewPane::loadHandler()
{
    using Microsoft::WRL::ComPtr;

    if (host_ == nullptr) {
        return false;
    }
    const auto generation = generation_;
    const auto path = entry_.path;
    const std::wstring ext = L"." + extensionOf(entry_.name);
    wchar_t clsidText[64] = {};
    DWORD size = static_cast<DWORD>(std::size(clsidText));
    if (FAILED(AssocQueryStringW(ASSOCF_NONE, ASSOCSTR_SHELLEXTENSION, ext.c_str(),
                                 kPreviewHandlerKey, clsidText, &size))) {
        return false;
    }
    CLSID clsid{};
    if (FAILED(CLSIDFromString(clsidText, &clsid))) {
        return false;
    }
    // Local server only: the handler runs in the prevhost.exe surrogate, so a crash or hang
    // there cannot take this process down. Handlers that insist on in-proc fall back to Info.
    ComPtr<IPreviewHandler> handler;
    if (FAILED(CoCreateInstance(clsid, nullptr, CLSCTX_LOCAL_SERVER,
                                IID_PPV_ARGS(handler.GetAddressOf())))) {
        return false;
    }
    if (!initHandler(handler.Get(), path.c_str())) return false;
    if (generation != generation_ || !host_) {
        handler->Unload();
        return false;
    }
    RECT rect{};
    GetClientRect(hwnd_, &rect);
    MoveWindow(host_, 0, 0, rect.right, rect.bottom, FALSE);
    if (FAILED(handler->SetWindow(host_, &rect)) || FAILED(handler->DoPreview()) ||
        generation != generation_ || !host_) {
        handler->Unload();
        return false;
    }
    handler_ = handler.Detach();
    ShowWindow(host_, SW_SHOWNA);
    return true;
}

void PreviewPane::unloadHandler()
{
    if (handler_ != nullptr) {
        IPreviewHandler* handler = handler_;
        handler_ = nullptr;
        handler->Unload();
        handler->Release();
    }
    if (host_ != nullptr) {
        ShowWindow(host_, SW_HIDE);
    }
}

void PreviewPane::run(std::stop_token stop)
{
    while (!stop.stop_requested()) {
        std::unique_lock guard(mutex_);
        if (!wake_.wait(guard, stop, [this] { return pending_.has_value(); })) return;
        auto work = std::move(*pending_);
        pending_.reset();
        guard.unlock();
        Preview data;
        if (work.image) {
            auto result = platform::ThumbnailJob::image(work.path, kMaxImageSide);
            if (!result.ok()) continue;
            data.image = std::move(result.value());
        } else if (!loadText(work.path, data.text)) continue;
        guard.lock();
        if (work.generation != generation_ || stop.stop_requested()) continue;
        ready_ = std::move(data);
        if (!PostMessageW(work.target, kReady, 0, 0)) ready_.reset();
    }
}

void PreviewPane::display()
{
    std::unique_lock guard(mutex_);
    auto data = std::exchange(ready_, std::nullopt);
    guard.unlock();
    if (!data || !visible_ || !hasEntry_) return;
    const auto& image = data->image;
    if (image.width) {
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = image.width;
        info.bmiHeader.biHeight = -image.height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        void* bits = nullptr;
        bitmap_ = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bitmap_) return;
        std::memcpy(bits, image.pixels.data(), image.pixels.size());
        bitmapWidth_ = image.width;
        bitmapHeight_ = image.height;
        mode_ = Mode::Image;
    } else {
        mode_ = Mode::Text;
        SetWindowTextW(edit_, data->text.c_str());
        SendMessageW(edit_, EM_SETSEL, 0, 0);
        ShowWindow(edit_, SW_SHOWNA);
    }
    InvalidateRect(hwnd_, nullptr, TRUE);
}

bool PreviewPane::loadText(const Path& path, std::wstring& text)
{
    std::vector<char> bytes(kMaxTextBytes);
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD read = 0;
    const BOOL ok = ReadFile(file, bytes.data(), kMaxTextBytes, &read, nullptr);
    CloseHandle(file);
    if (!ok) {
        return false;
    }
    bytes.resize(read);
    text = forEditControl(decodeText(bytes));
    return true;
}

void PreviewPane::releaseBitmap()
{
    if (bitmap_ != nullptr) {
        DeleteObject(bitmap_);
        bitmap_ = nullptr;
    }
    bitmapWidth_ = 0;
    bitmapHeight_ = 0;
}

void PreviewPane::paint()
{
    PAINTSTRUCT paint{};
    const HDC dc = BeginPaint(hwnd_, &paint);
    RECT client{};
    GetClientRect(hwnd_, &client);
    FillRect(dc, &client, GetSysColorBrush(COLOR_WINDOW));

    const int availableWidth = static_cast<int>(client.right - client.left) - 2 * kMargin;
    const int availableHeight = static_cast<int>(client.bottom - client.top) - 2 * kMargin;

    if (mode_ == Mode::Image && bitmap_ != nullptr && availableWidth > 0 && availableHeight > 0) {
        // Fit inside the pane; small images are not enlarged.
        const double scale = std::min({1.0, static_cast<double>(availableWidth) / bitmapWidth_,
                                       static_cast<double>(availableHeight) / bitmapHeight_});
        const int width = std::max(1, static_cast<int>(bitmapWidth_ * scale));
        const int height = std::max(1, static_cast<int>(bitmapHeight_ * scale));
        const HDC memory = CreateCompatibleDC(dc);
        const HGDIOBJ previous = SelectObject(memory, bitmap_);
        SetStretchBltMode(dc, HALFTONE);
        StretchBlt(dc, client.left + (availableWidth + 2 * kMargin - width) / 2, client.top + kMargin,
                   width, height, memory, 0, 0, bitmapWidth_, bitmapHeight_, SRCCOPY);
        SelectObject(memory, previous);
        DeleteDC(memory);
    } else if (mode_ == Mode::Info && availableWidth > 0 && availableHeight > 0) {
        std::wstring text = entry_.name + L"\r\n\r\n" + typeText(entry_);
        if (!entry_.isDirectory) {
            text += L"\r\n" + formatSize(entry_.size);
        }
        RECT area{client.left + kMargin, client.top + kMargin, client.right - kMargin,
                  client.bottom - kMargin};
        const HGDIOBJ previous = font_ != nullptr ? SelectObject(dc, font_) : nullptr;
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
        DrawTextW(dc, text.c_str(), -1, &area, DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS);
        if (previous != nullptr) {
            SelectObject(dc, previous);
        }
    }
    EndPaint(hwnd_, &paint);
}

LRESULT CALLBACK PreviewPane::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    PreviewPane* self = nullptr;
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<PreviewPane*>(create->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<PreviewPane*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self == nullptr) {
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    switch (message) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        self->paint();
        return 0;
    case kReady:
        self->display();
        return 0;
    case WM_TIMER:
        if (wParam == kSettleTimer) {
            self->onSettled();
            return 0;
        }
        break;
    case WM_SIZE:
        if (self->edit_ != nullptr) {
            MoveWindow(self->edit_, 0, 0, LOWORD(lParam), HIWORD(lParam), TRUE);
        }
        if (self->host_ != nullptr) {
            MoveWindow(self->host_, 0, 0, LOWORD(lParam), HIWORD(lParam), TRUE);
        }
        if (self->handler_ != nullptr) {
            RECT rect{0, 0, LOWORD(lParam), HIWORD(lParam)};
            self->handler_->SetRect(&rect);
        }
        InvalidateRect(hwnd, nullptr, TRUE);
        return 0;
    case WM_SETFONT:
        self->font_ = reinterpret_cast<HFONT>(wParam);
        if (self->edit_ != nullptr) {
            SendMessageW(self->edit_, WM_SETFONT, wParam, lParam);
        }
        InvalidateRect(hwnd, nullptr, TRUE);
        return 0;
    case WM_DESTROY:
        // Runs before the child windows are destroyed, so the handler can unload cleanly.
        self->worker_.request_stop();
        KillTimer(hwnd, kSettleTimer);
        self->unloadHandler();
        break;
    case WM_NCDESTROY:
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        self->hwnd_ = nullptr;
        self->edit_ = nullptr;
        self->host_ = nullptr;
        break;
    default:
        break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

} // namespace fc::ui
