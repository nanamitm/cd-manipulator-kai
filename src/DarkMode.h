#pragma once
#include <windows.h>

// Values persisted in CdManipulator.ini [General] DarkMode.
enum { DARKMODE_LIGHT = 0, DARKMODE_DARK = 1, DARKMODE_SYSTEM = 2 };
void DarkMode_Initialize(int mode);
void DarkMode_Uninitialize();
void DarkMode_ApplyWindow(HWND window);
void DarkMode_SetMode(int mode);
bool DarkMode_IsDark();
bool DarkMode_PaintBitmapButton(HWND window, HBITMAP bitmap);
int DarkMode_MessageBox(HWND owner, LPCSTR text, LPCSTR caption, UINT type);
