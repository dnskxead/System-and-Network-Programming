/*
 * Файл:        main.cpp
 * Призначення: утиліта RegTool (лабораторна робота №4): автозавантаження, планувальник задач з реєстру,
 *              експорт у .reg, операції RegEdit. Точка входу та розбір аргументів.
 * Автор:       Грицай Д.В.
 */
#include "utils.h"
#include "RegUtil.h"
#include "Startup.h"
#include "TaskCache.h"
#include "RegExport.h"
#include "RegDemo.h"
#include <shellapi.h>

#define DEFAULT_NAME L"MyAutoStartApp"
#define DEFAULT_PATH L"\"C:\\Program Files\\Microsoft Office\\root\\Office16\\WINWORD.EXE\""

static void Usage() {
  Out("RegTool - робота з реєстром Windows через WinAPI\n\n"
      "  RegTool --startup                        п.4: перелік автозавантаження (HKLM/HKCU Run, RunOnce, RunServices)\n"
      "  RegTool --startup-add [ім'я] [шлях]      п.5: додати запис у HKCU\\...\\Run (за замовчуванням MyAutoStartApp = WINWORD.EXE)\n"
      "  RegTool --startup-remove [ім'я]          видалити запис (RegDeleteValue)\n"
      "  RegTool --startup-demo                   пп.4-6: список до додавання -> додавання -> перевірка -> список після\n"
      "  RegTool --startup-verify                 перевірити запис MyAutoStartApp (тип і значення)\n"
      "  RegTool --tasks                          п.7: завдання планувальника з реєстру (TaskCache)\n"
      "  RegTool --export <ключ> <файл.reg>       п.8, варіант 1: власна генерація .reg\n"
      "  RegTool --export-cmd <ключ> <файл.reg>   п.8, варіант 2: reg export через system\n"
      "  RegTool --import <файл.reg>              reg import (напр., асоціація .ttt)\n"
      "  RegTool --query <ключ>                   показати значення та підключі ключа\n"
      "  RegTool --search <текст> [ключ]          пошук по реєстру (за замовчуванням HKCU)\n"
      "  RegTool --demo | --demo-clean            операції RegEdit: створення/зміна/видалення ключів і параметрів\n");
}

int main() {
  SetConsoleCtrlHandler(CtrlHandler, TRUE);
  /* аргументи беремо у Unicode (GetCommandLineW), щоб шляхи й ключі з кирилицею не спотворювались */
  int nArgc = 0;
  LPWSTR *lpwszArgv = CommandLineToArgvW(GetCommandLineW(), &nArgc);
  if (!lpwszArgv) return 1;
  std::string szMode = nArgc > 1 ? WideToUtf8(lpwszArgv[1]) : "";
  auto Arg = [&](int i) { return i < nArgc ? std::wstring(lpwszArgv[i]) : std::wstring(); };

  if (szMode == "--startup")        { ListStartup(); return 0; }
  if (szMode == "--startup-add")    {
    std::wstring wszName = nArgc > 2 ? Arg(2) : DEFAULT_NAME, wszPath = nArgc > 3 ? Arg(3) : DEFAULT_PATH;
    Title("Додавання програми в автозавантаження (RegCreateKeyEx, RegSetValueEx)");
    return AddStartup(wszName, wszPath) ? 0 : 1;
  }
  if (szMode == "--startup-remove") {
    Title("Видалення запису автозавантаження (RegDeleteValue)");
    return RemoveStartup(nArgc > 2 ? Arg(2) : DEFAULT_NAME) ? 0 : 1;
  }
  if (szMode == "--startup-demo")   {
    Out("КРОК 1 (п.4): початковий стан автозавантаження\n");
    ListStartup();
    Title("КРОК 2 (п.5): додавання програми в HKCU\\...\\Run");
    if (!AddStartup(DEFAULT_NAME, DEFAULT_PATH)) return 1;
    Out("\nКРОК 3 (п.6): повторне читання ключів\n");
    ListStartup();
    Title("КРОК 4 (п.6): перевірка наявності та значення запису");
    return VerifyStartup(DEFAULT_NAME, DEFAULT_PATH) ? 0 : 1;
  }
  if (szMode == "--startup-verify") {
    Title("Перевірка запису автозавантаження (RegQueryValueEx)");
    return VerifyStartup(DEFAULT_NAME, DEFAULT_PATH) ? 0 : 1;
  }
  if (szMode == "--tasks")          { ListScheduledTasks(); return 0; }
  if (szMode == "--export" && nArgc > 3)     { Title("Експорт розділу у .reg (власна генерація)"); return ExportKeyToRegFile(Arg(2), Arg(3)) ? 0 : 1; }
  if (szMode == "--export-cmd" && nArgc > 3) { Title("Експорт розділу у .reg (reg.exe)"); return ExportWithRegExe(Arg(2), Arg(3)) ? 0 : 1; }
  if (szMode == "--import" && nArgc > 2)     { Title("Імпорт .reg-файлу (reg import)"); return ImportRegFile(Arg(2)) ? 0 : 1; }
  if (szMode == "--query" && nArgc > 2)      { QueryKey(Arg(2)); return 0; }
  if (szMode == "--search" && nArgc > 2)     { SearchRegistry(Arg(2), nArgc > 3 ? Arg(3) : L"HKCU"); return 0; }
  if (szMode == "--demo")           { RunRegistryDemo(); return 0; }
  if (szMode == "--demo-clean")     { CleanRegistryDemo(); return 0; }
  Usage();
  return szMode.empty() || szMode == "--help" ? 0 : 1;
}

/* Кінець файлу main.cpp */
