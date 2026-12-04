/*
 * Файл:        utils.c
 * Призначення: реалізація допоміжних функцій сніфера.
 * Автор:       Грицай Д.В.
 */
#include "utils.h"
#include <stdarg.h>

volatile LONG g_lStop = 0;
FILE         *g_fLog = NULL;
int           g_nMute = 0;

/* Вивід: консоль - через WriteConsoleW (не залежить від кодової сторінки), файл/канал - UTF-8 */
void Out(const char *szFormat, ...) {
  char    szBuf[8192];
  WCHAR   wszBuf[8192];
  HANDLE  hOut = GetStdHandle(STD_OUTPUT_HANDLE);
  DWORD   dwMode, dwDone;
  va_list lpArgs;
  int     nLen, nWide;
  if (g_nMute) return;
  va_start(lpArgs, szFormat);
  nLen = vsnprintf(szBuf, sizeof(szBuf), szFormat, lpArgs);
  va_end(lpArgs);
  if (nLen < 0) return;
  if (nLen >= (int)sizeof(szBuf)) nLen = (int)sizeof(szBuf) - 1;
  if (GetConsoleMode(hOut, &dwMode)) {
    nWide = MultiByteToWideChar(CP_UTF8, 0, szBuf, nLen, wszBuf, 8192);
    WriteConsoleW(hOut, wszBuf, (DWORD)nWide, &dwDone, NULL);
  } else {
    WriteFile(hOut, szBuf, (DWORD)nLen, &dwDone, NULL);
  }
  if (g_fLog) {
    fwrite(szBuf, 1, (size_t)nLen, g_fLog);
    fflush(g_fLog);
  }
}

void StampNow(char *szBuf, int cbBuf) {
  SYSTEMTIME st;
  GetLocalTime(&st);
  snprintf(szBuf, (size_t)cbBuf, "%02d:%02d:%02d.%03d", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
}

FILE *OpenUtf8(const char *szPath, const char *szMode) {
  WCHAR wszPath[1024], wszMode[16];
  MultiByteToWideChar(CP_UTF8, 0, szPath, -1, wszPath, 1024);
  MultiByteToWideChar(CP_UTF8, 0, szMode, -1, wszMode, 16);
  return _wfopen(wszPath, wszMode);
}

BOOL WINAPI CtrlHandler(DWORD dwCtrlType) {
  if (dwCtrlType == CTRL_C_EVENT || dwCtrlType == CTRL_BREAK_EVENT || dwCtrlType == CTRL_CLOSE_EVENT) {
    InterlockedExchange(&g_lStop, 1);
    return TRUE;
  }
  return FALSE;
}

/* Кінець файлу utils.c */
