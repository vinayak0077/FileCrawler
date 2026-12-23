#pragma once
#include <string>
#include <vector>

namespace fc::ui {
enum class Scene { Guardian, Hanging, Crawler, Solar };
struct Performance {
    bool pro = false, enabled = true, pause = true;
    Scene scene = Scene::Crawler;
    int opacity = 16, speed = 100, size = 90, fps = 30;
    bool split = false, glass = false, fluid = false, depth = false;
    bool active() const { return pro && enabled; }
    std::wstring encode() const;
    static Performance decode(const std::wstring& text);
    bool operator==(const Performance&) const = default;
};

struct Glyph { double x, y; wchar_t character; int intensity; double clearRadius = 0; };
// Coordinates in pixels. Motion is driven by elapsed seconds, independent of frame rate.
void composeScene(std::vector<Glyph>& out, const Performance& p, double seconds,
                  int width, int height, int cell);
}
