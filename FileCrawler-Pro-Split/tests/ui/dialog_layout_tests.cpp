#include "ui/dialog_layout.hpp"

#include <climits>
#include <iostream>

int main()
{
    int cases = 0;
    for (int dpi = 96; dpi <= 192; ++dpi) {
        auto px = [dpi](int n) { return (n * dpi + 48) / 96; };
        for (bool input : {false, true}) {
            for (int width : {480, 800, 1920}) {
                for (int height : {360, 600, 1080}) {
                    auto box = fc::ui::detail::dialogLayout(width, height, px(8), px(4), px(32), input);
                    if (box.width > width || box.bodyWidth <= 0 ||
                        box.button * 2 + px(8) + 2 * box.margin > box.width) return 1;
                    int previous = 0;
                    for (int lines : {0, 1, 2, 8, 1000, INT_MAX}) {
                        int body = box.bodyHeight(lines, px(18));
                        if (body < px(18) || body < previous || body > box.maxBody ||
                            box.fixedHeight + body > height) return 2;
                        previous = body;
                        ++cases;
                    }
                }
            }
        }
    }
    std::cout << cases << " layout cases passed\n";
}
