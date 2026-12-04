/*
 * Файл:        utils.h
 * Призначення: допоміжні функції утиліти DiskInfo: виведення UTF-8 у консоль,
 *              перетворення рядків, форматування розмірів і часу, обробка Ctrl+C.
 * Автор:       Грицай Д.В.
 */
#ifndef DISKINFO_UTILS_H
#define DISKINFO_UTILS_H

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#include <string>

extern volatile LONG g_lStop;              /* прапорець зупинки (Ctrl+C) */

std::string  WideToUtf8(const std::wstring &wszText);
std::wstring Utf8ToWide(const std::string &szText);
void         Out(const char *szFormat, ...);          /* printf у консоль (UTF-8) */
void         Title(const char *szTitle);               /* заголовок розділу        */
std::string  FormatSize(unsigned long long ullBytes);  /* "1.50 ГБ (1 610 612 736 байт)" */
std::string  FormatMb(unsigned long long ullBytes);    /* "1536.00 МБ" */
std::string  FormatGb(unsigned long long ullBytes);    /* "1.50 ГБ"    */
std::string  Group(unsigned long long ullValue);       /* 1 234 567    */
std::string  NowStamp();                               /* "2026-12-03 18:00:00.123" */
std::string  ErrorText(DWORD dwError);                 /* код + текст системи       */
BOOL WINAPI  CtrlHandler(DWORD dwCtrlType);

#endif /* DISKINFO_UTILS_H */
/* Кінець файлу utils.h */
