/*
 * Файл:        utils.cpp
 * Призначення: реалізація допоміжних функцій утиліти DiskInfo.
 * Автор:       Грицай Д.В.
 */
#include "utils.h"
#include <cstdarg>
#include <cstdio>

volatile LONG g_lStop = 0;

std::string WideToUtf8(const std::wstring &wszText) {
  if (wszText.empty()) return std::string();
  int cbNeed = WideCharToMultiByte(CP_UTF8, 0, wszText.c_str(), (int)wszText.size(), NULL, 0, NULL, NULL);
  std::string szOut(cbNeed, '\0');
  WideCharToMultiByte(CP_UTF8, 0, wszText.c_str(), (int)wszText.size(), &szOut[0], cbNeed, NULL, NULL);
  return szOut;
}

std::wstring Utf8ToWide(const std::string &szText) {
  if (szText.empty()) return std::wstring();
  int nNeed = MultiByteToWideChar(CP_UTF8, 0, szText.c_str(), (int)szText.size(), NULL, 0);
  std::wstring wszOut(nNeed, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, szText.c_str(), (int)szText.size(), &wszOut[0], nNeed);
  return wszOut;
}

/* Вивід у консоль через WriteConsoleW (не залежить від кодової сторінки), у файл - як UTF-8 */
void Out(const char *szFormat, ...) {
  char    szBuf[8192];
  HANDLE  hOut = GetStdHandle(STD_OUTPUT_HANDLE);
  DWORD   dwMode, dwDone;
  va_list lpArgs;
  va_start(lpArgs, szFormat);
  int nLen = vsnprintf(szBuf, sizeof(szBuf), szFormat, lpArgs);
  va_end(lpArgs);
  if (nLen < 0) return;
  if (nLen >= (int)sizeof(szBuf)) nLen = (int)sizeof(szBuf) - 1;
  if (GetConsoleMode(hOut, &dwMode)) {
    std::wstring wszText = Utf8ToWide(std::string(szBuf, nLen));
    WriteConsoleW(hOut, wszText.c_str(), (DWORD)wszText.size(), &dwDone, NULL);
  } else {
    WriteFile(hOut, szBuf, (DWORD)nLen, &dwDone, NULL);
  }
}

void Title(const char *szTitle) {
  Out("\n==============================================================================\n");
  Out(" %s\n", szTitle);
  Out("==============================================================================\n");
}

std::string Group(unsigned long long ullValue) {
  std::string szRaw = std::to_string(ullValue), szOut;
  int nCount = 0;
  for (int iPos = (int)szRaw.size() - 1; iPos >= 0; iPos--) {
    szOut.insert(szOut.begin(), szRaw[iPos]);
    if (++nCount % 3 == 0 && iPos > 0) szOut.insert(szOut.begin(), ' ');
  }
  return szOut;
}

std::string FormatGb(unsigned long long ullBytes) {
  char szBuf[64];
  snprintf(szBuf, sizeof(szBuf), "%.2f ГБ", (double)ullBytes / (1024.0 * 1024.0 * 1024.0));
  return szBuf;
}

std::string FormatMb(unsigned long long ullBytes) {
  char szBuf[64];
  snprintf(szBuf, sizeof(szBuf), "%.2f МБ", (double)ullBytes / (1024.0 * 1024.0));
  return szBuf;
}

std::string FormatSize(unsigned long long ullBytes) {
  return FormatGb(ullBytes) + " (" + Group(ullBytes) + " байт)";
}

std::string NowStamp() {
  SYSTEMTIME st;
  char szBuf[64];
  GetLocalTime(&st);
  snprintf(szBuf, sizeof(szBuf), "%04d-%02d-%02d %02d:%02d:%02d.%03d",
           st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
  return szBuf;
}

std::string ErrorText(DWORD dwError) {
  wchar_t wszMsg[256] = L"";
  FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, dwError, 0, wszMsg, 255, NULL);
  std::string szMsg = WideToUtf8(wszMsg);
  while (!szMsg.empty() && (szMsg.back() == '\r' || szMsg.back() == '\n' || szMsg.back() == ' ')) szMsg.pop_back();
  return "код " + std::to_string(dwError) + (szMsg.empty() ? "" : ": " + szMsg);
}

BOOL WINAPI CtrlHandler(DWORD dwCtrlType) {
  if (dwCtrlType == CTRL_C_EVENT || dwCtrlType == CTRL_BREAK_EVENT || dwCtrlType == CTRL_CLOSE_EVENT) {
    InterlockedExchange(&g_lStop, 1);
    return TRUE;
  }
  return FALSE;
}

/* Кінець файлу utils.cpp */
