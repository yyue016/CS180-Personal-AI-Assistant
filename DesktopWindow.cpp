#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include "DesktopWindow.h"

bool openDesktopAppWindow(const std::wstring& url) {
    const wchar_t* browsers[] = {
        L"C:\\Program Files\\Microsoft\\Edge\\Application\\msedge.exe",
        L"C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe",
        L"C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe",
        L"C:\\Program Files (x86)\\Google\\Chrome\\Application\\chrome.exe",
    };

    // --disable-http-cache
    const std::wstring args =L"--disable-http-cache --app=" + url + L" --new-window";

    for (const wchar_t* browser : browsers) {
        const DWORD attr = GetFileAttributesW(browser);
        if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) {
            continue;
        }

        SHELLEXECUTEINFOW info{};
        info.cbSize = sizeof(info);
        info.fMask = SEE_MASK_FLAG_NO_UI;
        info.lpVerb = L"open";
        info.lpFile = browser;
        info.lpParameters = args.c_str();
        info.nShow = SW_SHOWNORMAL;

        if (ShellExecuteExW(&info)) {
            return true;
        }
    }

    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}
