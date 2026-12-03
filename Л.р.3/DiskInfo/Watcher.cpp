/*
 * Файл:        Watcher.cpp
 * Призначення: відстеження змін у каталозі. Режим 1: п'ять сповіщень FindFirstChangeNotification
 *              (по одному на прапор), WaitForMultipleObjects/WaitForSingleObject, визначення імені файлу
 *              порівнянням знімків каталогу. Режим 2: ReadDirectoryChangesW (точні імена і дії).
 *              Кожна подія записується у log: час | тип події | ім'я файлу.
 * Автор:       Грицай Д.В.
 */
#include "Watcher.h"
#include <cstdio>
#include <map>
#include <vector>

struct FILTER {
  DWORD       dwFlag;
  const char *szName;
  const char *szMeaning;
};

static const FILTER g_aFilters[] = {
  { FILE_NOTIFY_CHANGE_FILE_NAME,  "FILE_NOTIFY_CHANGE_FILE_NAME",  "створення, видалення, перейменування файлу" },
  { FILE_NOTIFY_CHANGE_DIR_NAME,   "FILE_NOTIFY_CHANGE_DIR_NAME",   "створення, видалення, перейменування каталогу" },
  { FILE_NOTIFY_CHANGE_LAST_WRITE, "FILE_NOTIFY_CHANGE_LAST_WRITE", "зміна часу останнього запису (модифікація)" },
  { FILE_NOTIFY_CHANGE_ATTRIBUTES, "FILE_NOTIFY_CHANGE_ATTRIBUTES", "зміна атрибутів" },
  { FILE_NOTIFY_CHANGE_SIZE,       "FILE_NOTIFY_CHANGE_SIZE",       "зміна розміру файлу" },
};
static const int N_FILTERS = (int)(sizeof(g_aFilters) / sizeof(g_aFilters[0]));

struct ENTRY {
  unsigned long long ullSize;
  FILETIME           ftWrite;
  DWORD              dwAttr;
};
typedef std::map<std::wstring, ENTRY> SNAPSHOT;

static FILE *g_fLog = NULL;

/* Запис події: на екран і в log-файл */
static void LogEvent(const std::string &szType, const std::string &szName) {
  std::string szLine = NowStamp() + " | " + szType + " | " + szName;
  Out("%s\n", szLine.c_str());
  if (g_fLog) {
    fprintf(g_fLog, "%s\n", szLine.c_str());
    fflush(g_fLog);
  }
}

/* Знімок вмісту каталогу (лише верхній рівень, як і сповіщення з bWatchSubtree = FALSE) */
static SNAPSHOT TakeSnapshot(const std::wstring &wszDir) {
  SNAPSHOT        snap;
  WIN32_FIND_DATAW fd;
  HANDLE hFind = FindFirstFileW((wszDir + L"\\*").c_str(), &fd);
  if (hFind == INVALID_HANDLE_VALUE) return snap;
  do {
    if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
    ENTRY e;
    e.ullSize = ((unsigned long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
    e.ftWrite = fd.ftLastWriteTime;
    e.dwAttr  = fd.dwFileAttributes;
    snap[fd.cFileName] = e;
  } while (FindNextFileW(hFind, &fd));
  FindClose(hFind);
  return snap;
}

static std::string AttrText(DWORD dwAttr) {
  std::string sz;
  if (dwAttr & FILE_ATTRIBUTE_READONLY) sz += "R";
  if (dwAttr & FILE_ATTRIBUTE_HIDDEN)   sz += "H";
  if (dwAttr & FILE_ATTRIBUTE_SYSTEM)   sz += "S";
  if (dwAttr & FILE_ATTRIBUTE_ARCHIVE)  sz += "A";
  return sz.empty() ? "-" : sz;
}

/* Порівняння знімків: які файли створено, видалено, змінено (розмір / час / атрибути) */
static int DiffSnapshots(const SNAPSHOT &snOld, const SNAPSHOT &snNew) {
  int nEvents = 0;
  for (auto &p : snNew) {
    auto it = snOld.find(p.first);
    std::string szName = WideToUtf8(p.first);
    bool bDir = (p.second.dwAttr & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (it == snOld.end()) {
      LogEvent(bDir ? "КАТАЛОГ СТВОРЕНО (DIR_NAME)" : "ФАЙЛ СТВОРЕНО (FILE_NAME)", szName); nEvents++;
      continue;
    }
    if (!bDir && it->second.ullSize != p.second.ullSize) {
      LogEvent("ЗМІНА РОЗМІРУ (SIZE): " + Group(it->second.ullSize) + " -> " + Group(p.second.ullSize) + " байт", szName); nEvents++;
    }
    if (!bDir && CompareFileTime(&it->second.ftWrite, &p.second.ftWrite) != 0) {
      LogEvent("МОДИФІКАЦІЯ (LAST_WRITE)", szName); nEvents++;
    }
    if (it->second.dwAttr != p.second.dwAttr) {
      LogEvent("ЗМІНА АТРИБУТІВ (ATTRIBUTES): " + AttrText(it->second.dwAttr) + " -> " + AttrText(p.second.dwAttr), szName); nEvents++;
    }
  }
  for (auto &p : snOld) {
    if (snNew.find(p.first) == snNew.end()) {
      bool bDir = (p.second.dwAttr & FILE_ATTRIBUTE_DIRECTORY) != 0;
      LogEvent(bDir ? "КАТАЛОГ ВИДАЛЕНО (DIR_NAME)" : "ФАЙЛ ВИДАЛЕНО (FILE_NAME)", WideToUtf8(p.first)); nEvents++;
    }
  }
  return nEvents;
}

/* ---- Режим 1: FindFirstChangeNotification ---- */
static int WatchWithNotifications(const std::wstring &wszDir, int nSeconds) {
  HANDLE ahChange[N_FILTERS];
  for (int i = 0; i < N_FILTERS; i++) {
    ahChange[i] = FindFirstChangeNotificationW(wszDir.c_str(), FALSE, g_aFilters[i].dwFlag);
    if (ahChange[i] == INVALID_HANDLE_VALUE) {
      Out("FindFirstChangeNotification(%s): %s\n", g_aFilters[i].szName, ErrorText(GetLastError()).c_str());
      for (int j = 0; j < i; j++) FindCloseChangeNotification(ahChange[j]);
      return 1;
    }
  }
  Out("Режим FindFirstChangeNotification: стежимо за п'ятьма прапорами, Ctrl+C - зупинити.\n");
  SNAPSHOT snPrev = TakeSnapshot(wszDir);
  DWORD    dwStart = GetTickCount();
  int      nTotal = 0;
  while (!g_lStop && (nSeconds <= 0 || (GetTickCount() - dwStart) < (DWORD)nSeconds * 1000)) {
    DWORD dwWait = WaitForMultipleObjects(N_FILTERS, ahChange, FALSE, 250);
    if (dwWait == WAIT_TIMEOUT) continue;
    if (dwWait == WAIT_FAILED) { Out("WaitForMultipleObjects: %s\n", ErrorText(GetLastError()).c_str()); break; }
    Sleep(150);                                   /* дати ОС завершити серію змін */
    std::string szFired;
    for (int i = 0; i < N_FILTERS; i++) {         /* які саме прапори спрацювали */
      if (WaitForSingleObject(ahChange[i], 0) == WAIT_OBJECT_0) {
        szFired += std::string(szFired.empty() ? "" : ", ") + g_aFilters[i].szName;
        FindNextChangeNotification(ahChange[i]);  /* перевзвести сповіщення */
      }
    }
    SNAPSHOT snNow = TakeSnapshot(wszDir);
    int nEvents = DiffSnapshots(snPrev, snNow);
    nTotal += nEvents;
    if (nEvents == 0) LogEvent("СПОВІЩЕННЯ без видимих змін", "(" + szFired + ")");
    snPrev = snNow;
  }
  for (int i = 0; i < N_FILTERS; i++) FindCloseChangeNotification(ahChange[i]);
  Out("Спостереження завершено, зафіксовано подій: %d\n", nTotal);
  return 0;
}

/* ---- Режим 2: ReadDirectoryChangesW ---- */
static int WatchWithRdcw(const std::wstring &wszDir, int nSeconds) {
  HANDLE hDir = CreateFileW(wszDir.c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
  if (hDir == INVALID_HANDLE_VALUE) {
    Out("CreateFile (каталог): %s\n", ErrorText(GetLastError()).c_str());
    return 1;
  }
  Out("Режим ReadDirectoryChangesW: точні імена і дії, Ctrl+C - зупинити.\n");
  std::vector<BYTE> abBuf(64 * 1024);
  OVERLAPPED ov;
  memset(&ov, 0, sizeof(ov));
  ov.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
  DWORD dwStart = GetTickCount();
  int   nTotal = 0;
  const DWORD dwMask = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE |
                       FILE_NOTIFY_CHANGE_ATTRIBUTES | FILE_NOTIFY_CHANGE_SIZE;
  while (!g_lStop && (nSeconds <= 0 || (GetTickCount() - dwStart) < (DWORD)nSeconds * 1000)) {
    ResetEvent(ov.hEvent);
    DWORD dwRet = 0;
    if (!ReadDirectoryChangesW(hDir, abBuf.data(), (DWORD)abBuf.size(), FALSE, dwMask, &dwRet, &ov, NULL) && GetLastError() != ERROR_IO_PENDING) {
      Out("ReadDirectoryChangesW: %s\n", ErrorText(GetLastError()).c_str());
      break;
    }
    DWORD dwWait;
    while ((dwWait = WaitForSingleObject(ov.hEvent, 250)) == WAIT_TIMEOUT) {
      if (g_lStop || (nSeconds > 0 && (GetTickCount() - dwStart) >= (DWORD)nSeconds * 1000)) break;
    }
    if (dwWait != WAIT_OBJECT_0) { CancelIo(hDir); WaitForSingleObject(ov.hEvent, 1000); break; }
    if (!GetOverlappedResult(hDir, &ov, &dwRet, FALSE) || dwRet == 0) continue;
    BYTE *lpb = abBuf.data();
    for (;;) {
      FILE_NOTIFY_INFORMATION *lpInfo = (FILE_NOTIFY_INFORMATION *)lpb;
      std::wstring wszName(lpInfo->FileName, lpInfo->FileNameLength / sizeof(wchar_t));
      const char *szAction = "?";
      switch (lpInfo->Action) {
        case FILE_ACTION_ADDED:            szAction = "СТВОРЕНО (FILE_ACTION_ADDED)"; break;
        case FILE_ACTION_REMOVED:          szAction = "ВИДАЛЕНО (FILE_ACTION_REMOVED)"; break;
        case FILE_ACTION_MODIFIED:         szAction = "ЗМІНЕНО (FILE_ACTION_MODIFIED)"; break;
        case FILE_ACTION_RENAMED_OLD_NAME: szAction = "ПЕРЕЙМЕНОВАНО: старе ім'я (FILE_ACTION_RENAMED_OLD_NAME)"; break;
        case FILE_ACTION_RENAMED_NEW_NAME: szAction = "ПЕРЕЙМЕНОВАНО: нове ім'я (FILE_ACTION_RENAMED_NEW_NAME)"; break;
      }
      LogEvent(szAction, WideToUtf8(wszName));
      nTotal++;
      if (lpInfo->NextEntryOffset == 0) break;
      lpb += lpInfo->NextEntryOffset;
    }
  }
  CloseHandle(ov.hEvent);
  CloseHandle(hDir);
  Out("Спостереження завершено, зафіксовано подій: %d\n", nTotal);
  return 0;
}

int WatchDirectory(const std::string &szDir, int nSeconds, const std::string &szLog, int nUseRdcw) {
  Title("9. Відстеження змін у каталозі");
  std::wstring wszDir = Utf8ToWide(szDir);
  DWORD dwAttr = GetFileAttributesW(wszDir.c_str());
  if (dwAttr == INVALID_FILE_ATTRIBUTES || !(dwAttr & FILE_ATTRIBUTE_DIRECTORY)) {
    Out("Каталог \"%s\" не існує або недоступний (%s)\n", szDir.c_str(), ErrorText(GetLastError()).c_str());
    return 1;
  }
  g_fLog = _wfopen(Utf8ToWide(szLog).c_str(), L"ab");
  if (!g_fLog) Out("Увага: log-файл \"%s\" відкрити не вдалося, події лише на екрані\n", szLog.c_str());
  Out("Каталог : %s\nLog-файл: %s\nФормат  : час | тип події | ім'я файлу\n", szDir.c_str(), szLog.c_str());
  Out("Прапори, що відстежуються:\n");
  for (const FILTER &f : g_aFilters) Out("  %-30s - %s\n", f.szName, f.szMeaning);
  Out("\n");
  if (g_fLog) { fprintf(g_fLog, "# --- початок спостереження %s, каталог: %s ---\n", NowStamp().c_str(), szDir.c_str()); fflush(g_fLog); }
  int nRes = nUseRdcw ? WatchWithRdcw(wszDir, nSeconds) : WatchWithNotifications(wszDir, nSeconds);
  if (g_fLog) { fprintf(g_fLog, "# --- кінець спостереження %s ---\n", NowStamp().c_str()); fclose(g_fLog); g_fLog = NULL; }
  return nRes;
}

/* Кінець файлу Watcher.cpp */
