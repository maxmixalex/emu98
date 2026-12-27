// The shell launches a single process. Its GUI and Qt dependencies live
// together in runtime/, without adding writable directories to PATH.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <string>

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    std::wstring path(32768, L'\0');
    const DWORD size = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
    if (!size || size >= path.size())
        return 1;
    path.resize(size);
    path.resize(path.find_last_of(L'\\') + 1);
    const std::wstring runtime = path + L"runtime";
    // Development builds use the SDK on PATH and put the GUI alongside
    // the shell. A portable install always loads from the package itself.
    // Both layouts may contain runtime/ty.exe. Only the portable layout
    // places the UI DLL and Qt dependencies under runtime/.
    const std::wstring packaged_ui = runtime + L"\\emu98-ui.dll";
    const bool packaged = GetFileAttributesW(packaged_ui.c_str()) != INVALID_FILE_ATTRIBUTES;
    const HMODULE gui =
        packaged ? LoadLibraryExW(packaged_ui.c_str(), nullptr,
                                  LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32)
                 : LoadLibraryW((path + L"emu98-ui.dll").c_str());
    using Entry = int (*)(int, char**, const wchar_t*);
    const auto run = gui ? std::bit_cast<Entry>(GetProcAddress(gui, "emu98_entry")) : nullptr;
    if (!run) {
        const std::wstring message =
            L"Emu98 could not load the desktop runtime. Extract the complete ZIP and install the "
            L"Microsoft Visual C++ x64 runtime.\n\nWindows error " +
            std::to_wstring(GetLastError());
        if (GetEnvironmentVariableW(L"EMU98_QT_TEST_LOG", nullptr, 0) ||
            GetEnvironmentVariableW(L"CI", nullptr, 0))
            std::fwprintf(stderr, L"%ls\n", message.c_str());
        else
            MessageBoxW(nullptr, message.c_str(), L"Emu98", MB_OK | MB_ICONERROR);
        return 1;
    }
    return run(__argc, __argv, packaged ? runtime.c_str() : nullptr);
}
