#pragma once
#include <windows.h>
#include <string>

typedef void (*SlowScanCallback)(void);

BOOL IsJiyuProcess(const wchar_t* exeName);
int KillAllJiyu();
std::wstring FindJiyuInstallDir();
std::wstring GetLastJiyuPath();
BOOL RestartJiyu(SlowScanCallback onSlowScan = NULL);