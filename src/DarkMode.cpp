#include <windows.h>
#include <commctrl.h>
#include <uxtheme.h>
#include "Darkmodelib.h"
#include "DarkMode.h"

namespace {
HHOOK dialogHook = nullptr;
DWORD uiThread = 0;
int currentMode = DARKMODE_SYSTEM;
bool darkEnabled = false;
constexpr wchar_t themedWindow[] = L"CDManipulatorKai.DarkMode";
constexpr UINT_PTR windowSubclassId = 1;

bool IsDialog(HWND window)
{
    wchar_t name[32] = {};
    GetClassNameW(window, name, _countof(name));
    return lstrcmpW(name, L"#32770") == 0;
}

bool IsMessageBox(HWND window)
{
    if (!IsDialog(window) || (GetWindowLongPtr(window, GWL_STYLE) & WS_CHILD)) return false;
    bool text = false, button = false;
    for (HWND child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
        wchar_t name[32] = {};
        GetClassNameW(child, name, _countof(name));
        if (lstrcmpiW(name, L"Static") == 0) {
            text |= GetDlgCtrlID(child) == 0xffff;
        } else if (lstrcmpiW(name, L"Button") == 0 &&
                   GetDlgCtrlID(child) >= IDOK && GetDlgCtrlID(child) <= IDCONTINUE) {
            button = true;
        } else return false;
    }
    return text && button;
}

void Configure(int mode)
{
    currentMode = mode >= DARKMODE_LIGHT && mode <= DARKMODE_SYSTEM ? mode : DARKMODE_SYSTEM;
    if (currentMode == DARKMODE_SYSTEM) dmlib::setDarkModeConfig();
    else dmlib::setDarkModeConfigEx(static_cast<UINT>(currentMode == DARKMODE_DARK ?
        dmlib::DarkModeType::dark : dmlib::DarkModeType::light));
    dmlib::setDefaultColors(true);
    darkEnabled = currentMode != DARKMODE_LIGHT && dmlib::isEnabled();
}

BOOL CALLBACK RefreshChild(HWND window, LPARAM)
{
    if (GetPropW(window, themedWindow)) DarkMode_ApplyWindow(window);
    return TRUE;
}

BOOL CALLBACK RefreshWindow(HWND window, LPARAM)
{
    if (GetPropW(window, themedWindow)) DarkMode_ApplyWindow(window);
    EnumChildWindows(window, RefreshChild, 0);
    return TRUE;
}

LRESULT CALLBACK WindowSubclass(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
                               UINT_PTR id, DWORD_PTR messageBox)
{
    if (message == WM_SETTINGCHANGE && currentMode == DARKMODE_SYSTEM &&
        dmlib::handleSettingChange(lParam)) {
        DarkMode_SetMode(DARKMODE_SYSTEM);
    } else if (message == WM_PAINT && messageBox && darkEnabled) {
        // Native message boxes otherwise paint a light button footer themselves.
        PAINTSTRUCT paint;
        RECT rect;
        GetClientRect(window, &rect);
        HDC dc = BeginPaint(window, &paint);
        FillRect(dc, &rect, dmlib::getDlgBackgroundBrush());
        EndPaint(window, &paint);
        return 0;
    } else if (message == WM_NCDESTROY) {
        RemovePropW(window, themedWindow);
        RemoveWindowSubclass(window, WindowSubclass, id);
    }
    return DefSubclassProc(window, message, wParam, lParam);
}

LRESULT CALLBACK DialogHook(int code, WPARAM wParam, LPARAM lParam)
{
    if (code == HC_ACTION) {
        const auto* msg = reinterpret_cast<const CWPRETSTRUCT*>(lParam);
        if (msg->message == WM_INITDIALOG) DarkMode_ApplyWindow(msg->hwnd);
    }
    return CallNextHookEx(dialogHook, code, wParam, lParam);
}
}

void DarkMode_Initialize(int mode)
{
    uiThread = GetCurrentThreadId();
    dmlib::initDarkMode();
    Configure(mode);
    // Keep the hook in light mode too, so already-open dialogs can switch later.
    dialogHook = SetWindowsHookExW(WH_CALLWNDPROCRET, DialogHook, nullptr, uiThread);
}

void DarkMode_Uninitialize()
{
    if (dialogHook) UnhookWindowsHookEx(dialogHook);
    dialogHook = nullptr;
}

bool DarkMode_IsDark() { return darkEnabled; }

void DarkMode_ApplyWindow(HWND window)
{
    if (!window) return;
    SetPropW(window, themedWindow, reinterpret_cast<HANDLE>(1));
    SetWindowSubclass(window, WindowSubclass, windowSubclassId, IsMessageBox(window));
    if (darkEnabled) {
        dmlib::setDarkWndNotifySafe(window);
        dmlib::setWindowEraseBgSubclass(window);
        if (GetMenu(window)) dmlib::setWindowMenuBarSubclass(window);
    } else {
        dmlib::setChildCtrlsTheme(window);
    }
    if (IsDialog(window) && (GetWindowLongPtr(window, GWL_STYLE) & WS_CHILD))
        EnableThemeDialogTexture(window, darkEnabled ? ETDT_DISABLE : ETDT_ENABLETAB);
    if (!(GetWindowLongPtr(window, GWL_STYLE) & WS_CHILD)) dmlib::setDarkTitleBar(window);
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}

void DarkMode_SetMode(int mode)
{
    Configure(mode);
    // Includes hidden log/TOC frames and any open modal or modeless dialogs.
    EnumThreadWindows(uiThread, RefreshWindow, 0);
}

// The original bitmap buttons use white as their image background.
// Draw that color transparently while leaving external skins unchanged.
bool DarkMode_PaintBitmapButton(HWND window, HBITMAP bitmap)
{
    if (!darkEnabled || !bitmap) return false;
    BITMAP info = {};
    if (!GetObject(bitmap, sizeof(info), &info)) return false;
    RECT rect;
    POINT cursor;
    GetClientRect(window, &rect);
    GetCursorPos(&cursor);
    ScreenToClient(window, &cursor);
    const bool enabled = IsWindowEnabled(window) != FALSE;
    const bool hot = enabled && PtInRect(&rect, cursor);
    const bool pressed = (SendMessage(window, BM_GETSTATE, 0, 0) & BST_PUSHED) != 0;
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(window, &paint);
    FillRect(dc, &rect, hot ? dmlib::getHotBackgroundBrush() : dmlib::getCtrlBackgroundBrush());
    HBRUSH edge = CreateSolidBrush(enabled && (hot || GetFocus() == window) ?
        dmlib::getHotEdgeColor() : dmlib::getEdgeColor());
    FrameRect(dc, &rect, edge);
    DeleteObject(edge);
    HDC source = CreateCompatibleDC(dc);
    HGDIOBJ old = SelectObject(source, bitmap);
    const int offset = pressed ? 1 : 0;
    TransparentBlt(dc, (rect.right - info.bmWidth) / 2 + offset,
        (rect.bottom - info.bmHeight) / 2 + offset, info.bmWidth, info.bmHeight,
        source, 0, 0, info.bmWidth, info.bmHeight, RGB(255, 255, 255));
    SelectObject(source, old);
    DeleteDC(source);
    if (GetFocus() == window && !(SendMessage(window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS)) {
        InflateRect(&rect, -3, -3);
        DrawFocusRect(dc, &rect);
    }
    EndPaint(window, &paint);
    return true;
}

int DarkMode_MessageBox(HWND owner, LPCSTR text, LPCSTR caption, UINT type)
{
    // WriteThread has confirmation boxes on its own worker thread.
    HHOOK hook = GetCurrentThreadId() == uiThread ? nullptr :
        SetWindowsHookExW(WH_CALLWNDPROCRET, DialogHook, nullptr, GetCurrentThreadId());
    const int result = MessageBoxA(owner, text, caption, type);
    if (hook) UnhookWindowsHookEx(hook);
    return result;
}
