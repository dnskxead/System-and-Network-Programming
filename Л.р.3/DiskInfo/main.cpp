/*
 * Файл:        main.cpp
 * Призначення: утиліта DiskInfo - точка входу, розбір аргументів, виклик модулів.
 *              Без аргументів виводить повний звіт (розділи 1-8, C, D, E).
 * Автор:       Грицай Д.В.
 */
#include "utils.h"
#include "DiskInfo.h"
#include "MemoryInfo.h"
#include "UserInfo.h"
#include "SysInfo.h"
#include "Watcher.h"
#include "DiskBench.h"
#include "DiskSmart.h"
#include <cstdlib>
#include <cstring>

static void Usage() {
  Out("DiskInfo - системна утиліта на WinAPI\n\n"
      "Використання:\n"
      "  DiskInfo                         повний звіт: диски, файлові системи, простір, пам'ять,\n"
      "                                   комп'ютер, користувач, каталоги, SSD/HDD, томи, процесор/ОС\n"
      "  DiskInfo --all                   звіт + тест швидкості + SMART\n"
      "  DiskInfo --drives | --fs | --space   розділи 1-2, 3, 4 окремо\n"
      "  DiskInfo --disks | --memory | --user | --dirs | --cpu | --volumes | --media   окремі розділи\n"
      "  DiskInfo --watch <каталог> [--seconds N] [--log файл] [--rdcw]   відстеження змін (Ctrl+C - зупинити)\n"
      "  DiskInfo --bench [каталог] [--size МБ]   тест швидкості читання/запису (за замовчуванням 64 МБ)\n"
      "  DiskInfo --smart                 дані SMART (потрібні права адміністратора)\n"
      "  DiskInfo --help\n");
}

static void FullReport() {
  Out("DiskInfo: звіт створено %s\n", NowStamp().c_str());
  ShowLogicalDrives();
  ShowDriveTypes();
  ShowVolumeInfo();
  ShowDiskSpace();
  ShowMemoryInfo();
  ShowComputerName();
  ShowUserInfo();
  ShowSystemDirs();
  ShowMediaKind();
  ShowVolumes();
  ShowCpuAndOs();
}

int main(int nArgc, char **lpszArgv) {
  SetConsoleCtrlHandler(CtrlHandler, TRUE);
  SetErrorMode(SEM_FAILCRITICALERRORS);
  std::string szMode = nArgc > 1 ? lpszArgv[1] : "";
  if (szMode == "--help" || szMode == "-h" || szMode == "/?") { Usage(); return 0; }
  if (szMode.empty())     { FullReport(); return 0; }
  if (szMode == "--all")  { FullReport(); RunDiskBenchmark(".", 64); ShowSmartInfo(); return 0; }
  if (szMode == "--disks")   { ShowLogicalDrives(); ShowDriveTypes(); ShowVolumeInfo(); ShowDiskSpace(); return 0; }
  if (szMode == "--drives")  { ShowLogicalDrives(); ShowDriveTypes(); return 0; }
  if (szMode == "--fs")      { ShowVolumeInfo(); return 0; }
  if (szMode == "--space")   { ShowDiskSpace(); return 0; }
  if (szMode == "--memory")  { ShowMemoryInfo(); return 0; }
  if (szMode == "--user")    { ShowComputerName(); ShowUserInfo(); return 0; }
  if (szMode == "--dirs")    { ShowSystemDirs(); return 0; }
  if (szMode == "--cpu")     { ShowCpuAndOs(); return 0; }
  if (szMode == "--volumes") { ShowVolumes(); return 0; }
  if (szMode == "--media")   { ShowMediaKind(); return 0; }
  if (szMode == "--smart")   { ShowSmartInfo(); return 0; }
  if (szMode == "--bench") {
    std::string szDir = ".";
    int nSize = 64;
    for (int i = 2; i < nArgc; i++) {
      if (!strcmp(lpszArgv[i], "--size") && i + 1 < nArgc) nSize = atoi(lpszArgv[++i]);
      else szDir = lpszArgv[i];
    }
    return RunDiskBenchmark(szDir, nSize);
  }
  if (szMode == "--watch") {
    std::string szDir, szLog = "diskinfo_watch.log";
    int nSeconds = 0, nRdcw = 0;
    for (int i = 2; i < nArgc; i++) {
      if (!strcmp(lpszArgv[i], "--seconds") && i + 1 < nArgc) nSeconds = atoi(lpszArgv[++i]);
      else if (!strcmp(lpszArgv[i], "--log") && i + 1 < nArgc) szLog = lpszArgv[++i];
      else if (!strcmp(lpszArgv[i], "--rdcw")) nRdcw = 1;
      else szDir = lpszArgv[i];
    }
    if (szDir.empty()) { Out("Не вказано каталог для спостереження.\n"); Usage(); return 1; }
    return WatchDirectory(szDir, nSeconds, szLog, nRdcw);
  }
  Out("Невідомий параметр: %s\n\n", szMode.c_str());
  Usage();
  return 1;
}

/* Кінець файлу main.cpp */
