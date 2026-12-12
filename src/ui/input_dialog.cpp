#include "ui/input_dialog.hpp"

#include <vector>

namespace fc::ui {

namespace {

constexpr WORD kLabelId = 100;
constexpr WORD kEditId = 101;
constexpr WORD kClassButton = 0x0080;
constexpr WORD kClassEdit = 0x0081;
constexpr WORD kClassStatic = 0x0082;

struct PromptState {
    const wchar_t* label;
    const std::wstring* initial;
    std::wstring result;
};

// Builds an in-memory DLGTEMPLATE so the dialog manager gives us Tab, Enter and Esc handling.
class TemplateBuilder {
public:
    void word(WORD value) { data_.push_back(value); }
    void dword(DWORD value)
    {
        word(static_cast<WORD>(value & 0xFFFFu));
        word(static_cast<WORD>(value >> 16));
    }
    void text(const wchar_t* value)
    {
        while (*value != L'\0') {
            word(static_cast<WORD>(*value++));
        }
        word(0);
    }
    void item(DWORD style, short x, short y, short cx, short cy, WORD id, WORD controlClass,
              const wchar_t* title)
    {
        if (data_.size() % 2 != 0) {
            word(0); // each DLGITEMTEMPLATE must start on a DWORD boundary
        }
        dword(style | WS_CHILD | WS_VISIBLE);
        dword(0);
        word(static_cast<WORD>(x));
        word(static_cast<WORD>(y));
        word(static_cast<WORD>(cx));
        word(static_cast<WORD>(cy));
        word(id);
        word(0xFFFF);
        word(controlClass);
        text(title);
        word(0); // no creation data
    }
    const std::vector<WORD>& data() const { return data_; }

private:
    std::vector<WORD> data_;
};

std::vector<WORD> buildTemplate(const wchar_t* title)
{
    TemplateBuilder builder;
    builder.dword(DS_MODALFRAME | DS_SETFONT | DS_CENTER | WS_POPUP | WS_CAPTION | WS_SYSMENU);
    builder.dword(0);
    builder.word(4); // control count
    builder.word(0);
    builder.word(0);
    builder.word(220);
    builder.word(62);
    builder.word(0); // no menu
    builder.word(0); // default dialog class
    builder.text(title);
    builder.word(9);
    builder.text(L"Segoe UI");
    builder.item(SS_LEFT, 8, 8, 204, 10, kLabelId, kClassStatic, L"");
    builder.item(WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL, 8, 20, 204, 14, kEditId, kClassEdit, L"");
    builder.item(WS_TABSTOP | BS_DEFPUSHBUTTON, 100, 42, 50, 14, IDOK, kClassButton, L"OK");
    builder.item(WS_TABSTOP | BS_PUSHBUTTON, 156, 42, 50, 14, IDCANCEL, kClassButton, L"Cancel");
    return builder.data();
}

INT_PTR CALLBACK promptProc(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_INITDIALOG: {
        auto* state = reinterpret_cast<PromptState*>(lParam);
        SetWindowLongPtrW(dialog, DWLP_USER, reinterpret_cast<LONG_PTR>(state));
        SetDlgItemTextW(dialog, kLabelId, state->label);
        SetDlgItemTextW(dialog, kEditId, state->initial->c_str());
        // Select the name but not the extension.
        const size_t dot = state->initial->find_last_of(L'.');
        const LPARAM end = (dot == std::wstring::npos || dot == 0) ? -1 : static_cast<LPARAM>(dot);
        SendDlgItemMessageW(dialog, kEditId, EM_SETSEL, 0, end);
        SetFocus(GetDlgItem(dialog, kEditId));
        return FALSE; // we set the focus ourselves
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK) {
            auto* state = reinterpret_cast<PromptState*>(GetWindowLongPtrW(dialog, DWLP_USER));
            const int length = GetWindowTextLengthW(GetDlgItem(dialog, kEditId));
            state->result.assign(static_cast<size_t>(length) + 1, L'\0');
            GetDlgItemTextW(dialog, kEditId, state->result.data(), length + 1);
            state->result.resize(static_cast<size_t>(length));
            EndDialog(dialog, IDOK);
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL) {
            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }
        break;
    default:
        break;
    }
    return FALSE;
}

} // namespace

std::optional<std::wstring> promptForText(HWND owner, const wchar_t* title, const wchar_t* label,
                                          const std::wstring& initial)
{
    PromptState state{label, &initial, {}};
    const std::vector<WORD> dialogTemplate = buildTemplate(title);
    const INT_PTR choice = DialogBoxIndirectParamW(
        GetModuleHandleW(nullptr), reinterpret_cast<LPCDLGTEMPLATEW>(dialogTemplate.data()), owner,
        &promptProc, reinterpret_cast<LPARAM>(&state));
    if (choice != IDOK) {
        return std::nullopt;
    }
    return state.result;
}

} // namespace fc::ui
