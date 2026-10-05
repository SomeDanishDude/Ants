#include "platform/Win32.h"

#include <windows.h>

#include "app/Settings.h"

namespace ant::win32 {

namespace {
HWND hwnd(sf::WindowHandle h) { return reinterpret_cast<HWND>(h); }

// Saved style + placement while in borderless fullscreen.
struct FullscreenSave { bool on = false; LONG_PTR style = 0, exStyle = 0; WINDOWPLACEMENT wp{sizeof(WINDOWPLACEMENT)}; };
FullscreenSave g_fs;
}

float dpiScale(sf::WindowHandle h) {
    const UINT dpi = GetDpiForWindow(hwnd(h));
    return dpi ? float(dpi) / 96.f : 1.f;
}

void applyPlacement(sf::WindowHandle h, const WindowState& s) {
    WINDOWPLACEMENT wp{sizeof(WINDOWPLACEMENT)};
    GetWindowPlacement(hwnd(h), &wp);
    if (s.valid) {
        RECT r{s.x, s.y, s.x + s.w, s.y + s.h};
        // keep it on a monitor that still exists
        HMONITOR m = MonitorFromRect(&r, MONITOR_DEFAULTTONULL);
        if (m) wp.rcNormalPosition = r;
    }
    wp.showCmd = !s.valid || s.maximized ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
    SetWindowPlacement(hwnd(h), &wp);
}

void readPlacement(sf::WindowHandle h, WindowState& s) {
    WINDOWPLACEMENT wp{sizeof(WINDOWPLACEMENT)};
    if (g_fs.on) wp = g_fs.wp;
    else if (!GetWindowPlacement(hwnd(h), &wp)) return;
    const RECT& r = wp.rcNormalPosition;
    s.valid = true;
    s.x = r.left; s.y = r.top; s.w = r.right - r.left; s.h = r.bottom - r.top;
    s.maximized = wp.showCmd == SW_SHOWMAXIMIZED || (g_fs.on ? (wp.flags & WPF_RESTORETOMAXIMIZED) != 0 : IsZoomed(hwnd(h)) != 0);
}

void setBorderlessFullscreen(sf::WindowHandle h, bool on) {
    HWND w = hwnd(h);
    if (on == g_fs.on) return;
    if (on) {
        g_fs.style = GetWindowLongPtrW(w, GWL_STYLE);
        g_fs.exStyle = GetWindowLongPtrW(w, GWL_EXSTYLE);
        g_fs.wp.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(w, &g_fs.wp);
        if (IsZoomed(w)) g_fs.wp.flags |= WPF_RESTORETOMAXIMIZED;
        MONITORINFO mi{sizeof(MONITORINFO)};
        GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &mi);
        SetWindowLongPtrW(w, GWL_STYLE, (g_fs.style & ~LONG_PTR(WS_OVERLAPPEDWINDOW)) | WS_POPUP | WS_VISIBLE);
        SetWindowLongPtrW(w, GWL_EXSTYLE, g_fs.exStyle & ~LONG_PTR(WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE));
        const RECT& r = mi.rcMonitor;
        SetWindowPos(w, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
        g_fs.on = true;
    } else {
        SetWindowLongPtrW(w, GWL_STYLE, g_fs.style);
        SetWindowLongPtrW(w, GWL_EXSTYLE, g_fs.exStyle);
        g_fs.on = false;
        SetWindowPos(w, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        SetWindowPlacement(w, &g_fs.wp);
    }
}

bool isMinimized(sf::WindowHandle h) { return IsIconic(hwnd(h)) != 0; }

void setAppIcon(sf::WindowHandle h) {
    HINSTANCE inst = GetModuleHandleW(nullptr);
    if (HICON big = static_cast<HICON>(LoadImageW(inst, L"IDI_APPICON", IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0)))
        SendMessageW(hwnd(h), WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(big));
    if (HICON small = static_cast<HICON>(LoadImageW(inst, L"IDI_APPICON", IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0)))
        SendMessageW(hwnd(h), WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(small));
}

} // namespace ant::win32
