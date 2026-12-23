#pragma once

#include <algorithm>

namespace fc::ui::detail {

// All dimensions are client pixels, after subtracting non-client chrome.
struct DialogLayout {
    int width, margin, gap, row, button, bodyWidth, maxBody, fixedHeight;

    int bodyHeight(int lines, int lineHeight) const
    {
        const int available = std::max(1, maxBody - gap);
        const int count = std::clamp(lines, 1, std::max(1, available / lineHeight));
        return std::min(maxBody, count * lineHeight + gap);
    }
};

inline DialogLayout dialogLayout(int workWidth, int workHeight, int padding, int gap, int row,
                                 bool input)
{
    const int width = std::min(workWidth, 52 * padding);
    const int margin = std::min({2 * padding, width / 10, workHeight / 12});
    const int inside = width - 2 * margin;
    const int fixed = 2 * margin + row + 2 * padding + (input ? row + padding : 0);
    return {width, margin, gap, row, std::min(11 * padding, (inside - padding) / 2),
            inside - (input ? 0 : row), std::max(1, std::min(9 * row, workHeight - fixed)), fixed};
}

} // namespace fc::ui::detail
