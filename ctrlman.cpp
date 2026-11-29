#include "ctrlman.h"
#include <tlhelp32.h>
#include <cwctype>

static std::wstring g_lastJiyuPath;

std::wstring GetLastJiyuPath() {
  return g_lastJiyuPath;
}

static const wchar_t* wcsistr(const wchar_t* haystack, const wchar_t* needle) {
  if (!*needle) return haystack;
  for (; *haystack; ++haystack) {
    const wchar_t* h = haystack;
    const wchar_t* n = needle;
    while (*h && *n && towlower(*h) == towlower(*n)) { ++h; ++n; }
    if (!*n) return haystack;
  }
  return NULL;
}

BOOL IsJiyuProcess(const wchar_t* exeName) {
  const wchar_t* keywords[] = { L"student", L"jiyu", L"topdomain", L"mythware" };
  for (auto kw : keywords) {
    if (wcsistr(exeName, kw) != NULL) return TRUE;
  }
  return FALSE;
}

int KillAllJiyu() {
  int killed = 0;
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE) return 0;

  PROCESSENTRY32W pe = { sizeof(pe) };
  if (Process32FirstW(snap, &pe)) {
    do {
      if (IsJiyuProcess(pe.szExeFile)) {
        HANDLE h = OpenProcess(
          PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION,
          FALSE, pe.th32ProcessID);
        if (h) {
          wchar_t path[MAX_PATH] = {0};
          DWORD size = MAX_PATH;
          if (QueryFullProcessImageNameW(h, 0, path, &size) && size > 0) {
            g_lastJiyuPath = path;
          }
          if (TerminateProcess(h, 0)) killed++;
          CloseHandle(h);
        }
      }
    } while (Process32NextW(snap, &pe));
  }
  CloseHandle(snap);
  return killed;
}

std::wstring FindJiyuInstallDir() {
  const wchar_t* roots[] = {
    L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
    L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall"
  };

  for (auto root : roots) {
    HKEY hRoot;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, root, 0, KEY_READ, &hRoot) != ERROR_SUCCESS)
      continue;

    DWORD index = 0;
    wchar_t subKey[256];
    DWORD subKeyLen;

    while (true) {
      subKeyLen = 256;
      if (RegEnumKeyExW(hRoot, index++, subKey, &subKeyLen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
        break;

      HKEY hSub;
      if (RegOpenKeyExW(hRoot, subKey, 0, KEY_READ, &hSub) != ERROR_SUCCESS)
        continue;

      wchar_t displayName[512] = {0};
      DWORD size = sizeof(displayName);
      DWORD type = 0;

      if (RegQueryValueExW(hSub, L"DisplayName", NULL, &type, (LPBYTE)displayName, &size) == ERROR_SUCCESS) {
        if (wcsistr(displayName, L"Mythware") || wcsstr(displayName, L"极域")) {
          wchar_t installLoc[1024] = {0};
          size = sizeof(installLoc);
          if (RegQueryValueExW(hSub, L"InstallLocation", NULL, &type, (LPBYTE)installLoc, &size) == ERROR_SUCCESS) {
            std::wstring dir = installLoc;
            RegCloseKey(hSub);
            RegCloseKey(hRoot);
            return dir;
          }
        }
      }
      RegCloseKey(hSub);
    }
    RegCloseKey(hRoot);
  }
  return L"";
}

static std::wstring FindExeUnder(const std::wstring& dir, int depth) {
  if (depth <= 0) return L"";

  std::wstring pattern = dir + L"\\*";
  WIN32_FIND_DATAW fd;
  HANDLE hFind = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &fd,
    FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH);
  if (hFind == INVALID_HANDLE_VALUE) return L"";

  std::wstring found;
  do {
    if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
      continue;

    std::wstring full = dir + L"\\" + fd.cFileName;

    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
      if (_wcsicmp(fd.cFileName, L"Windows") == 0 ||
          _wcsicmp(fd.cFileName, L"$Recycle.Bin") == 0 ||
          _wcsicmp(fd.cFileName, L"System Volume Information") == 0 ||
          _wcsicmp(fd.cFileName, L"Recovery") == 0 ||
          _wcsicmp(fd.cFileName, L"PerfLogs") == 0)
        continue;

      found = FindExeUnder(full, depth - 1);
      if (!found.empty()) break;
    } else {
      if (_wcsicmp(fd.cFileName, L"StudentMain.exe") == 0) {
        found = full;
        break;
      }
    }
  } while (FindNextFileW(hFind, &fd));

  FindClose(hFind);
  return found;
}

static std::wstring FindJiyuByService() {
  HKEY hRoot;
  if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services",
      0, KEY_READ, &hRoot) != ERROR_SUCCESS)
    return L"";

  DWORD index = 0;
  wchar_t subKey[256];
  DWORD subKeyLen;
  std::wstring result;

  while (true) {
    subKeyLen = 256;
    if (RegEnumKeyExW(hRoot, index++, subKey, &subKeyLen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
      break;

    HKEY hSub;
    if (RegOpenKeyExW(hRoot, subKey, 0, KEY_READ, &hSub) != ERROR_SUCCESS)
      continue;

    wchar_t imagePath[1024] = {0};
    DWORD size = sizeof(imagePath);
    DWORD type = 0;
    if (RegQueryValueExW(hSub, L"ImagePath", NULL, &type, (LPBYTE)imagePath, &size) == ERROR_SUCCESS) {
      std::wstring p = imagePath;
      if (!p.empty() && p.front() == L'"') {
        size_t end = p.find(L'"', 1);
        if (end != std::wstring::npos) p = p.substr(1, end - 1);
      } else {
        size_t sp = p.find(L' ');
        if (sp != std::wstring::npos) p = p.substr(0, sp);
      }
      size_t slash = p.find_last_of(L"\\");
      std::wstring fname = (slash == std::wstring::npos) ? p : p.substr(slash + 1);
      if (_wcsicmp(fname.c_str(), L"StudentMain.exe") == 0) {
        result = p;
        RegCloseKey(hSub);
        break;
      }
    }
    RegCloseKey(hSub);
  }
  RegCloseKey(hRoot);
  return result;
}

static std::wstring FindJiyuByDrives() {
  DWORD drives = GetLogicalDrives();
  for (int i = 0; i < 26; ++i) {
    if (!(drives & (1 << i))) continue;
    wchar_t root[4] = { (wchar_t)(L'A' + i), L':', L'\\', 0 };
    if (GetDriveTypeW(root) != DRIVE_FIXED) continue;
    std::wstring found = FindExeUnder(root, 3);
    if (!found.empty()) return found;
  }
  return L"";
}

BOOL RestartJiyu(SlowScanCallback onSlowScan) {
  std::wstring exePath;

  if (!g_lastJiyuPath.empty() &&
      GetFileAttributesW(g_lastJiyuPath.c_str()) != INVALID_FILE_ATTRIBUTES) {
    exePath = g_lastJiyuPath;
  }

  if (exePath.empty()) {
    std::wstring dir = FindJiyuInstallDir();
    if (!dir.empty()) {
      if (dir.back() == L'\\') dir.pop_back();
      std::wstring candidate = dir + L"\\StudentMain.exe";
      if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES)
        exePath = candidate;
    }
  }

  if (exePath.empty()) {
    std::wstring svc = FindJiyuByService();
    if (!svc.empty() && GetFileAttributesW(svc.c_str()) != INVALID_FILE_ATTRIBUTES)
      exePath = svc;
  }

  if (exePath.empty() && onSlowScan)
    onSlowScan();

  if (exePath.empty()) {
    exePath = FindExeUnder(L"C:\\Program Files", 4);
    if (exePath.empty())
      exePath = FindExeUnder(L"C:\\Program Files (x86)", 4);
  }

  if (exePath.empty())
    exePath = FindJiyuByDrives();

  if (exePath.empty()) return FALSE;

  std::wstring workDir = exePath;
  size_t pos = workDir.find_last_of(L"\\");
  if (pos != std::wstring::npos) workDir = workDir.substr(0, pos);

  STARTUPINFOW si = { sizeof(si) };
  PROCESS_INFORMATION pi = {0};

  BOOL ok = CreateProcessW(
    exePath.c_str(), NULL, NULL, NULL, FALSE, 0, NULL,
    workDir.c_str(), &si, &pi);

  if (ok) {
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
  }
  return ok;
}