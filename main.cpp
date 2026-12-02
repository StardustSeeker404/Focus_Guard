#include <windows.h>
#include "ctrlman.h"

HWND g_hStatus = NULL;
HWND g_hDetail = NULL;
volatile BOOL g_focusMode = FALSE;
volatile BOOL g_threadRunning = FALSE;
HANDLE g_hThread = NULL;

DWORD WINAPI MonitorThread(LPVOID) {
  while (g_focusMode) {
    KillAllJiyu();
    Sleep(500);
  }
  g_threadRunning = FALSE;
  return 0;
}

void OnSlowScan() {
  SetWindowTextW(g_hStatus, L"Focus Mode: Switching");
  SetWindowTextW(g_hDetail, L"Please wait...");
  UpdateWindow(g_hStatus);
  UpdateWindow(g_hDetail);
}

static BOOL ConfirmExit(HWND hwnd) {
  if (!g_focusMode) return TRUE;

  int ret = MessageBoxW(hwnd,
    L"This will disable the mode first! Are you sure?",
    L"Focus Guard",
    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
  if (ret != IDYES) return FALSE;

  g_focusMode = FALSE;
  SetWindowTextW(g_hStatus, L"Focus Mode: Switching");
  SetWindowTextW(g_hDetail, L"Disable the mode will take a few minutes...");
  UpdateWindow(g_hStatus);
  UpdateWindow(g_hDetail);

  RestartJiyu(OnSlowScan);
  return TRUE;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  switch (msg) {
  case WM_CREATE: {
    g_hStatus = CreateWindowW(L"STATIC", L"Focus Mode: Off",
      WS_CHILD | WS_VISIBLE | SS_CENTER,
      20, 30, 360, 40, hwnd, NULL, NULL, NULL);

    g_hDetail = CreateWindowW(L"STATIC", L"Enable Focus Mode to stay productive.",
      WS_CHILD | WS_VISIBLE | SS_CENTER,
      20, 70, 360, 30, hwnd, NULL, NULL, NULL);

    CreateWindowW(L"BUTTON", L"Enable Focus Mode",
      WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      60, 120, 140, 40, hwnd, (HMENU)1, NULL, NULL);

    CreateWindowW(L"BUTTON", L"Exit",
      WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      220, 120, 120, 40, hwnd, (HMENU)2, NULL, NULL);

    HFONT hFont = CreateFontW(22, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
      DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    SendMessageW(g_hStatus, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessageW(g_hDetail, WM_SETFONT, (WPARAM)hFont, TRUE);
    break;
  }
  case WM_COMMAND:
    if (LOWORD(wParam) == 1) {
      if (!g_focusMode) {
        g_focusMode = TRUE;
        SetWindowTextW(g_hStatus, L"Focus Mode: On");
        SetWindowTextW(g_hDetail, L"Distractions are being removed. Stay on task.");
        SetWindowTextW(GetDlgItem(hwnd, 1), L"Disable Focus Mode");

        if (!g_threadRunning) {
          g_threadRunning = TRUE;
          g_hThread = CreateThread(NULL, 0, MonitorThread, NULL, 0, NULL);
        }
      } else {
        SetWindowTextW(g_hStatus, L"Focus Mode: Switching");
        SetWindowTextW(g_hDetail, L"Disable the mode will take a few minutes...");
        UpdateWindow(g_hStatus);
        UpdateWindow(g_hDetail);

        g_focusMode = FALSE;

        BOOL ok = RestartJiyu(OnSlowScan);
        if (ok) {
          SetWindowTextW(g_hStatus, L"Focus Mode: Off");
          SetWindowTextW(g_hDetail, L"Back to being controlled. Stay productive.");
          SetWindowTextW(GetDlgItem(hwnd, 1), L"Enable Focus Mode");
        } else {
          g_focusMode = TRUE;
          SetWindowTextW(g_hStatus, L"Focus Mode: On");
          SetWindowTextW(g_hDetail, L"Oh no, that seems impossible.");
          SetWindowTextW(GetDlgItem(hwnd, 1), L"Disable Focus Mode");
        }
        UpdateWindow(g_hStatus);
        UpdateWindow(g_hDetail);
      }
    }
    if (LOWORD(wParam) == 2) {
      if (ConfirmExit(hwnd)) DestroyWindow(hwnd);
    }
    break;

  case WM_CLOSE:
    if (ConfirmExit(hwnd)) DestroyWindow(hwnd);
    return 0;

  case WM_SYSCOMMAND:
    if ((wParam & 0xFFF0) == SC_CLOSE) {
      if (ConfirmExit(hwnd)) DestroyWindow(hwnd);
      return 0;
    }
    break;

  case WM_DESTROY:
    g_focusMode = FALSE;
    PostQuitMessage(0);
    break;

  default:
    return DefWindowProcW(hwnd, msg, wParam, lParam);
  }
  return 0;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow) {
  WNDCLASSW wc = {0};
  wc.lpfnWndProc   = WndProc;
  wc.hInstance     = hInst;
  wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
  wc.lpszClassName = L"FocusGuard";
  wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
  RegisterClassW(&wc);

  HWND hwnd = CreateWindowW(L"FocusGuard", L"Focus Guard",
    WS_OVERLAPPED | WS_CAPTION | WS_MINIMIZEBOX,
    CW_USEDEFAULT, CW_USEDEFAULT, 420, 220,
    NULL, NULL, hInst, NULL);

  ShowWindow(hwnd, nCmdShow);
  UpdateWindow(hwnd);

  MSG msg;
  while (GetMessageW(&msg, NULL, 0, 0)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  return 0;
}