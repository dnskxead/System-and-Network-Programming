/*
 * Файл:        utils.h
 * Призначення: допоміжні засоби сніфера: виведення UTF-8 у консоль (WriteConsoleW), запис у log,
 *              мітка часу, обробка Ctrl+C.
 * Автор:       Грицай Д.В.
 */
#ifndef SNIFFER_UTILS_H
#define SNIFFER_UTILS_H

#include <winsock2.h>
#include <windows.h>
#include <stdio.h>

extern volatile LONG g_lStop;          /* прапорець зупинки (Ctrl+C)                       */
extern int           g_nMute;          /* 1 - Out() нічого не виводить (розбір лише для статистики) */
extern FILE         *g_fLog;           /* log-файл (NULL - не ведеться); дублює вивід      */

void  Out(const char *szFormat, ...);  /* printf у консоль (UTF-8) і, якщо задано, у log   */
void  StampNow(char *szBuf, int cbBuf);/* "ЧЧ:ХХ:СС.мс" поточного часу                     */
FILE *OpenUtf8(const char *szPath, const char *szMode);   /* fopen для шляху в UTF-8 (_wfopen) */
BOOL WINAPI CtrlHandler(DWORD dwCtrlType);

#endif /* SNIFFER_UTILS_H */
/* Кінець файлу utils.h */
