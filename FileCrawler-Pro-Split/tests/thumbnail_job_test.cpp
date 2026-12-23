#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "assert.hpp"
#include "platform/thumbnail_job.hpp"

namespace {

std::wstring tempFile(const wchar_t* name)
{
    wchar_t folder[MAX_PATH] = {};
    const DWORD length = GetTempPathW(MAX_PATH, folder);
    return std::wstring(folder, length) + L"FileCrawler_" + std::to_wstring(GetCurrentProcessId()) +
           L"_" + name;
}

// A 200x200 24-bit BMP, solid red. 200 * 3 bytes per row is already a multiple of 4.
bool writeBmp(const std::wstring& file)
{
    constexpr int kSide = 200;
    BITMAPFILEHEADER fileHeader{};
    BITMAPINFOHEADER infoHeader{};
    const DWORD pixelBytes = kSide * kSide * 3;
    fileHeader.bfType = 0x4D42;
    fileHeader.bfOffBits = sizeof(fileHeader) + sizeof(infoHeader);
    fileHeader.bfSize = fileHeader.bfOffBits + pixelBytes;
    infoHeader.biSize = sizeof(infoHeader);
    infoHeader.biWidth = kSide;
    infoHeader.biHeight = kSide;
    infoHeader.biPlanes = 1;
    infoHeader.biBitCount = 24;
    infoHeader.biCompression = BI_RGB;

    std::vector<char> pixels(pixelBytes);
    for (size_t i = 0; i < pixels.size(); i += 3) {
        pixels[i + 2] = static_cast<char>(0xFF);   // BGR: red
    }
    std::ofstream out(std::filesystem::path(file), std::ios::binary);
    out.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
    out.write(reinterpret_cast<const char*>(&infoHeader), sizeof(infoHeader));
    out.write(pixels.data(), static_cast<std::streamsize>(pixels.size()));
    return static_cast<bool>(out);
}

} // namespace

FC_TEST(thumbnailJobMakesSquareThumbnail)
{
    const std::wstring file = tempFile(L"thumb.bmp");
    FC_CHECK(writeBmp(file));

    auto result = fc::platform::ThumbnailJob::make(file, 96);
    FC_CHECK(result.ok());
    if (result.ok()) {
        const fc::ThumbnailImage& image = result.value();
        FC_CHECK(image.width == 96);
        FC_CHECK(image.height == 96);
        FC_CHECK(image.pixels.size() == static_cast<size_t>(96) * 96 * 4);
    }
    DeleteFileW(file.c_str());
}

FC_TEST(thumbnailJobRejectsMissingFileAndBadSize)
{
    FC_CHECK(!fc::platform::ThumbnailJob::make(tempFile(L"does_not_exist.png"), 96).ok());
    FC_CHECK(!fc::platform::ThumbnailJob::make(L"C:\\Windows", 0).ok());
}

FC_TEST(rejectDamagedImage)
{
    const auto file = tempFile(L"damaged.png");
    std::ofstream(std::filesystem::path(file), std::ios::binary) << "not a png";
    FC_CHECK(!fc::platform::ThumbnailJob::make(file, 128).ok());
    DeleteFileW(file.c_str());
}
