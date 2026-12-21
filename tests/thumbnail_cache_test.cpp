#include <string>

#include "assert.hpp"
#include "core/thumbnail_cache.hpp"

namespace {

fc::ThumbnailImage image(int width)
{
    fc::ThumbnailImage result;
    result.width = width;
    result.height = 1;
    result.pixels.assign(static_cast<size_t>(width) * 4, 0);
    return result;
}

} // namespace

FC_TEST(thumbnailCacheFindAndReplace)
{
    fc::ThumbnailCache cache(10);
    cache.put(L"C:\\a.png", 100, image(1));
    const auto first = cache.find(L"C:\\a.png", 100);
    FC_CHECK(first != nullptr);
    FC_CHECK(first != nullptr && first->width == 1);

    cache.put(L"C:\\a.png", 200, image(2));
    FC_CHECK(cache.size() == 1);
    const auto second = cache.find(L"C:\\a.png", 200);
    FC_CHECK(second != nullptr && second->width == 2);
    FC_CHECK(cache.find(L"C:\\missing.png", 1) == nullptr);
}

FC_TEST(thumbnailCacheStaleModifiedTimeMisses)
{
    fc::ThumbnailCache cache(10);
    cache.put(L"C:\\a.png", 100, image(1));
    FC_CHECK(cache.find(L"C:\\a.png", 101) == nullptr);
    FC_CHECK(cache.size() == 0);
}

FC_TEST(thumbnailCacheEvictsLeastRecentlyUsed)
{
    fc::ThumbnailCache cache(2);
    cache.put(L"a", 1, image(1));
    cache.put(L"b", 1, image(1));
    FC_CHECK(cache.find(L"a", 1) != nullptr);   // a is now newer than b
    cache.put(L"c", 1, image(1));
    FC_CHECK(cache.size() == 2);
    FC_CHECK(cache.find(L"b", 1) == nullptr);
    FC_CHECK(cache.find(L"a", 1) != nullptr);
    FC_CHECK(cache.find(L"c", 1) != nullptr);
}

FC_TEST(thumbnailCacheDefaultHoldsFiveHundred)
{
    fc::ThumbnailCache cache;
    for (int i = 0; i < 600; ++i) {
        cache.put(L"file" + std::to_wstring(i), 1, image(1));
    }
    FC_CHECK(cache.size() == 500);
    FC_CHECK(cache.find(L"file0", 1) == nullptr);
    FC_CHECK(cache.find(L"file599", 1) != nullptr);
}

FC_TEST(thumbnailPixelBudget)
{
    fc::ThumbnailCache cache(500, 12);
    cache.put(L"a", 1, image(2));
    cache.put(L"b", 1, image(2));
    FC_CHECK(!cache.find(L"a", 1) && cache.bytes() == 8);
    cache.put(L"b", 2, image(4));
    FC_CHECK(!cache.size() && !cache.bytes());
    for (int i = 0; i < 10000; ++i) cache.put(std::to_wstring(i), 1, image(1));
    FC_CHECK(cache.size() == 3 && cache.bytes() == 12);
    cache.clear();
    FC_CHECK(!cache.bytes());
}
