#include "platform/thumbnail_job.hpp"

#include <windows.h>

#include <shlobj.h>
#include <shobjidl.h>

#include <wincodec.h>
#include <wrl/client.h>
#include <memory>
#include <algorithm>
#include <type_traits>
#pragma comment(lib, "windowscodecs.lib")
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

Result<ThumbnailImage> ThumbnailJob::image(const Path& path, int size)
{
    using Microsoft::WRL::ComPtr;
    const auto failure = Fail(ErrorCode::Unsupported, L"Cannot decode image");
    if (size <= 0 || size > 1600) return failure;
    const ComScope apartment;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(factory.GetAddressOf()))) ||
        FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
            WICDecodeMetadataCacheOnDemand, &decoder)) || FAILED(decoder->GetFrame(0, &frame)))
        return failure;
    ComPtr<IWICBitmapSource> source = frame;
    UINT w = 0, h = 0;
    auto valid = [&] { return source && SUCCEEDED(source->GetSize(&w, &h)) && w && h; };
    if (!valid()) return failure;
    constexpr uint64_t limit = 16000000;
    if (uint64_t(w) * h > limit) {
        // Never fall through to a full-resolution scaler on an oversized frame.
        source.Reset();
        if (FAILED(frame->GetThumbnail(&source)) && FAILED(decoder->GetThumbnail(&source)))
            return failure;
        if (!valid() || uint64_t(w) * h > limit) return failure;
    }
    const auto side = static_cast<UINT>(size);
    const UINT longest = std::max(w, h);
    if (longest > side) {
        w = std::max(1u, static_cast<UINT>(uint64_t(w) * side / longest));
        h = std::max(1u, static_cast<UINT>(uint64_t(h) * side / longest));
        ComPtr<IWICBitmapScaler> scaler;
        if (FAILED(factory->CreateBitmapScaler(&scaler)) ||
            FAILED(scaler->Initialize(source.Get(), w, h, WICBitmapInterpolationModeLinear)))
            return failure;
        source = scaler;
    }
    ComPtr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(source.Get(), GUID_WICPixelFormat32bppPBGRA,
            WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return failure;
    ThumbnailImage result;
    result.width = static_cast<int>(w);
    result.height = static_cast<int>(h);
    result.pixels.resize(w * h * 4);
    if (FAILED(converter->CopyPixels(nullptr, w * 4, w * h * 4, result.pixels.data())))
        return failure;
    for (size_t i = 3; i < result.pixels.size(); i += 4)
        if (result.pixels[i] != 255) { result.hasAlpha = true; break; }
    return Ok(std::move(result));
}

Result<ThumbnailImage> ThumbnailJob::make(const Path& path, int size)
{
    if (size <= 0 || size > kMaxSize) {
        return Fail(ErrorCode::InvalidArgument, L"Thumbnail size out of range.");
    }
    const auto dot = path.rfind(L'.');
    const auto ext = path.c_str() + (dot == Path::npos ? path.size() : dot);
    for (auto suffix : {L".png", L".bmp", L".gif", L".jpg", L".jpeg", L".tif", L".tiff"})
        if (_wcsicmp(ext, suffix) == 0) return image(path, size);
    const ComScope com;

    Microsoft::WRL::ComPtr<IShellItemImageFactory> factory;
    HRESULT hr = SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(factory.GetAddressOf()));
    if (FAILED(hr) || factory == nullptr) {
        return Fail(ErrorCode::NotFound, L"Cannot open " + path, static_cast<unsigned long>(hr));
    }

    HBITMAP bitmap = nullptr;
    hr = factory->GetImage(SIZE{size, size}, SIIGBF_THUMBNAILONLY, &bitmap);
    std::unique_ptr<std::remove_pointer_t<HBITMAP>, decltype(&DeleteObject)> owned(bitmap, DeleteObject);
    if (FAILED(hr) || bitmap == nullptr) {
        return Fail(ErrorCode::Unsupported, L"No thumbnail for " + path, static_cast<unsigned long>(hr));
    }

    BITMAP info{};
    if (GetObjectW(bitmap, sizeof(info), &info) == 0 || info.bmWidth <= 0 || info.bmHeight == 0 ||
        info.bmWidth > size || info.bmHeight > size || info.bmHeight < -size) {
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
    if (lines != image.height) {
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
