/*
 * Файл:        SysInfo.h
 * Призначення: системні каталоги (п.8) та інформація про процесор і ОС (дод. E).
 * Автор:       Грицай Д.В.
 */
#ifndef DISKINFO_SYSINFO_H
#define DISKINFO_SYSINFO_H
#include "utils.h"

void ShowSystemDirs();   /* п.8: GetSystemDirectory, GetWindowsDirectory, GetTempPath, GetCurrentDirectory */
void ShowCpuAndOs();     /* дод. E: GetSystemInfo, GetNativeSystemInfo, GetVersionEx                       */

#endif /* DISKINFO_SYSINFO_H */
/* Кінець файлу SysInfo.h */
