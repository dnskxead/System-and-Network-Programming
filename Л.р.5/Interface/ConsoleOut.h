/*
 * Файл:        ConsoleOut.h
 * Призначення: виведення тексту UTF-8 у консоль Windows через WriteConsoleW (не залежить від кодової
 *              сторінки консолі); при перенаправленні у файл текст записується як UTF-8.
 * Автор:       Грицай Д.В.
 */
#ifndef LAB5_CONSOLEOUT_H
#define LAB5_CONSOLEOUT_H

#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <string>

static inline void ConOutText(const char *szText, int nLen) {
  HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
  DWORD  dwMode, dwDone;
  if (GetConsoleMode(hOut, &dwMode)) {
    int nWide = MultiByteToWideChar(CP_UTF8, 0, szText, nLen, NULL, 0);
    std::wstring wszText(nWide, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, szText, nLen, &wszText[0], nWide);
    WriteConsoleW(hOut, wszText.c_str(), (DWORD)nWide, &dwDone, NULL);
  } else {
    WriteFile(hOut, szText, (DWORD)nLen, &dwDone, NULL);
  }
}

static inline int ConPrintf(const char *szFormat, ...) {
  char    szBuf[8192];
  va_list lpArgs;
  va_start(lpArgs, szFormat);
  int nLen = vsnprintf(szBuf, sizeof(szBuf), szFormat, lpArgs);
  va_end(lpArgs);
  if (nLen < 0) return nLen;
  if (nLen >= (int)sizeof(szBuf)) nLen = (int)sizeof(szBuf) - 1;
  ConOutText(szBuf, nLen);
  return nLen;
}

#endif /* LAB5_CONSOLEOUT_H */
/* Кінець файлу ConsoleOut.h */
