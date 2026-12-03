/*
 * Файл:       shim_forfiles.c
 * Призначення: ТЕСТОВА заглушка forfiles.exe (відсутня у Wine): /D -N /P каталог /M маска /C "команда".
 *             Для кожного файлу, старшого за N днів, виконує команду, підставляючи @file.
 * Автор:      Грицай Д.В.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int nArgc, char **lpszArgv) {
  const char *szDir = ".", *szMask = "*", *szCmd = "cmd /c echo @file";
  int nDays = 0, i, nFound = 0;
  WIN32_FIND_DATAA fd; HANDLE hFind; char szPat[MAX_PATH];
  FILETIME ftNow; ULARGE_INTEGER uNow;
  for (i = 1; i < nArgc; i++) {
    if (!_stricmp(lpszArgv[i], "/D") && i + 1 < nArgc) nDays = -atoi(lpszArgv[++i]);
    else if (!_stricmp(lpszArgv[i], "/P") && i + 1 < nArgc) szDir = lpszArgv[++i];
    else if (!_stricmp(lpszArgv[i], "/M") && i + 1 < nArgc) szMask = lpszArgv[++i];
    else if (!_stricmp(lpszArgv[i], "/C") && i + 1 < nArgc) szCmd = lpszArgv[++i];
  }
  GetSystemTimeAsFileTime(&ftNow); uNow.LowPart = ftNow.dwLowDateTime; uNow.HighPart = ftNow.dwHighDateTime;
  snprintf(szPat, sizeof(szPat), "%s\\%s", szDir, szMask);
  hFind = FindFirstFileA(szPat, &fd);
  if (hFind == INVALID_HANDLE_VALUE) return 1;
  do {
    ULARGE_INTEGER uFile; uFile.LowPart = fd.ftLastWriteTime.dwLowDateTime; uFile.HighPart = fd.ftLastWriteTime.dwHighDateTime;
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
    if ((uNow.QuadPart - uFile.QuadPart) / 10000000ULL / 86400ULL >= (unsigned long long)nDays) {
      char szRun[2048] = "", szName[MAX_PATH + 4]; const char *p = szCmd;
      snprintf(szName, sizeof(szName), "\"%s\"", fd.cFileName);
      while (*p) {
        if (!strncmp(p, "@file", 5)) { strcat(szRun, szName); p += 5; }
        else { szRun[strlen(szRun)] = *p++; }
      }
      SetCurrentDirectoryA(szDir);
      system(szRun);
      nFound++;
    }
  } while (FindNextFileA(hFind, &fd));
  FindClose(hFind);
  return nFound ? 0 : 1;
}

/* Кінець файлу shim_forfiles.c */
