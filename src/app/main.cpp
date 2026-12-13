#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>

#include "app/app.hpp"
#include "core/log.hpp"

// Common Controls v6: needed for header sort arrows and themed controls.
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand)
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    INITCOMMONCONTROLSEX controls{};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&controls);

    if (FAILED(OleInitialize(nullptr))) {
        fc::Log::error(L"OleInitialize failed");
        return 1;
    }

    fc::Path folder;
    int argc = 0;
    if (wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc)) {
        if (argc > 1) {
            folder = argv[1];
        }
        LocalFree(argv);
    }

    int exitCode = 0;
    {
        fc::app::App app;
        if (auto started = app.start(instance, showCommand, folder); !started.ok()) {
            fc::Log::error(started.error().message);
            exitCode = 1;
        } else {
            exitCode = app.run();
        }
    }

    OleUninitialize();
    return exitCode;
}
