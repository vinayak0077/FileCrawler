#include "platform/thumbnail_job.hpp"

#include <windows.h>

#include <shlobj.h>
#include <shobjidl.h>

#include <cstdlib>
#include <utility>

namespace fc::platform {
namespace {

constexpr int kMaxSize = 1024;

struct ComScope {
    bool uninitialize;
    ComScope() : uninitialize(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {}
    ~ComScope()
    {
        if (uninitialize) {
            CoUninitialize();
        }
    }
};

}  // namespace

Result<ThumbnailImage> ThumbnailJob::make(const Path& path, int size)
{
    if (size <= 0 || size > kMaxSize) {
        return Fail(ErrorCode::InvalidArgument, L"Thumbnail size out of range.");
    }
    const ComScope com;

    IShellItemImageFactory* factory = nullptr;
    HRESULT hr = SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&factory));
    if (FAILED(hr) || factory == nullptr) {
        return Fail(ErrorCode::NotFound, L"Cannot open " + path, static_cast<unsigned long>(hr));
    }

    HBITMAP bitmap = nullptr;
    hr = factory->GetImage(SIZE{size, size}, SIIGBF_THUMBNAILONLY | SIIGBF_BIGGERSIZEOK, &bitmap);
    factory->Release();
    if (FAILED(hr) || bitmap == nullptr) {
        return Fail(ErrorCode::Unsupported, L"No thumbnail for " + path, static_cast<unsigned long>(hr));
    }

    BITMAP info{};
    if (GetObjectW(bitmap, sizeof(info), &info) == 0 || info.bmWidth <= 0 || info.bmHeight == 0) {
        DeleteObject(bitmap);
        return Fail(ErrorCode::IoError, L"Cannot read the thumbnail bitmap.", GetLastError());
    }

    ThumbnailImage image;
    image.width = info.bmWidth;
    image.height = std::abs(info.bmHeight);
    image.pixels.resize(static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * 4);

    BITMAPINFO header{};
    header.bmiHeader.biSize = sizeof(header.bmiHeader);
    header.bmiHeader.biWidth = image.width;
    header.bmiHeader.biHeight = -image.height;   // top-down
    header.bmiHeader.biPlanes = 1;
    header.bmiHeader.biBitCount = 32;
    header.bmiHeader.biCompression = BI_RGB;

    const HDC dc = GetDC(nullptr);
    const int lines = GetDIBits(dc, bitmap, 0, static_cast<UINT>(image.height), image.pixels.data(),
                                &header, DIB_RGB_COLORS);
    ReleaseDC(nullptr, dc);
    DeleteObject(bitmap);
    if (lines == 0) {
        return Fail(ErrorCode::IoError, L"Cannot copy the thumbnail pixels.", GetLastError());
    }

    // Normalise the alpha channel. Photos often come back with alpha 0 everywhere (treat as opaque).
    // Real transparency may be straight (colour > alpha) or already premultiplied; store premultiplied.
    uint8_t* p = image.pixels.data();
    const size_t count = static_cast<size_t>(image.width) * static_cast<size_t>(image.height);
    bool anyAlpha = false;
    bool straight = false;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t a = p[i * 4 + 3];
        anyAlpha = anyAlpha || a != 0;
        straight = straight || p[i * 4] > a || p[i * 4 + 1] > a || p[i * 4 + 2] > a;
    }
    if (!anyAlpha) {
        for (size_t i = 0; i < count; ++i) {
            p[i * 4 + 3] = 255;
        }
    } else {
        for (size_t i = 0; i < count; ++i) {
            uint8_t* px = p + i * 4;
            if (straight) {
                px[0] = static_cast<uint8_t>(px[0] * px[3] / 255);
                px[1] = static_cast<uint8_t>(px[1] * px[3] / 255);
                px[2] = static_cast<uint8_t>(px[2] * px[3] / 255);
            }
            image.hasAlpha = image.hasAlpha || px[3] < 255;
        }
    }
    return Ok(std::move(image));
}

}  // namespace fc::platform
