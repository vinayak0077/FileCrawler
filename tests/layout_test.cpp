#include "assert.hpp"
#include "ui/layout.hpp"

namespace {

bool sameRect(const RECT& rect, LONG left, LONG top, LONG right, LONG bottom)
{
    return rect.left == left && rect.top == top && rect.right == right && rect.bottom == bottom;
}

fc::ui::Layout layoutAt(bool preview, int dpi)
{
    return fc::ui::computeLayout(RECT{0, 0, 1100, 700}, preview, dpi);
}

} // namespace

FC_TEST(layoutPreviewHidden96Dpi)
{
    const auto layout = layoutAt(false, 96);
    FC_CHECK(sameRect(layout.tabStripRect, 0, 0, 1100, 36));
    FC_CHECK(sameRect(layout.addressRowRect, 0, 37, 1100, 77));
    FC_CHECK(sameRect(layout.addressBarRect, 156, 41, 844, 73));
    FC_CHECK(sameRect(layout.searchBoxRect, 852, 41, 1092, 73));
    FC_CHECK(sameRect(layout.commandBarRect, 0, 78, 1100, 118));
    FC_CHECK(sameRect(layout.sidebarRect, 0, 119, 220, 675));
    FC_CHECK(sameRect(layout.listRect, 221, 119, 1100, 675));
    FC_CHECK(sameRect(layout.previewRect, 1100, 119, 1100, 675));
    FC_CHECK(sameRect(layout.statusBarRect, 0, 676, 1100, 700));
}

FC_TEST(layoutPreviewVisible96Dpi)
{
    const auto layout = layoutAt(true, 96);
    FC_CHECK(sameRect(layout.listRect, 221, 119, 799, 675));
    FC_CHECK(sameRect(layout.previewRect, 800, 119, 1100, 675));
}

FC_TEST(layoutPreviewHidden144Dpi)
{
    const auto layout = layoutAt(false, 144);
    FC_CHECK(sameRect(layout.tabStripRect, 0, 0, 1100, 54));
    FC_CHECK(sameRect(layout.addressRowRect, 0, 56, 1100, 116));
    FC_CHECK(sameRect(layout.addressBarRect, 234, 62, 716, 110));
    FC_CHECK(sameRect(layout.searchBoxRect, 728, 62, 1088, 110));
    FC_CHECK(sameRect(layout.commandBarRect, 0, 118, 1100, 178));
    FC_CHECK(sameRect(layout.sidebarRect, 0, 180, 330, 662));
    FC_CHECK(sameRect(layout.listRect, 332, 180, 1100, 662));
    FC_CHECK(sameRect(layout.previewRect, 1100, 180, 1100, 662));
    FC_CHECK(sameRect(layout.statusBarRect, 0, 664, 1100, 700));
}

FC_TEST(layoutPreviewVisible144Dpi)
{
    const auto layout = layoutAt(true, 144);
    FC_CHECK(sameRect(layout.listRect, 332, 180, 648, 662));
    FC_CHECK(sameRect(layout.previewRect, 650, 180, 1100, 662));
}
