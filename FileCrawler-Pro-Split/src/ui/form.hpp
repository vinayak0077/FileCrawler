#pragma once
#include "ui/theme.hpp"
#include <string>
#include <vector>

namespace fc::ui {

// Native modal container shared by archive, conflict and properties forms.
class Form {
public:
    explicit Form(const Theme& value) : theme(value) {}
    virtual ~Form();
    Form(const Form&) = delete;
    Form& operator=(const Form&) = delete;
    int run(HWND owner, LPCWSTR title, int width, int height, int initial);
protected:
    virtual void build() = 0;
    virtual bool event(UINT msg, WPARAM wp, LPARAM lp) = 0;
    virtual void closing() {}
    HWND add(LPCWSTR cls, LPCWSTR text, int id, int x, int y, int w, int h, DWORD style = 0);
    void button(LPCWSTR text, int id, int x, int y, int w, bool primary = false);
    std::wstring read(int id) const;
    Theme theme;
    HWND dlg{};
private:
    static INT_PTR CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    void layout(int dpi, const RECT* target);
    struct Child { HWND hwnd; int x, y, w, h; };
    std::vector<Child> children_;
    HFONT font_{};
    int width_{}, height_{}, initial_{};
    LPCWSTR title_{};
};
} // namespace fc::ui
